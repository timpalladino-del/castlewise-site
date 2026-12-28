#include "Game/InkRunDirector.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/InkConvert.h"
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
#include "Sound/SoundBase.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogInkRun, Log, All);

struct FInkFigureJoints { InkRun::Vec3 Body, Head, ArmL, ArmR, LegL, LegR; };
#include "Game/InkArt.inl"

static const TCHAR* const PartNames[6] = { TEXT("Body"), TEXT("Head"), TEXT("ArmL"), TEXT("ArmR"), TEXT("LegL"), TEXT("LegR") };
static const TCHAR* const SideMeshes[3] = { TEXT("SM_BuildingCity"), TEXT("SM_Containers"), TEXT("SM_BuildingAlley") };
static const TCHAR* const SaveSlot = TEXT("InkRun");
static const FName AccentSlot(TEXT("InkAccent")), BaseParam(TEXT("Base"));

static const TCHAR* MeshFor(InkRun::ItemKind K)
{
	switch (K)
	{
	case InkRun::ItemKind::Barrier: return TEXT("SM_Barrier");
	case InkRun::ItemKind::Sign: return TEXT("SM_Sign");
	case InkRun::ItemKind::Wall: return TEXT("SM_Train");
	case InkRun::ItemKind::Gap: return TEXT("SM_Gap");
	case InkRun::ItemKind::Coin: return TEXT("SM_Coin");
	case InkRun::ItemKind::Magnet: return TEXT("SM_Magnet");
	case InkRun::ItemKind::Dash: return TEXT("SM_Dash");
	default: return TEXT("SM_Track");
	}
}

AInkRunDirector::AInkRunDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->bUsePawnControlRotation = false;
	// ink is black and paper is white: no film curve, exposure, bloom, vignette or blur may touch them
	FPostProcessSettings& P = Camera->PostProcessSettings;
	P.bOverride_ToneCurveAmount = true; P.ToneCurveAmount = 0.f;
	P.bOverride_ExpandGamut = true; P.ExpandGamut = 0.f;
	P.bOverride_BlueCorrection = true; P.BlueCorrection = 0.f;
	P.bOverride_AutoExposureMethod = true; P.AutoExposureMethod = AEM_Manual;
	P.bOverride_AutoExposureApplyPhysicalCameraExposure = true; P.AutoExposureApplyPhysicalCameraExposure = false;
	P.bOverride_AutoExposureBias = true; P.AutoExposureBias = 0.f;
	P.bOverride_BloomIntensity = true; P.BloomIntensity = 0.f;
	P.bOverride_VignetteIntensity = true; P.VignetteIntensity = 0.f;
	P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = 0.f;
	P.bOverride_AmbientOcclusionIntensity = true; P.AmbientOcclusionIntensity = 0.f;
	P.bOverride_SceneFringeIntensity = true; P.SceneFringeIntensity = 0.f;
	P.bOverride_LensFlareIntensity = true; P.LensFlareIntensity = 0.f;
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

UStaticMeshComponent* AInkRunDirector::NewMesh(const TCHAR* Name, USceneComponent* Parent)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCastShadow(false);
	C->bReceivesDecals = false;
	C->SetStaticMesh(Mesh(Name));
	C->SetupAttachment(Parent ? Parent : RootComponent.Get());
	C->RegisterComponent();
	Paint(C);
	return C;
}

void AInkRunDirector::Paint(UStaticMeshComponent* C, UMaterialInstanceDynamic* Everything)
{
	const TArray<FName> Slots = C->GetMaterialSlotNames();
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (Everything) C->SetMaterial(i, Everything);
		else if (Slots[i] == AccentSlot) C->SetMaterial(i, AccentInk);
	}
}

void AInkRunDirector::BuildFigure(FInkFigure& F, const TCHAR* Name, const FInkFigureJoints& J)
{
	F.Root = NewObject<USceneComponent>(this);
	F.Root->SetMobility(EComponentMobility::Movable); F.Root->SetupAttachment(RootComponent); F.Root->RegisterComponent();
	const InkRun::Vec3 At[6] = { J.Body, J.Head, J.ArmL, J.ArmR, J.LegL, J.LegR };
	for (int32 i = 0; i < 6; ++i)
	{
		F.Joints[i] = InkToUnreal(At[i]);
		UStaticMeshComponent* C = NewMesh(*FString::Printf(TEXT("SM_%s_%s"), Name, PartNames[i]), F.Root);
		C->SetRelativeLocation(F.Joints[i]);
		F.Parts.Add(C);
	}
}

// ---- life cycle ----

void AInkRunDirector::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInterface* Dotted = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/InkRun/Materials/MI_InkAccent.MI_InkAccent"));
	UMaterialInterface* Flat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/InkRun/Materials/MI_InkFlat.MI_InkFlat"));
	if (!Dotted || !Flat) { MissingAssets++; UE_LOG(LogInkRun, Error, TEXT("Missing materials. Run Tools/setup.sh to import the art.")); }
	AccentInk = Dotted ? UMaterialInstanceDynamic::Create(Dotted, this) : nullptr;
	AccentFlat = Flat ? UMaterialInstanceDynamic::Create(Flat, this) : nullptr;
	SkyFlat = Flat ? UMaterialInstanceDynamic::Create(Flat, this) : nullptr;

	// scenery that never scrolls
	Backdrop = NewMesh(TEXT("SM_Backdrop"), nullptr); Paint(Backdrop, SkyFlat);
	Backdrop->SetRelativeTransform(FTransform(FQuat::Identity, InkToUnreal({ 0.f, 0.f, 420.f }), FVector(1.0, 1600.0, 1000.0)));
	NewMesh(TEXT("SM_Skyline"), nullptr);
	Sun = NewMesh(TEXT("SM_Disc"), nullptr); Paint(Sun, AccentFlat);
	MoonBite = NewMesh(TEXT("SM_Disc"), nullptr); Paint(MoonBite, SkyFlat);
	HeroShadow = NewMesh(TEXT("SM_Shadow"), nullptr);
	CrewShadow = NewMesh(TEXT("SM_Shadow"), nullptr);
	Kaiju = NewMesh(TEXT("SM_KaijuShadow"), nullptr);
	BuildFigure(Hero, TEXT("Hero"), HeroJoints);
	BuildFigure(Crew, TEXT("Crew"), CrewJoints);
	Gang.SetNum(3); for (FInkFigure& G : Gang) BuildFigure(G, TEXT("Thug"), ThugJoints);
	for (const InkRun::Outfit& O : InkRun::Story::Outfits)
	{
		FInkMeshPool& Extras = OutfitParts.Add(UTF8_TO_TCHAR(O.Id));
		if (FCStringAnsi::Strcmp(O.Id, "default") == 0) continue;
		for (int32 Part = 0; Part < 2; ++Part) Extras.Free.Add(NewMesh(*FString::Printf(TEXT("SM_Outfit_%s_%s"), UTF8_TO_TCHAR(O.Name), PartNames[Part]), Hero.Parts[Part]));
	}
	for (const TCHAR* Id : { TEXT("jump"), TEXT("slide"), TEXT("coin"), TEXT("power"), TEXT("smash"), TEXT("crash"), TEXT("revive"), TEXT("clear"), TEXT("ui"), TEXT("land"), TEXT("whoosh"), TEXT("rumble") })
	{
		USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/InkRun/Audio/S_%s.S_%s"), Id, Id));
		if (!S) UE_LOG(LogInkRun, Warning, TEXT("Missing sound S_%s"), Id);
		Sounds.Add(Id, S);
	}

	Game.NowUnix = [] { return static_cast<long long>(FDateTime::UtcNow().ToUnixTimestamp()); };
	Game.Today = [] { return std::string(TCHAR_TO_UTF8(*FDateTime::Now().ToString(TEXT("%Y-%m-%d")))); };
	if (FParse::Param(FCommandLine::Get(), TEXT("InkTour")))
	{
		TourFolder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("InkTour"));
		Tour = MakeUnique<InkRun::Tour>(); Tour->Begin(Game);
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
	ShowWorld(); ShowItems();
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

void AInkRunDirector::OnActivation(bool bActive) { if (!bActive && !Tour) Game.Pause(); }

void AInkRunDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Frame++;
	if (Tour) TickTour();
	else
	{
		Game.Tick(DeltaSeconds);
		const std::vector<InkRun::Event> Events = Game.TakeEvents();
		Pages.Tick(Game, Events, DeltaSeconds);
		HandleEvents(Events);
	}
	ShowWorld(); ShowItems();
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

void AInkRunDirector::ShowFigure(FInkFigure& F, const InkRun::Pose& P)
{
	F.Root->SetVisibility(P.bVisible, true);
	if (!P.bVisible) return;
	F.Root->SetRelativeTransform(FTransform(InkToUnrealRotation(P.Pitch, P.Yaw, P.Roll), InkToUnreal(P.Pos), InkToUnrealScale(P.Scale)));
	const FQuat Turn[6] = { FQuat::Identity, FQuat::Identity, InkToUnrealRotation(P.ArmL, 0.f, P.ArmRollL), InkToUnrealRotation(P.ArmR, 0.f, P.ArmRollR), InkToUnrealRotation(P.LegL, 0.f, 0.f), InkToUnrealRotation(P.LegR, 0.f, 0.f) };
	for (int32 i = 0; i < 6; ++i) F.Parts[i]->SetRelativeLocationAndRotation(F.Joints[i] + FVector(0.0, 0.0, i < 2 ? P.Bob * 100.0 : 0.0), Turn[i]);
}

void AInkRunDirector::ShowWorld()
{
	const InkRun::CameraView& V = Game.Camera();
	Camera->SetRelativeLocationAndRotation(InkToUnreal(V.Pos), InkToUnrealRotation(V.PitchDown, 0.f, V.Roll));
	// the core thinks in vertical field of view; Unreal's is horizontal
	FVector2D View(1080.0, 1920.0);
	if (GEngine && GEngine->GameViewport) { FVector2D S; GEngine->GameViewport->GetViewportSize(S); if (S.X > 1.0 && S.Y > 1.0) View = S; }
	Camera->SetFieldOfView(FMath::RadiansToDegrees(2.0 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(V.VerticalFov * 0.5)) * View.X / View.Y)));

	if (AccentInk) AccentInk->SetVectorParameterValue(BaseParam, InkToLinear(Game.Accent()));
	if (AccentFlat) AccentFlat->SetVectorParameterValue(BaseParam, InkToLinear(Game.Accent()));
	if (SkyFlat) SkyFlat->SetVectorParameterValue(BaseParam, InkToLinear(Game.Sky()));

	const bool bMoon = Game.CurrentArea().bCrescentMoon;
	const auto Disc = [](UStaticMeshComponent* C, InkRun::Vec3 At, float Size) { C->SetRelativeTransform(FTransform(FQuat::Identity, InkToUnreal(At), FVector(1.0, Size, Size))); };
	if (bMoon) { Disc(Sun, { 14.f, 52.f, 230.f }, 30.f); Disc(MoonBite, { 6.f, 56.f, 229.f }, 28.f); } else Disc(Sun, { 18.f, 20.f, 230.f }, 44.f);
	MoonBite->SetVisibility(bMoon);

	ShowFigure(Hero, Game.Hero()); ShowFigure(Crew, Game.Crew());
	for (int32 i = 0; i < Gang.Num(); ++i) ShowFigure(Gang[i], Game.Gang()[static_cast<size_t>(i)]);
	const FString Worn = InkToString(Game.Save.Outfit);
	for (TPair<FString, FInkMeshPool>& O : OutfitParts) for (UStaticMeshComponent* C : O.Value.Free) C->SetVisibility(O.Key == Worn && Game.Hero().bVisible);

	const float S = Game.HeroShadowScale();
	HeroShadow->SetVisibility(Game.Hero().bVisible);
	HeroShadow->SetRelativeTransform(FTransform(FQuat::Identity, InkToUnreal({ Game.HeroPos().x, 0.02f, 0.f }), FVector(S * 0.92, S * 1.15, 1.0)));
	CrewShadow->SetVisibility(Game.Crew().bVisible);
	CrewShadow->SetRelativeTransform(FTransform(FQuat::Identity, InkToUnreal({ Game.Crew().Pos.x, 0.015f, Game.Crew().Pos.z }), FVector(0.75, 0.95, 1.0)));
	Kaiju->SetVisibility(Game.KaijuVisible());
	Kaiju->SetRelativeTransform(FTransform(FQuat::Identity, InkToUnreal(Game.KaijuPos()), FVector(Game.KaijuScale())));
}

UStaticMeshComponent* AInkRunDirector::Take(const TCHAR* Name)
{
	FInkMeshPool& P = Pools.FindOrAdd(Name);
	UStaticMeshComponent* C = P.Free.Num() ? P.Free.Pop().Get() : NewMesh(Name, nullptr);
	C->ComponentTags.Reset(); C->ComponentTags.Add(Name);
	C->SetVisibility(true);
	return C;
}

void AInkRunDirector::GiveBack(FInkItemVisual& V)
{
	for (UStaticMeshComponent* C : V.Meshes) { C->SetVisibility(false); Pools.FindOrAdd(C->ComponentTags[0]).Free.Add(C); }
	V.Meshes.Reset();
}

void AInkRunDirector::ShowItems()
{
	for (const InkRun::Item& I : Game.Items())
	{
		if (!I.bVisible) continue;
		FInkItemVisual* V = Items.Find(I.Id);
		const bool bTrack = I.Kind == InkRun::ItemKind::TrackPiece;
		if (!V)
		{
			V = &Items.Add(I.Id);
			V->Meshes.Add(Take(MeshFor(I.Kind)));
			if (bTrack) for (int32 Side = 0; Side < 2; ++Side) V->Meshes.Add(Take(SideMeshes[I.AreaIndex]));
		}
		V->LastSeen = Frame;
		V->Meshes[0]->SetRelativeTransform(FTransform(InkToUnrealRotation(0.f, I.SpinDegrees, 0.f), InkToUnreal(I.Pos), FVector(I.Scale)));
		if (bTrack)
			for (int32 Side = 0; Side < 2; ++Side)      // buildings stand at the roof edge; the left ones are mirrored outward
				V->Meshes[Side + 1]->SetRelativeTransform(FTransform(FQuat::Identity, InkToUnreal({ (Side ? 1.f : -1.f) * Game.T.LaneWidth * 2.05f, 0.f, I.Pos.z + I.SideOffset[Side] }), FVector(1.0, Side ? 1.0 : -1.0, 1.0)));
	}
	for (auto It = Items.CreateIterator(); It; ++It) if (It.Value().LastSeen != Frame) { GiveBack(It.Value()); It.RemoveCurrent(); }
}
