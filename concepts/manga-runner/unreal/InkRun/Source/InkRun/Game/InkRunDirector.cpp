#include "Game/InkRunDirector.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/InkConvert.h"
#include "Game/InkFigure.h"
#include "Game/InkRunSave.h"
#include "Game/SInkPages.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogInkRun, Log, All);

static const TCHAR* const SaveSlot = TEXT("InkRun");

static const TCHAR* MeshFor(InkRun::ItemKind K)
{
	switch (K)
	{
	case InkRun::ItemKind::Barrier: return TEXT("SM_Barrier");
	case InkRun::ItemKind::Sign: return TEXT("SM_Gate");
	case InkRun::ItemKind::Wall: return TEXT("SM_Tram");
	case InkRun::ItemKind::Gap: return TEXT("SM_Trench");
	case InkRun::ItemKind::Coin: return TEXT("SM_Coin");
	case InkRun::ItemKind::Magnet: return TEXT("SM_Magnet");
	default: return TEXT("SM_Bolt");
	}
}

/// How a chapter is lit.
struct FInkMood { FVector SunTo; FLinearColor Sun; float SunPower; FLinearColor Ambient; float AmbientPower; FLinearColor Haze; FLinearColor SkyTint; float Lift; };
static FLinearColor Hex(const TCHAR* H) { return FLinearColor::FromSRGBColor(FColor::FromHex(H)); }
static const FInkMood& Mood(int32 Area)
{
	static const FInkMood Moods[3] = {
		{ FVector(.52, .34, -1.05), FLinearColor(1.f, .95f, .86f), 4.6f, Hex(TEXT("b4d4f4")), 1.35f, Hex(TEXT("bfdcf2")), FLinearColor(1.f, 1.f, 1.f), 1.f },        // noon downtown
		{ FVector(.80, -.55, -.62), FLinearColor(1.f, .62f, .34f), 5.2f, Hex(TEXT("c9a9d6")), 1.15f, Hex(TEXT("f2b48c")), FLinearColor(1.15f, .74f, .56f), .9f },     // harbour at sundown
		{ FVector(.45, .60, -1.00), FLinearColor(.42f, .55f, 1.f), 1.5f, Hex(TEXT("5a63c8")), .75f, Hex(TEXT("2a2b5e")), FLinearColor(.10f, .11f, .30f), 1.25f },      // the alleys at night
	};
	return Moods[FMath::Clamp(Area, 0, 2)];
}

AInkRunDirector::AInkRunDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->bUsePawnControlRotation = false;
	FPostProcessSettings& P = Camera->PostProcessSettings;
	P.bOverride_AutoExposureMethod = true; P.AutoExposureMethod = AEM_Manual;
	P.bOverride_AutoExposureApplyPhysicalCameraExposure = true; P.AutoExposureApplyPhysicalCameraExposure = false;
	P.bOverride_AutoExposureBias = true; P.AutoExposureBias = 0.f;
	P.bOverride_BloomIntensity = true; P.BloomIntensity = .55f;
	P.bOverride_BloomThreshold = true; P.BloomThreshold = 1.1f;
	P.bOverride_VignetteIntensity = true; P.VignetteIntensity = .22f;
	P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = 0.f;
	P.bOverride_LensFlareIntensity = true; P.LensFlareIntensity = 0.f;
	P.bOverride_ColorSaturation = true; P.ColorSaturation = FVector4(1.12, 1.12, 1.12, 1.0);
	P.bOverride_ColorContrast = true; P.ColorContrast = FVector4(1.04, 1.04, 1.04, 1.0);
	P.bOverride_ColorGain = true; P.ColorGain = FVector4(1.02, 1.0, .98, 1.0);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent); Sun->SetMobility(EComponentMobility::Movable);
	Sun->DynamicShadowDistanceMovableLight = 9000.f; Sun->DynamicShadowCascades = 4; Sun->CascadeDistributionExponent = 2.2f; Sun->ShadowBias = .4f; Sun->bAtmosphereSunLight = false;
	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent); SkyLight->SetMobility(EComponentMobility::Movable); SkyLight->SourceType = SLS_SpecifiedCubemap; SkyLight->bLowerHemisphereIsBlack = false;
	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent); Haze->SetMobility(EComponentMobility::Movable);
	FxMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Effects"));
	FxMesh->SetupAttachment(RootComponent); FxMesh->SetCastShadow(false); FxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); FxMesh->TranslucencySortPriority = 10; FxMesh->bUseAsyncCooking = true;
}

// ---- assets ----

UStaticMesh* AInkRunDirector::Mesh(const TCHAR* Name)
{
	if (const TObjectPtr<UStaticMesh>* Known = Meshes.Find(Name)) return *Known;
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/InkRun/Meshes/%s.%s"), Name, Name));
	if (!M) { MissingAssets++; UE_LOG(LogInkRun, Error, TEXT("Missing mesh %s. Run Tools/setup.sh to import the art."), Name); }
	Meshes.Add(Name, M);
	return M;
}

/// One changeable copy of each material, shared by everything that wears it.
UMaterialInstanceDynamic* AInkRunDirector::Material(const TCHAR* Name)
{
	if (const TObjectPtr<UMaterialInstanceDynamic>* Known = Materials.Find(Name)) return *Known;
	UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/InkRun/Materials/%s.%s"), Name, Name));
	if (!M) { MissingAssets++; UE_LOG(LogInkRun, Error, TEXT("Missing material %s. Run Tools/setup.sh to import the art."), Name); }
	return Materials.Add(Name, M ? UMaterialInstanceDynamic::Create(M, this) : nullptr);
}

UStaticMeshComponent* AInkRunDirector::NewMesh(const TCHAR* Name)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->bReceivesDecals = false;
	C->SetStaticMesh(Mesh(Name));
	const FString N(Name);
	C->SetCastShadow(N != TEXT("SM_Road") && N != TEXT("SM_RoadPaint") && N != TEXT("SM_Sky") && N != TEXT("SM_Trench"));
	C->SetupAttachment(RootComponent);
	C->RegisterComponent();
	for (int32 i = 0; i < C->GetNumMaterials(); ++i) if (const UMaterialInterface* M = C->GetMaterial(i)) if (UMaterialInstanceDynamic* D = Material(*M->GetName())) C->SetMaterial(i, D);
	return C;
}

UInkFigure* AInkRunDirector::NewFigure(const TCHAR* Name)
{
	UInkFigure* F = NewObject<UInkFigure>(this);
	F->SetMobility(EComponentMobility::Movable); F->SetCollisionEnabled(ECollisionEnabled::NoCollision); F->SetGenerateOverlapEvents(false); F->SetBoundsScale(1.8f);
	F->SetupAttachment(RootComponent);
	USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/InkRun/Meshes/%s.%s"), Name, Name));
	if (!M) { MissingAssets++; UE_LOG(LogInkRun, Error, TEXT("Missing character %s. Run Tools/setup.sh to import the art."), Name); }
	const int32 Lost = F->Setup(M); if (M && Lost) { MissingAssets++; UE_LOG(LogInkRun, Error, TEXT("%s has no bone for %d joints"), Name, Lost); }
	F->RegisterComponent();
	return F;
}

// ---- life cycle ----

void AInkRunDirector::BeginPlay()
{
	Super::BeginPlay();
	if (UTextureCube* Cube = LoadObject<UTextureCube>(nullptr, TEXT("/Game/InkRun/Textures/T_Ambient.T_Ambient"))) SkyLight->SetCubemap(Cube); else MissingAssets++;
	Sky = NewMesh(TEXT("SM_Sky"));                                          // 300 m away, past the end of the street
	Sky->SetRelativeTransform(FTransform(FQuat::Identity, InkToUnreal({ 0.f, -7.5f, 300.f }), FVector(1.25)));
	Sky->TranslucencySortPriority = -10;
	Hero = NewFigure(TEXT("SK_Hero")); Crew = NewFigure(TEXT("SK_Crew"));
	for (const TCHAR* Id : { TEXT("jump"), TEXT("slide"), TEXT("coin"), TEXT("power"), TEXT("smash"), TEXT("crash"), TEXT("revive"), TEXT("clear"), TEXT("ui"), TEXT("land"), TEXT("whoosh"), TEXT("rumble") })
	{
		USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/InkRun/Audio/S_%s.S_%s"), Id, Id));
		if (!S) UE_LOG(LogInkRun, Warning, TEXT("Missing sound S_%s"), Id);
		Sounds.Add(Id, S);
	}

	Game.NowUnix = [] { return static_cast<long long>(FDateTime::UtcNow().ToUnixTimestamp()); };
	Game.Today = [] { return std::string(TCHAR_TO_UTF8(*FDateTime::Now().ToString(TEXT("%Y-%m-%d")))); };
	float FilmSeconds = 0.f; int32 Seed = 21; FParse::Value(FCommandLine::Get(), TEXT("InkSeed="), Seed);
	if (FParse::Param(FCommandLine::Get(), TEXT("InkTour")))
	{
		TourFolder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("InkTour"));
		Tour = MakeUnique<InkRun::Tour>(); Tour->Begin(Game);
	}
	else if (FParse::Value(FCommandLine::Get(), TEXT("InkFilm="), FilmSeconds))
	{
		TourFolder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("InkFilm"));
		Pilot = MakeUnique<InkRun::AutoPilot>(static_cast<uint64_t>(Seed)); FilmFrames = FMath::RoundToInt(FilmSeconds * 30.f); TourHold = 90;
		Game.Save.BestDistance = 1510; Game.Save.Bank = 1240; Game.Save.Sessions = 8; Game.Save.bStarterBought = true; Game.Boot(static_cast<uint64_t>(Seed));
	}
	else { Load(); Game.Boot(static_cast<uint64_t>(FDateTime::UtcNow().GetTicks())); }

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(this);
		PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
	}
	if (GEngine && GEngine->GameViewport)
	{
		SAssignNew(Widget, SInkPages).Game(&Game).Pages(&Pages);
		GEngine->GameViewport->AddViewportWidgetContent(Widget.ToSharedRef(), 10);
	}
	if (FSlateApplication::IsInitialized()) ActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(this, &AInkRunDirector::OnActivation);
	ShowAll();
	UE_LOG(LogInkRun, Display, TEXT("Ink Run %s ready, %d missing assets"), UTF8_TO_TCHAR(InkRun::Story::Build), MissingAssets);
}

void AInkRunDirector::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Widget && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	if (Widget) Widget->Detach();
	Widget.Reset();
	if (FSlateApplication::IsInitialized()) FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle);
	Super::EndPlay(Reason);
}

void AInkRunDirector::OnActivation(bool bActive) { if (!bActive && !Tour && !Pilot) Game.Pause(); }

void AInkRunDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Frame++;
	if (Tour) TickTour();
	else if (Pilot) TickFilm();
	else
	{
		Game.Tick(DeltaSeconds);
		const std::vector<InkRun::Event> Events = Game.TakeEvents();
		Pages.Tick(Game, Events, DeltaSeconds); Fx.Tick(Game, Events, DeltaSeconds);
		HandleEvents(Events);
	}
	ShowAll();
}

/// Plays the scripted run as fast as the engine draws, holding still for a few frames at each picture so it is complete.
void AInkRunDirector::TickTour()
{
	if (TourHold > 0) { TourHold--; return; }
	if (Tour->IsDone())
	{
		UE_LOG(LogInkRun, Display, TEXT("Tour done: %d moments missed, %d missing assets"), Tour->Missed(), MissingAssets);
		FPlatformMisc::RequestExit(false); TourHold = MAX_int32;
		return;
	}
	for (int32 i = 0; i < 8; ++i)
		if (const char* Name = Tour->Tick(Game, Pages))
		{
			const FString File = TourFolder / (FString(UTF8_TO_TCHAR(Name)) + TEXT(".png"));
			UE_LOG(LogInkRun, Display, TEXT("Tour picture %s"), *File);
			FScreenshotRequest::RequestScreenshot(File, true, false);
			TourHold = 6;
			return;
		}
}

/// Plays by itself at a fixed 30 frames a second, however long each takes to draw, and saves them all.
void AInkRunDirector::TickFilm()
{
	if (TourHold > 0) { TourHold--; return; }                               // time for shaders and textures to arrive
	if (FilmFrame >= FilmFrames) { UE_LOG(LogInkRun, Display, TEXT("Film done: %d frames"), FilmFrame); FPlatformMisc::RequestExit(false); TourHold = MAX_int32; return; }
	for (int32 i = 0; i < 2; ++i)
	{
		constexpr float Step = InkRun::Tour::Step;
		if (FilmFrame > 45 || Game.State() != InkRun::GameState::Idle) Pilot->Tick(Game, Step);      // a moment on the title page first
		Game.Tick(Step); const std::vector<InkRun::Event> Events = Game.TakeEvents(); Pages.Tick(Game, Events, Step); Fx.Tick(Game, Events, Step);
	}
	FScreenshotRequest::RequestScreenshot(TourFolder / FString::Printf(TEXT("%05d.png"), FilmFrame++), true, false);
}

void AInkRunDirector::HandleEvents(const std::vector<InkRun::Event>& Events)
{
	for (const InkRun::Event& E : Events)
		switch (E.Type)
		{
		case InkRun::EventType::Sound: if (const TObjectPtr<USoundBase>* S = Sounds.Find(FName(UTF8_TO_TCHAR(E.Text.c_str())))) if (*S) UGameplayStatics::PlaySound2D(this, *S, E.Value); break;
		case InkRun::EventType::SaveNeeded: Save(); break;
		case InkRun::EventType::Analytics: UE_LOG(LogInkRun, Display, TEXT("[Analytics] %s"), *InkToString(E.Text)); break;
		default: break;
		}
}

void AInkRunDirector::Load()
{
	if (const UInkRunSave* S = Cast<UInkRunSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0))) Game.Save = InkRun::SaveData::FromText(std::string(TCHAR_TO_UTF8(*S->Data)));
}

void AInkRunDirector::Save()
{
	UInkRunSave* S = Cast<UInkRunSave>(UGameplayStatics::CreateSaveGameObject(UInkRunSave::StaticClass()));
	S->Data = InkToString(Game.Save.ToText());
	if (!UGameplayStatics::SaveGameToSlot(S, SaveSlot, 0)) UE_LOG(LogInkRun, Warning, TEXT("Could not write the save game"));
}

// ---- showing the core's state ----

void AInkRunDirector::ShowAll() { ShowView(); ShowStreet(); ShowItems(); Hero->Show(Game.Hero()); Crew->Show(Game.Crew()); ShowEffects(); }

void AInkRunDirector::ShowView()
{
	const InkRun::CameraView& V = Game.Camera();
	InkRun::Vec3 Right, Up, Ahead; V.Axes(Right, Up, Ahead);
	Camera->SetRelativeLocationAndRotation(InkToUnreal(V.Pos), FRotationMatrix::MakeFromXZ(InkToUnrealDirection(Ahead), InkToUnrealDirection(Up)).ToQuat());
	FVector2D View(1080.0, 1920.0);
	if (GEngine && GEngine->GameViewport) { FVector2D S; GEngine->GameViewport->GetViewportSize(S); if (S.X > 1.0 && S.Y > 1.0) View = S; }
	Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(V.HalfWidthTan(static_cast<float>(View.X / View.Y)))));

	const FInkMood &A = Mood(Game.LastAreaIndex()), &B = Mood(Game.AreaIndex()); const float K = InkRun::Smooth01(Game.ChapterFade());
	Sun->SetRelativeRotation(FMath::Lerp(A.SunTo, B.SunTo, K).Rotation()); Sun->SetLightColor(FMath::Lerp(A.Sun, B.Sun, K), false); Sun->SetIntensity(FMath::Lerp(A.SunPower, B.SunPower, K));
	SkyLight->SetLightColor(FMath::Lerp(A.Ambient, B.Ambient, K)); SkyLight->SetIntensity(FMath::Lerp(A.AmbientPower, B.AmbientPower, K));
	Haze->SetFogInscatteringColor(FMath::Lerp(A.Haze, B.Haze, K));
	if (Frame == 0) { Haze->SetFogDensity(.08f); Haze->SetFogHeightFalloff(.001f); Haze->SetStartDistance(2200.f); Haze->SetFogMaxOpacity(.8f); Haze->SetDirectionalInscatteringColor(FLinearColor::Black); }
	if (UMaterialInstanceDynamic* M = Material(TEXT("M_InkSky"))) M->SetVectorParameterValue(TEXT("Tint"), FMath::Lerp(A.SkyTint, B.SkyTint, K));
}

UStaticMeshComponent* AInkRunDirector::Take(const TCHAR* Name)
{
	FInkMeshPool& P = Pools.FindOrAdd(Name);
	UStaticMeshComponent* C = P.Free.Num() ? P.Free.Pop().Get() : NewMesh(Name);
	C->ComponentTags.Reset(); C->ComponentTags.Add(Name);
	C->SetVisibility(true);
	return C;
}

void AInkRunDirector::GiveBack(FInkVisual& V)
{
	for (UStaticMeshComponent* C : V.Meshes) { C->SetVisibility(false); Pools.FindOrAdd(C->ComponentTags[0]).Free.Add(C); }
	V.Meshes.Reset();
}

void AInkRunDirector::ShowStreet()
{
	const float D = Game.Run().Distance;
	if (!bStreetReady || D < StreetAt - .01f) { Street.Reset(7); bStreetReady = true; }        // a new run starts from the same front door
	StreetAt = D; Street.Update(D);
	static const TCHAR* const Furniture[3] = { TEXT("SM_FurnitureA"), TEXT("SM_FurnitureB"), TEXT("SM_FurnitureC") };
	for (const InkRun::StreetPiece& P : Street.Pieces())
	{
		FInkVisual* V = Blocks.Find(P.Id); const bool bTile = P.Kind == InkRun::StreetKind::Tile;
		if (!V)
		{
			V = &Blocks.Add(P.Id);
			if (bTile) for (const TCHAR* N : { TEXT("SM_Road"), TEXT("SM_RoadPaint"), TEXT("SM_Pavement"), Furniture[P.Which] }) V->Meshes.Add(Take(N));
			else V->Meshes.Add(Take(*FString::Printf(TEXT("SM_B_%s"), UTF8_TO_TCHAR(InkRun::Buildings[static_cast<size_t>(P.Which)].Name))));
		}
		V->LastSeen = Frame;
		const FTransform At = bTile ? FTransform(InkToUnreal({ 0.f, 0.f, P.Along - D }))
			: FTransform(FQuat(FVector::UpVector, P.Side > 0 ? UE_HALF_PI : -UE_HALF_PI), InkToUnreal({ static_cast<float>(P.Side) * InkRun::Street::WallX, InkRun::Street::PavementY, P.Along - D }));
		for (UStaticMeshComponent* C : V->Meshes) C->SetRelativeTransform(At);
	}
	for (auto It = Blocks.CreateIterator(); It; ++It) if (It.Value().LastSeen != Frame) { GiveBack(It.Value()); It.RemoveCurrent(); }
}

void AInkRunDirector::ShowItems()
{
	TArray<FLinearColor, TInlineAllocator<4>> Holes;
	for (const InkRun::Item& I : Game.Items())
	{
		if (!I.bVisible) continue;
		FInkVisual* V = Items.Find(I.Id);
		if (!V) { V = &Items.Add(I.Id); V->Meshes.Add(Take(MeshFor(I.Kind))); }
		V->LastSeen = Frame;
		InkRun::Vec3 At = I.Pos; At.z += I.DriveOffset(); FQuat Turn = FQuat::Identity;
		if (InkRun::IsPickup(I.Kind)) { At.y += I.Kind == InkRun::ItemKind::Coin ? .95f : .65f + .07f * FMath::Sin(I.SpinDegrees * .0262f); Turn = FQuat(FVector::UpVector, FMath::DegreesToRadians(I.SpinDegrees)); }
		if (I.bSmashed) Turn = FQuat(FVector(.35, .9, .25).GetSafeNormal(), FMath::DegreesToRadians(-I.Tumble * (I.Kind == InkRun::ItemKind::Wall ? .3f : 1.f)));
		V->Meshes[0]->SetRelativeTransform(FTransform(Turn, InkToUnreal(At), FVector(I.Scale)));
		if (I.Kind == InkRun::ItemKind::Gap && Holes.Num() < 4) Holes.Add(FLinearColor((I.Pos.z - .25f) * 100.f, (I.Pos.z + 2.65f) * 100.f, I.Pos.x * 100.f, 92.f));
	}
	for (auto It = Items.CreateIterator(); It; ++It) if (It.Value().LastSeen != Frame) { GiveBack(It.Value()); It.RemoveCurrent(); }
	for (const TCHAR* N : { TEXT("M_InkRoad"), TEXT("M_InkRoadPaint") })
		if (UMaterialInstanceDynamic* M = Material(N))
			for (int32 i = 0; i < 4; ++i) M->SetVectorParameterValue(*FString::Printf(TEXT("Hole%d"), i), Holes.IsValidIndex(i) ? Holes[i] : FLinearColor(0.f, 0.f, 0.f, 0.f));
}

void AInkRunDirector::FillSection(int32 Section, const std::vector<InkRun::FxVertex>& From, UMaterialInstanceDynamic* With)
{
	if (!Capacity.IsValidIndex(Section)) Capacity.SetNumZeroed(Section + 1);
	const int32 Used = static_cast<int32>(From.size()); const bool bGrow = Used > Capacity[Section] || Capacity[Section] == 0;
	if (bGrow) Capacity[Section] = FMath::Max(1500, FMath::DivideAndRoundUp(Used * 3 / 2, 300) * 300);
	const int32 N = Capacity[Section]; TArray<FVector> P; TArray<FVector2D> UV; TArray<FColor> C;
	P.SetNumZeroed(N); UV.SetNumZeroed(N); C.SetNumZeroed(N);                // what is not needed shrinks to a point
	for (int32 i = 0; i < Used; ++i) { const InkRun::FxVertex& V = From[static_cast<size_t>(i)]; P[i] = InkToUnreal(V.P); UV[i] = FVector2D(V.U, V.V); C[i] = InkToColor(V.C); }
	if (!bGrow) { FxMesh->UpdateMeshSection(Section, P, TArray<FVector>(), UV, C, TArray<FProcMeshTangent>()); return; }
	TArray<int32> T; T.SetNum(N); for (int32 i = 0; i < N; ++i) T[i] = i;
	FxMesh->CreateMeshSection(Section, P, T, TArray<FVector>(), UV, C, TArray<FProcMeshTangent>(), false); FxMesh->SetMaterial(Section, With);
}

void AInkRunDirector::ShowEffects()
{
	(Tour ? Tour->Fx : Fx).Build(Game, Layer);
	FillSection(0, Layer.Dust, Material(TEXT("M_InkDust"))); FillSection(1, Layer.Glow, Material(TEXT("M_InkGlow")));
}
