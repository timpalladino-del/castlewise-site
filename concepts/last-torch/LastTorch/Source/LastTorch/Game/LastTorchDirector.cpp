#include "Game/LastTorchDirector.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/STorchPages.h"
#include "Widgets/SWindow.h"
#include "GenericPlatform/GenericApplication.h"
#include "Game/TorchConvert.h"
#include "Game/TorchFigure.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogLastTorch, Log, All);

static const TCHAR* const RoadNames[] = { TEXT("Cliffs"), TEXT("Ocean"), TEXT("Underworld"), TEXT("Causeway"), TEXT("Harbour") };

static FString MeshFor(const Torch::Item& I)
{
	const TCHAR* Skin = I.On == Torch::Road::Causeway ? RoadNames[0] : RoadNames[static_cast<int32>(I.On)];
	if (I.Roll > 0.f) return TEXT("SM_Roller");
	switch (I.What)
	{
	case Torch::Kind::Low: return FString::Printf(TEXT("SM_Low_%s"), Skin);
	case Torch::Kind::High: return FString::Printf(TEXT("SM_High_%s"), Skin);
	case Torch::Kind::Block: return FString::Printf(TEXT("SM_Block_%s"), Skin);
	case Torch::Kind::Bolt: return TEXT("SM_Bolt");
	case Torch::Kind::Relic: return TEXT("SM_Relic");
	case Torch::Kind::Sandals: return TEXT("SM_Sandals");
	case Torch::Kind::Trident: return TEXT("SM_Trident");
	case Torch::Kind::Shield: return TEXT("SM_Shield");
	default: return FString();                                              // an ember is only light
	}
}

ALastTorchDirector::ALastTorchDirector()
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
	P.bOverride_BloomIntensity = true; P.BloomIntensity = .6f;
	P.bOverride_BloomThreshold = true; P.BloomThreshold = 1.1f;
	P.bOverride_VignetteIntensity = true; P.VignetteIntensity = .28f;
	P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = 0.f;
	P.bOverride_LensFlareIntensity = true; P.LensFlareIntensity = 0.f;
	P.bOverride_ColorSaturation = true; P.ColorSaturation = FVector4(1.18, 1.18, 1.18, 1.0);
	P.bOverride_ColorContrast = true; P.ColorContrast = FVector4(1.09, 1.09, 1.09, 1.0);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent); Sun->SetMobility(EComponentMobility::Movable);
	Sun->DynamicShadowDistanceMovableLight = 14000.f; Sun->DynamicShadowCascades = 4; Sun->CascadeDistributionExponent = 2.6f; Sun->ShadowBias = .4f; Sun->bAtmosphereSunLight = false;
	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent); SkyLight->SetMobility(EComponentMobility::Movable); SkyLight->SourceType = SLS_SpecifiedCubemap; SkyLight->bLowerHemisphereIsBlack = false;
	Haze = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
	Haze->SetupAttachment(RootComponent); Haze->SetMobility(EComponentMobility::Movable);
	auto Flame = [this](const TCHAR* Name, float Reach) { UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(Name); L->SetupAttachment(RootComponent); L->SetMobility(EComponentMobility::Movable); L->SetCastShadows(false); L->bUseInverseSquaredFalloff = false; L->LightFalloffExponent = 2.4f; L->AttenuationRadius = Reach; L->SetIntensity(0.f); L->SetLightColor(FLinearColor(1.f, .46f, .17f)); return L; };
	TorchLight = Flame(TEXT("TorchLight"), 1100.f);
	for (const TCHAR* N : { TEXT("FireLight0"), TEXT("FireLight1"), TEXT("FireLight2"), TEXT("FireLight3") }) FireLights.Add(Flame(N, 900.f));
	FxMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Effects"));
	FxMesh->SetupAttachment(RootComponent); FxMesh->SetCastShadow(false); FxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); FxMesh->TranslucencySortPriority = 10; FxMesh->bUseAsyncCooking = true;
}

// ---- assets ----

UStaticMesh* ALastTorchDirector::Mesh(const FString& Name)
{
	if (const TObjectPtr<UStaticMesh>* Known = Meshes.Find(*Name)) return *Known;
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/LastTorch/Meshes/%s.%s"), *Name, *Name));
	if (!M) { MissingAssets++; UE_LOG(LogLastTorch, Error, TEXT("Missing mesh %s. Run Tools/setup.sh to import the art."), *Name); }
	Meshes.Add(*Name, M);
	return M;
}

/// One changeable copy of each material, shared by everything that wears it.
UMaterialInstanceDynamic* ALastTorchDirector::Material(const FString& Name)
{
	if (const TObjectPtr<UMaterialInstanceDynamic>* Known = Materials.Find(*Name)) return *Known;
	UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/LastTorch/Materials/%s.%s"), *Name, *Name));
	if (!M) { MissingAssets++; UE_LOG(LogLastTorch, Error, TEXT("Missing material %s. Run Tools/setup.sh to import the art."), *Name); }
	return Materials.Add(*Name, M ? UMaterialInstanceDynamic::Create(M, this) : nullptr);
}

void ALastTorchDirector::Dress(UPrimitiveComponent* C)
{
	for (int32 i = 0; i < C->GetNumMaterials(); ++i) if (const UMaterialInterface* M = C->GetMaterial(i)) if (!M->IsA<UMaterialInstanceDynamic>()) if (UMaterialInstanceDynamic* D = Material(M->GetName())) C->SetMaterial(i, D);
}

UStaticMeshComponent* ALastTorchDirector::NewMesh(const FString& Name)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->bReceivesDecals = false;
	C->SetStaticMesh(Mesh(Name));
	C->SetCastShadow(Name != TEXT("SM_Sky") && Name != TEXT("SM_Sea") && Name != TEXT("SM_Sea_Harbour") && Name != TEXT("SM_Mountains") && Name != TEXT("SM_Falls") && !Name.StartsWith(TEXT("SM_Bolt")));
	C->SetupAttachment(RootComponent); C->RegisterComponent(); Dress(C);
	return C;
}

UTorchFigure* ALastTorchDirector::NewFigure(const TCHAR* Name, const char* const* Joints, int32 Count, float Bounds)
{
	UTorchFigure* F = NewObject<UTorchFigure>(this);
	F->SetMobility(EComponentMobility::Movable); F->SetCollisionEnabled(ECollisionEnabled::NoCollision); F->SetGenerateOverlapEvents(false); F->SetBoundsScale(Bounds);
	F->SetupAttachment(RootComponent);
	USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/LastTorch/Meshes/%s.%s"), Name, Name));
	if (!M) { MissingAssets++; UE_LOG(LogLastTorch, Error, TEXT("Missing character %s. Run Tools/setup.sh to import the art."), Name); }
	const int32 Lost = F->Setup(M, Joints, Count); if (M && Lost) { MissingAssets++; UE_LOG(LogLastTorch, Error, TEXT("%s has no bone for %d joints"), Name, Lost); }
	F->RegisterComponent(); Dress(F);
	return F;
}

/// The land is one set of large pieces; everything standing on it comes from a list written by Tools/build_world.py.
void ALastTorchDirector::BuildWorld()
{
	const FString Data = FPaths::ProjectContentDir() / TEXT("LastTorch/Data");
	TArray<FString> Lines; FFileHelper::LoadFileToStringArray(Lines, *(Data / TEXT("World.txt")));
	for (const FString& L : Lines) if (!L.IsEmpty()) { UStaticMeshComponent* C = NewMesh(L); if (L == TEXT("SM_Sky")) { Sky = C; Sky->TranslucencySortPriority = -30; } if (L == TEXT("SM_Mountains")) { Mountains = C; C->TranslucencySortPriority = -20; } if (L == TEXT("SM_Falls")) C->TranslucencySortPriority = -5; if (L == TEXT("SM_Road_Ocean_End")) RoadEnds[0] = C; if (L == TEXT("SM_Road_Underworld_End")) RoadEnds[1] = C; }
	if (!RoadEnds[0] || !RoadEnds[1]) { MissingAssets++; UE_LOG(LogLastTorch, Error, TEXT("World.txt does not name the ends of the two roads")); }
	if (!Sky) { MissingAssets++; UE_LOG(LogLastTorch, Error, TEXT("World.txt does not name the sky")); }

	Lines.Reset(); FFileHelper::LoadFileToStringArray(Lines, *(Data / TEXT("Scenery.txt")));
	TMap<FString, TArray<FTransform>> Kinds;
	for (const FString& L : Lines)
	{
		TArray<FString> W; if (L.ParseIntoArrayWS(W) != 8) continue;
		auto N = [&W](int32 i) { return FCString::Atof(*W[i]); };
		const FQuat Turn = FQuat(FVector::UpVector, FMath::DegreesToRadians(N(4))) * FQuat(FVector::RightVector, FMath::DegreesToRadians(N(5))) * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(N(6)));
		Kinds.FindOrAdd(W[0]).Add(FTransform(Turn, TorchToUnreal(Torch::Vec3(N(1), N(2), N(3))), FVector(N(7))));
	}
	int32 Total = 0;
	for (const TPair<FString, TArray<FTransform>>& K : Kinds)
	{
		static const TSet<FString> Meadow = { TEXT("GrassA"), TEXT("GrassB"), TEXT("Poppy"), TEXT("Daisy"), TEXT("Iris") };
		UHierarchicalInstancedStaticMeshComponent* C = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetGenerateOverlapEvents(false); C->bReceivesDecals = false;
		C->SetStaticMesh(Mesh(TEXT("SM_") + K.Key));
		const bool bSmall = Meadow.Contains(K.Key); C->SetCastShadow(!bSmall); if (bSmall) C->SetCullDistances(9000, 12000); else if (K.Key.StartsWith(TEXT("Bush")) || K.Key == TEXT("Bollard") || K.Key == TEXT("Cargo")) C->SetCullDistances(42000, 52000);
		C->SetupAttachment(RootComponent); C->RegisterComponent(); Dress(C);
		C->AddInstances(K.Value, false); Total += K.Value.Num();
	}
	if (Total < 1000) { MissingAssets++; UE_LOG(LogLastTorch, Error, TEXT("Only %d pieces of scenery found in %s"), Total, *Data); }
}

// ---- life cycle ----

void ALastTorchDirector::BeginPlay()
{
	Super::BeginPlay();
	if (UTextureCube* Cube = LoadObject<UTextureCube>(nullptr, TEXT("/Game/LastTorch/Textures/T_Ambient.T_Ambient"))) SkyLight->SetCubemap(Cube); else MissingAssets++;
	Haze->SetFogHeightFalloff(.02f); Haze->SetStartDistance(3500.f); Haze->SetFogMaxOpacity(.80f); Haze->SetFogCutoffDistance(780000.f); Haze->SetDirectionalInscatteringColor(FLinearColor::Black);
	BuildWorld();
	Hero = NewFigure(TEXT("SK_Hero"), Torch::JointName.data(), static_cast<int32>(Torch::JointCount), 2.f);
	Griffin = NewFigure(TEXT("SK_Griffin"), Torch::GriffinJointName.data(), static_cast<int32>(Torch::GriffinJoints), 2.f);
	for (int32 i = 0; i < 3; ++i) { Hydra.Add(NewFigure(TEXT("SK_Hydra"), Torch::HydraJointName.data(), static_cast<int32>(Torch::HydraJoints), 4.f)); Dolphins.Add(NewMesh(TEXT("SM_Dolphin"))); Dolphins[i]->SetVisibility(false); }
	Talos = NewFigure(TEXT("SK_Talos"), Torch::GiantNames.data(), static_cast<int32>(Torch::GiantJoints), 3.f); Talos->SetVisibility(false);
	TorchMesh = NewMesh(TEXT("SM_Torch"));
	for (const TCHAR* N : { TEXT("SM_Chunk"), TEXT("SM_Plank") }) { FTorchVisual Ready; for (int32 i = 0; i < 48; ++i) Ready.Meshes.Add(Take(FString::Printf(TEXT("%s%d"), N, i % 3))); GiveBack(Ready); }      // made before they are needed: a smash must not stutter
	for (const char* Id : Torch::EffectIds) for (int32 i = 0; i < Torch::TakesOf(Id); ++i) Sound(FString(Id) + (i ? FString::FromInt(i) : FString()));
	for (const Torch::VoiceLine& V : Torch::Voices()) Sound(V.Id);
	for (const Torch::TrackInfo& T : Torch::Tracks) Loops.Add(UGameplayStatics::CreateSound2D(this, Sound(T.Id), 1.f, 1.f, 0.f, nullptr, false, false));

	const TCHAR* Line = FCommandLine::Get(); float FilmSeconds = 0.f; FString Names;
	if (FParse::Value(Line, TEXT("TorchFilm="), FilmSeconds) || FParse::Value(Line, TEXT("TorchShots="), Names))
	{
		FString Way; FParse::Value(Line, TEXT("TorchRoad="), Way); FParse::Value(Line, TEXT("TorchFrom="), FilmFrom);
		FilmFolder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("TorchFilm")); FParse::Value(Line, TEXT("TorchOut="), FilmFolder);
		TArray<FString> Parts; Names.ParseIntoArray(Parts, TEXT("+")); for (const FString& P : Parts) Shots.Add(FCString::Atof(*P));
		bFilmNight = Way == TEXT("harbour");
		Pilot = MakeUnique<Torch::AutoPilot>(Way == TEXT("underworld") ? Torch::Road::Underworld : Torch::Road::Ocean); FilmFrames = FMath::RoundToInt(FilmSeconds * 30.f); FilmHold = 120;
		bTimed = FParse::Param(Line, TEXT("TorchTimed")); bFilmLearns = FParse::Param(Line, TEXT("TorchLearn")); FParse::Value(Line, TEXT("TorchPage="), FilmPage);
		if (bFilmLearns) Pilot->Press = [this](Torch::Swipe S) { TapKey(S == Torch::Swipe::Left ? EKeys::Left : S == Torch::Swipe::Right ? EKeys::Right : S == Torch::Swipe::Up ? EKeys::Up : EKeys::Down); };
		if (FilmFrom > 0.f) { FilmStarts(bFilmLearns); const auto Keyed = Pilot->Press; Pilot->Press = nullptr; while (FilmTime < FilmFrom) Step(1.f / 60.f); Pilot->Press = Keyed; SoundLog.Reset(); Logged.fill(-1.f); }
	}

	Pages.bKeys = Pages.bDesktop = PLATFORM_DESKTOP != 0; if (FParse::Param(Line, TEXT("TorchTouch"))) Pages.bKeys = Pages.bDesktop = false;
	if (!Pilot) { FString Kept; if (FFileHelper::LoadFileToString(Kept, *KeptAt())) Pages.Chosen.Read(TCHAR_TO_UTF8(*Kept)); Game.bEasy = Pages.Chosen.bEasy; Game.PipStage = Pages.Chosen.PipStage(); }
	Pages.Host = [this](const char* What) { Asked(What); };

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(this);
		PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
	}
	if (GEngine && GEngine->GameViewport)
	{
		SAssignNew(Widget, STorchPages).Game(&Game).Pages(&Pages);
		GEngine->GameViewport->AddViewportWidgetContent(Widget.ToSharedRef(), 10);
	}
	if (FSlateApplication::IsInitialized()) FSlateApplication::Get().SetAllUserFocusToGameViewport();      // the keys work without a click first
	if (FSlateApplication::IsInitialized()) ActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(this, &ALastTorchDirector::OnActivation);
	if (!Pilot && FParse::Value(Line, TEXT("TorchKeys="), Names)) Names.ParseIntoArray(Keys, TEXT("+"));
	if (!Pilot) FitIn = 5;                                                  // the engine still sets its own size during the first frames
	ShowAll();
	UE_LOG(LogLastTorch, Display, TEXT("Ember Thief ready, %d missing assets"), MissingAssets);
}

void ALastTorchDirector::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Widget && GEngine && GEngine->GameViewport) GEngine->GameViewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	if (Widget) Widget->Detach();
	Widget.Reset();
	if (FSlateApplication::IsInitialized()) FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle);
	Super::EndPlay(Reason);
}

FString ALastTorchDirector::KeptAt() const { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("LastTorch.txt")); }

void ALastTorchDirector::Asked(const char* What)
{
	const FString W = UTF8_TO_TCHAR(What);
	if (W.StartsWith(TEXT("say:"))) Speak(W.Mid(4));
	else if (W == TEXT("hush")) Quiet();
	else if (W == TEXT("save")) { if (!Pilot) FFileHelper::SaveStringToFile(UTF8_TO_TCHAR(Pages.Chosen.Write().c_str()), *KeptAt()); }
	else if (W == TEXT("quit")) FPlatformMisc::RequestExit(false);
	else if (W == TEXT("fullscreen") && !Pilot) { if (Pages.bFullscreen) { FDisplayMetrics M; FSlateApplication::Get().GetDisplayMetrics(M); FSystemResolution::RequestResolutionChange(M.PrimaryDisplayWidth, M.PrimaryDisplayHeight, EWindowMode::WindowedFullscreen); } else FitWindow(); }
}

/// The window is as tall as the screen allows, so the whole page is always in view.
void ALastTorchDirector::FitWindow()
{
	if (!Pages.bDesktop || GIsEditor || !FSlateApplication::IsInitialized()) return;
	FDisplayMetrics M; FSlateApplication::Get().GetDisplayMetrics(M); const FPlatformRect& R = M.PrimaryDisplayWorkAreaRect; const int32 High = FMath::Max(480, R.Bottom - R.Top - 44), Wide = FMath::RoundToInt(High * 9.f / 16.f);
	FSystemResolution::RequestResolutionChange(Wide, High, EWindowMode::Windowed); CentreIn = 12;
}

void ALastTorchDirector::TapKey(const FKey& Key)
{
	if (!FSlateApplication::IsInitialized()) return;
	const FKeyEvent E(Key, FModifierKeysState(), 0, false, 0, 0); FSlateApplication::Get().ProcessKeyDownEvent(E); FSlateApplication::Get().ProcessKeyUpEvent(E);
}

void ALastTorchDirector::OnActivation(bool bActive) { if (!bActive && !Pilot) Game.Pause(); }

void ALastTorchDirector::Step(float Seconds)
{
	if (Pilot) { Pilot->Drive(Game, Seconds); FilmTime += Seconds; }
	Game.Tick(Seconds);
	std::vector<Torch::Event> Events = Game.TakeEvents(); Events.insert(Events.end(), Extra.begin(), Extra.end()); Extra.clear();
	Fx.Tick(Game, Events, Seconds); Pages.Tick(Game, Events, Seconds);
	HandleEvents(Events);

	TickTracks(Seconds);

	// dolphins race her along the sea road
	const bool bSea = Game.bChosen && Game.Branch == Torch::Road::Ocean && Game.S > Torch::Course::ForkAt + 25.f && Game.S < Torch::Course::MergeAt - 260.f && FMath::Fmod(Game.S, 640.f) < 380.f &&      // they come, and leave, and come back
		 Game.Id != Torch::LevelNight && Game.Now == Torch::State::Running;
	for (int32 i = 0; i < 3; ++i)
	{
		FLeap& L = Leaps[i]; constexpr float Takes = 1.25f;
		if (L.T < 0.f) { L.T += Seconds * Game.TimeScale(); if (L.T >= 0.f) { if (!bSea) { L.T = -.3f * static_cast<float>(i + 1); continue; } L.S = Game.S + 20.f + 7.f * static_cast<float>(i); L.X = (i == 1 ? 1.f : -1.f) * (9.5f + 1.6f * static_cast<float>(i)); Extra.push_back({ Torch::EventType::Burst, "splash", Seaside(L.S, L.X), .45f }); } continue; }
		L.T += Seconds * Game.TimeScale(); L.S += Seconds * Game.TimeScale() * 15.f;
		if (L.T > Takes) { Extra.push_back({ Torch::EventType::Burst, "splash", Seaside(L.S, L.X), .5f }); L.T = -.9f - .35f * static_cast<float>(i); }
	}
}

Torch::Vec3 ALastTorchDirector::Seaside(float Along, float Across) const { Torch::Vec3 P = Game.World(Across, 0.f, Along); P.y = .05f; return P; }

void ALastTorchDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Frame++;
	if (FitIn > 0 && --FitIn == 0) FitWindow();
	if (CentreIn > 0 && --CentreIn == 0 && GEngine && GEngine->GameViewport)
	{	// by now the window has its new size; put it in the middle of the screen
		if (const TSharedPtr<SWindow> W = GEngine->GameViewport->GetWindow())
		{
			FDisplayMetrics M; FSlateApplication::Get().GetDisplayMetrics(M); const FPlatformRect& R = M.PrimaryDisplayWorkAreaRect; const FVector2f Size(W->GetSizeInScreen());
			W->MoveWindowTo(FVector2f((R.Left + R.Right - Size.X) * .5f, static_cast<float>(R.Top))); const FVector2f At(W->GetPositionInScreen());
			UE_LOG(LogLastTorch, Display, TEXT("Window %.0f x %.0f at %.0f, %.0f; room on the screen from %d, %d to %d, %d"), Size.X, Size.Y, At.X, At.Y, R.Left, R.Top, R.Right, R.Bottom);
		}
	}
	if (Keys.Num() > 0 && (KeyIn -= DeltaSeconds) <= 0.f)
	{
		KeyIn = 1.5f; TapKey(FKey(*Keys[0])); FVector2D V(0.0, 0.0); if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(V);
		UE_LOG(LogLastTorch, Display, TEXT("Key %s: page %d, on '%s', state %d, S %.0f, view %.0f x %.0f"), *Keys[0], static_cast<int32>(Pages.Open), UTF8_TO_TCHAR(Pages.Focused().c_str()), static_cast<int32>(Game.Now), Game.S, V.X, V.Y); Keys.RemoveAt(0);
	}
	if (Pilot) TickFilm(); else Step(FMath::Min(DeltaSeconds, .1f));
	ShowAll();
}

/// -TorchRoad=harbour goes straight to the long night; the other roads begin on the mountain.
void ALastTorchDirector::FilmStarts(bool bLearn) { if (bFilmNight) Game.Begin(Torch::LevelNight, bLearn); else Game.Journey(bLearn); }

/// Plays by itself at a fixed 30 frames a second, however long each takes to draw, and saves every frame or only the chosen moments.
void ALastTorchDirector::TickFilm()
{
	if (FilmHold > 0) { FilmHold--; return; }                               // time for shaders and textures to arrive
	if (bTimed)
	{
		const float Dt = GetWorld()->GetDeltaSeconds(); if (Game.Now == Torch::State::Title) FilmStarts(false); if (FilmFrame++ > 30) Times.Add(Dt); Step(FMath::Min(Dt, .1f)); if (FilmTime - FilmFrom < static_cast<float>(FilmFrames) / 30.f) return;
		Times.Sort(); float All = 0.f; for (float T : Times) All += T; const int32 N = Times.Num();
		UE_LOG(LogLastTorch, Display, TEXT("Timed: %d frames, %.1f a second, middle %.1f ms, slowest in a hundred %.1f ms, slowest %.1f ms"), N, static_cast<float>(N) / All, Times[N / 2] * 1000.f, Times[N * 99 / 100] * 1000.f, Times.Last() * 1000.f); FPlatformMisc::RequestExit(false); FilmHold = MAX_int32; return;
	}
	const bool bStills = Shots.Num() > 0;
	if (FilmFrame >= (bStills ? Shots.Num() : FilmFrames))
	{
		FFileHelper::SaveStringToFile(SoundLog, *(FilmFolder / TEXT("sound.txt")));
		UE_LOG(LogLastTorch, Display, TEXT("Film done: %d frames, %d missing assets"), FilmFrame, MissingAssets); FPlatformMisc::RequestExit(false); FilmHold = MAX_int32; return;
	}
	if (bStills)
	{
		// the last seconds before each picture are drawn as usual so that everything in it has arrived
		if (Game.Now == Torch::State::Title && Shots[FilmFrame] > 0.f && FilmTime <= 0.f) FilmStarts(false);
		while (FilmTime < Shots[FilmFrame] - .2f) Step(1.f / 60.f);
		if (FilmTime < Shots[FilmFrame]) { Step(1.f / 60.f); return; }
		if (!FilmPage.IsEmpty())
		{	// -TorchPage=<name>: that page, a moment after it opened
			static const TMap<FString, Torch::Page> Names = { { TEXT("story"), Torch::Page::Story }, { TEXT("lesson"), Torch::Page::Lesson }, { TEXT("moves"), Torch::Page::Moves }, { TEXT("howto"), Torch::Page::HowTo }, { TEXT("settings"), Torch::Page::Settings }, { TEXT("map"), Torch::Page::Map }, { TEXT("scores"), Torch::Page::Scores }, { TEXT("village"), Torch::Page::Village } };
			if (FilmPage == TEXT("village")) { Pages.Chosen.Carried = 356; Pages.Chosen.Seen = 7; }
			if (FilmPage == TEXT("map") || FilmPage == TEXT("scores")) { Pages.Chosen.Enter(Torch::LevelTheft, 63662, 3); Pages.Chosen.Enter(Torch::LevelTheft, 48210, 2); Pages.Chosen.Enter(Torch::LevelTheft, 31870, 1); }
			if (FilmPage == TEXT("pause")) Game.Pause(); else if (const Torch::Page* P = Names.Find(FilmPage)) Pages.Show(*P);
			const int32 Wait = FilmPage == TEXT("story") ? 660 : 480; FilmPage.Reset(); for (int32 i = 0; i < Wait; ++i) TickPages(1.f / 60.f); FilmHold = 5; return;
		}
		FScreenshotRequest::RequestScreenshot(FilmFolder / FString::Printf(TEXT("shot%06.2f.png"), Shots[FilmFrame]), true, false); FilmFrame++; FilmHold = 3; return;
	}
	if (bFilmLearns && FilmFrom <= 0.f) { for (int32 At : { 90, 90 + 630, 90 + 630 + 135, 90 + 630 + 135 + 120 }) if (FilmFrame == At) TapKey(EKeys::Enter); }      // title, story, "first time?", moves, and off she goes
	else if (FilmFrom <= 0.f && FilmFrame == 75) FilmStarts(false);       // two and a half seconds of the title page first
	if (FilmFrom <= 0.f && !bFilmLearns && FilmFrame < 75) { for (int32 i = 0; i < 2; ++i) TickPages(1.f / 60.f); }
	else for (int32 i = 0; i < 2; ++i) Step(1.f / 60.f);
	FScreenshotRequest::RequestScreenshot(FilmFolder / FString::Printf(TEXT("%05d.png"), FilmFrame++), true, false);
}

void ALastTorchDirector::TickPages(float Seconds)
{
	if (FilmFrames == 0 && Pages.Today == 0) { const FDateTime Now = FDateTime::Now(); Pages.Today = Now.GetYear() * 10000 + Now.GetMonth() * 100 + Now.GetDay(); }
	Game.Tick(Seconds); const std::vector<Torch::Event> E = Game.TakeEvents(); Fx.Tick(Game, E, Seconds); Pages.Tick(Game, E, Seconds); TickTracks(Seconds);
}

// ---- sound ----

USoundBase* ALastTorchDirector::Sound(const FString& Id)
{
	if (const TObjectPtr<USoundBase>* Known = Sounds.Find(FName(*Id))) return *Known;
	USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/LastTorch/Audio/S_%s.S_%s"), *Id, *Id));
	if (!S) { MissingAssets++; UE_LOG(LogLastTorch, Warning, TEXT("Missing sound S_%s"), *Id); }
	return Sounds.Add(FName(*Id), S);
}

void ALastTorchDirector::Play(const FString& Id, float Volume)
{
	FString Take = Id; if (const int32 N = Torch::TakesOf(TCHAR_TO_UTF8(*Id)); N > 1) { int32& Was = LastTake.FindOrAdd(FName(*Id)); Was = (Was + FMath::RandRange(1, N - 1)) % N; if (Was) Take += FString::FromInt(Was); }
	if (Pilot) { if (Shots.Num() == 0) SoundLog += FString::Printf(TEXT("%.3f %s %.2f\n"), static_cast<double>(FilmFrame) / 30.0, *Take, static_cast<double>(Volume)); return; }
	if (USoundBase* S = Sound(Take)) UGameplayStatics::PlaySound2D(this, S, Volume * static_cast<float>(Pages.Chosen.Sound) / 8.f, Id.StartsWith(TEXT("ember")) ? 1.f : FMath::FRandRange(.96f, 1.04f));      // the embers are notes of a tune and have to stay in tune
}

void ALastTorchDirector::Speak(const FString& Id)
{
	const Torch::VoiceLine* V = Torch::FindVoice(TCHAR_TO_UTF8(*Id)); if (!V) return;
	Quiet(); VoiceLeft = V->Seconds; if (Pilot) { if (Shots.Num() == 0) SoundLog += FString::Printf(TEXT("%.3f %s 1.00\n"), static_cast<double>(FilmFrame) / 30.0, *Id); return; }
	if (USoundBase* S = Sound(Id)) Voice = UGameplayStatics::SpawnSound2D(this, S, FMath::Max(.001f, static_cast<float>(Pages.Chosen.Sound) / 8.f));
}

void ALastTorchDirector::Quiet() { if (Voice) Voice->FadeOut(.15f, 0.f); Voice = nullptr; VoiceLeft = 0.f; }

/// Music and air glide to where the core wants them. A track starts when it is first needed and stops when it has faded.
void ALastTorchDirector::TickTracks(float Seconds)
{
	VoiceLeft = FMath::Max(0.f, VoiceLeft - Seconds); if (Voice) Voice->SetPaused(Game.Now == Torch::State::Paused);
	const Torch::Levels Want = Torch::Mix(Game, Pages.Open, VoiceLeft > .25f);
	for (int32 i = 0; i < Torch::TrackCount; ++i)
	{
		const size_t k = static_cast<size_t>(i); const float Was = Loud[k], Now = Torch::MoveTowards(Was, Want[k], Seconds * (Want[k] > Was ? .45f : .60f)); Loud[k] = Now;
		if (Pilot) { if (Shots.Num() == 0 && Now != Logged[k] && (FMath::Abs(Now - Logged[k]) > .03f || Now == Want[k])) { Logged[k] = Now; SoundLog += FString::Printf(TEXT("%.3f ~%s %.3f\n"), static_cast<double>(FilmFrame) / 30.0, UTF8_TO_TCHAR(Torch::Tracks[i].Id), static_cast<double>(Now)); } continue; }
		UAudioComponent* C = Loops.IsValidIndex(i) ? Loops[i].Get() : nullptr; if (!C) continue;
		if (Now > 0.f && !C->IsPlaying()) C->Play(Torch::Tracks[i].From); else if (Now <= 0.f && C->IsPlaying()) { C->Stop(); continue; }
		if (Now > 0.f) C->SetVolumeMultiplier(FMath::Max(.001f, Now * static_cast<float>(Torch::Tracks[i].bMusic ? Pages.Chosen.Music : Pages.Chosen.Sound) / (Torch::Tracks[i].bMusic ? 7.f : 8.f)));
	}
}

void ALastTorchDirector::HandleEvents(const std::vector<Torch::Event>& Events)
{
	for (const Torch::Event& E : Events) if (E.Type == Torch::EventType::Sound) { const FString Id = UTF8_TO_TCHAR(E.Text.c_str()); if (Id.StartsWith(TEXT("vo_"))) Speak(Id); else Play(Id, E.Value); }
}

// ---- showing the core's state ----

void ALastTorchDirector::ShowAll() { ShowView(); ShowItems(); ShowFigures(); ShowDolphins(); ShowEffects(); }

void ALastTorchDirector::ShowView()
{
	const Torch::CameraView& V = Game.Camera();
	Torch::Vec3 Right, Up, Ahead; V.Axes(Right, Up, Ahead);
	Camera->SetRelativeLocationAndRotation(TorchToUnreal(V.Pos), FRotationMatrix::MakeFromXZ(TorchToUnrealDirection(Ahead), TorchToUnrealDirection(Up)).ToQuat());
	FVector2D View(1080.0, 1920.0);
	if (GEngine && GEngine->GameViewport) { FVector2D S; GEngine->GameViewport->GetViewportSize(S); if (S.X > 1.0 && S.Y > 1.0) View = S; }
	Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(V.HalfWidthTan(static_cast<float>(View.X / View.Y)))));

	const Torch::Mood M = Game.Light();
	Sun->SetRelativeRotation((-TorchToUnrealDirection(M.SunTo)).Rotation()); Sun->SetLightColor(TorchToLinear(M.Sun), false); Sun->SetIntensity(M.SunPower * 4.6f);
	SkyLight->SetLightColor(TorchToLinear(M.Ambient)); SkyLight->SetIntensity(M.AmbientPower * 1.5f);
	Haze->SetFogInscatteringColor(TorchToLinear(M.Haze)); Haze->SetFogDensity(.0042f * M.HazeThick);
	if (Mountains) Mountains->SetRelativeLocation(FVector(TorchToUnreal(V.Pos).X - 85000.0, TorchToUnreal(V.Pos).Y - 3000.0, 0.0));      // the far ranges go along with her: the road is longer than they are wide. They were drawn round (30, 850)
	if (Sky) Sky->SetRelativeLocation(FVector(TorchToUnreal(V.Pos).X, TorchToUnreal(V.Pos).Y, 0.0));

	// what every material needs to know: where her light reaches, where the sun is, and how far the storm has come
	const FVector Her = TorchToUnreal(Game.Hero().Frame.Local(Game.X.x, Game.Y)); const FLinearColor Reach(static_cast<float>(Her.X), static_cast<float>(Her.Y), static_cast<float>(Her.Z), M.Wake * 100.f);
	const FVector Light = TorchToUnrealDirection(M.SunTo); FLinearColor Day = TorchToLinear(M.Sun) * M.SunPower, Soft = TorchToLinear(M.Ambient) * M.AmbientPower;
	for (const TPair<FName, TObjectPtr<UMaterialInstanceDynamic>>& P : Materials)
		if (UMaterialInstanceDynamic* D = P.Value) D->SetVectorParameterValue(TEXT("Reach"), Reach);
	for (const TCHAR* N : { TEXT("M_Sky"), TEXT("M_Sea"), TEXT("M_Far"), TEXT("M_Falls"), TEXT("M_Leaf"), TEXT("MI_Hero"), TEXT("MI_Griffin"), TEXT("MI_Hydra"), TEXT("MI_Talos") })
		if (UMaterialInstanceDynamic* D = Material(N))
		{
			D->SetScalarParameterValue(TEXT("Storm"), M.Storm); D->SetScalarParameterValue(TEXT("Stars"), M.bStars ? 1.f - Game.Dawn : 0.f); D->SetVectorParameterValue(TEXT("SkyTint"), FLinearColor(M.SkyTint.r, M.SkyTint.g, M.SkyTint.b)); D->SetVectorParameterValue(TEXT("Haze"), TorchToLinear(M.Haze));
			D->SetVectorParameterValue(TEXT("SunTo"), FLinearColor(static_cast<float>(Light.X), static_cast<float>(Light.Y), static_cast<float>(Light.Z))); D->SetVectorParameterValue(TEXT("SunColour"), Day); D->SetVectorParameterValue(TEXT("Soft"), Soft);
			D->SetVectorParameterValue(TEXT("Deep"), TorchToLinear(M.Sea)); D->SetVectorParameterValue(TEXT("Shallow"), TorchToLinear(M.SeaShallow));
		}
	// her own speed is the wind in her hair; standing still there is only a breeze off the sea
	const FVector Front = TorchToUnrealDirection(Game.Hero().Frame.Ahead); const float Gust = FMath::Clamp(1.6f + Game.Speed() * .30f, 1.6f, 8.5f);
	for (const TCHAR* N : { TEXT("MI_Hero"), TEXT("MI_Griffin") }) if (UMaterialInstanceDynamic* D = Material(N)) D->SetVectorParameterValue(TEXT("Wind"), FLinearColor(static_cast<float>(-Front.X) * Gust, static_cast<float>(-Front.Y) * Gust, Gust * .05f));
	if (UMaterialInstanceDynamic* D = Material(TEXT("MI_Hero"))) D->SetScalarParameterValue(TEXT("Charge"), Game.Dash * (1.f - .8f * Game.Surf));
	if (UMaterialInstanceDynamic* D = Material(TEXT("MI_Talos"))) { D->SetScalarParameterValue(TEXT("Heat"), Game.Giant.Heat); D->SetScalarParameterValue(TEXT("Kind"), Game.Giant.Kind_); }
}

UStaticMeshComponent* ALastTorchDirector::Take(const FString& Name)
{
	FTorchMeshPool& P = Pools.FindOrAdd(*Name);
	UStaticMeshComponent* C = P.Free.Num() ? P.Free.Pop().Get() : NewMesh(Name);
	C->ComponentTags.Reset(); C->ComponentTags.Add(*Name); C->SetVisibility(true);
	return C;
}

void ALastTorchDirector::GiveBack(FTorchVisual& V)
{
	for (UStaticMeshComponent* C : V.Meshes) { C->SetVisibility(false); Pools.FindOrAdd(C->ComponentTags[0]).Free.Add(C); }
	V.Meshes.Reset();
}

void ALastTorchDirector::ShowItems()
{
	constexpr int32 Pieces = 16; constexpr float PiecesLast = 1.4f;
	auto Seen = [this](uint32 Id, bool& bNew) { FTorchVisual* V = Items.Find(Id); bNew = !V; if (!V) V = &Items.Add(Id); V->LastSeen = Frame; return V; };
	for (const Torch::Item& I : Game.Items)
	{
		if (!Game.IsShown(I) || I.What == Torch::Kind::Ember || I.By != Torch::Magic::None) continue;      // what a god sends is only light
		const Torch::Spot Here = Game.SpotOf(I); bool bNew = false;
		if (I.bBroken)
		{
			// knocked over: the thing itself goes and pieces of it fly on along the road
			if (!Torch::IsObstacle(I.What) || I.Broken > PiecesLast) continue;
			FTorchVisual* V = Seen(I.Id | 0x80000000u, bNew); if (bNew) for (int32 k = 0; k < Pieces; ++k) V->Meshes.Add(Take((I.On == Torch::Road::Harbour ? FString(TEXT("SM_Plank")) : FString(TEXT("SM_Chunk"))) + FString::FromInt(k % 3)));
			Torch::Random R(I.Id * 31u + 7u); const float T = I.Broken, Wide = 1.1f * static_cast<float>(I.Lanes);
			for (UStaticMeshComponent* C : V->Meshes)
			{
				const float X = R.Range(-Wide, Wide), H = R.Range(.2f, I.What == Torch::Kind::Low ? .8f : 1.9f); const Torch::Vec3 Kick = I.Fly * R.Range(.5f, 1.3f) + Here.Right * (X * 2.2f + R.Range(-2.f, 2.f)) + Torch::Vec3(0.f, R.Range(1.f, 5.f), 0.f); const float Spin = R.Range(4.f, 12.f) * T;
				Torch::Vec3 P = Here.Local(I.X + X, H) + Kick * T; P.y -= 10.f * T * T; const FVector Axis = FVector(R.Range(-1.f, 1.f), R.Range(-1.f, 1.f), R.Range(-1.f, 1.f)).GetSafeNormal();
				C->SetRelativeTransform(FTransform(FQuat(Axis, Spin), TorchToUnreal(P), FVector(R.Range(.6f, 1.3f) * FMath::Clamp((PiecesLast - T) * 3.f, 0.01f, 1.f))));
			}
			continue;
		}
		FTorchVisual* V = Seen(I.Id, bNew); if (bNew) V->Meshes.Add(Take(MeshFor(I)));
		FQuat Turn = TorchToUnreal(Here.Turn()); float Lift = 0.f, Size = 1.f;
		if (!Torch::IsObstacle(I.What)) { Turn = Turn * FQuat(FVector::UpVector, I.Spin); Lift = .1f * FMath::Sin(I.Spin * 1.3f); Size = I.What == Torch::Kind::Bolt ? 1.15f : 1.f; }
		if (I.What == Torch::Kind::Shield) { Turn = TorchToUnreal(Here.Turn()) * FQuat(FVector::UpVector, UE_PI + .55f * FMath::Sin(I.Spin * 1.4f)); Size = 1.75f; }      // the face never looks away for long
		if (I.What == Torch::Kind::Sandals) Size = 1.5f;
		if (Torch::IsObstacle(I.What)) Size = FMath::Clamp((Game.S + 205.f - I.S) / 12.f, .05f, 1.f);      // far ones grow out of the ground instead of popping up
		if (I.Roll > 0.f) { Turn = TorchToUnreal(Here.Turn() * Torch::Quat::Axis(Torch::Vec3(1.f, 0.f, 0.f), -I.Rolled / 1.03f)); Lift = 1.02f * Size; }      // a drum turns about its middle
		V->Meshes[0]->SetRelativeTransform(FTransform(Turn, TorchToUnreal(Here.Local(I.X, I.Y + Lift)), FVector(Size)));
	}
	for (int32 i = 0; i < 2; ++i) if (RoadEnds[i]) RoadEnds[i]->SetVisibility(!Game.bChosen || Game.Branch == (i ? Torch::Road::Underworld : Torch::Road::Ocean));      // where the roads grow together, only hers is there
	TArray<TPair<float, FVector>, TInlineAllocator<8>> Lit; const float Blaze = FMath::Min(1.f, Game.Dawn * 8.f); if (Blaze > 0.f) Lit.Add({ 3.f * Blaze, TorchToUnreal(Game.Bowl() + Torch::Vec3(0.f, 1.9f, 0.f)) });
	for (int32 k = 0; k < static_cast<int32>(Game.Braziers.size()); ++k)
	{
		const Torch::Brazier& B = Game.Braziers[static_cast<size_t>(k)]; const float Ahead = B.S - Game.S;
		if (Ahead < (Game.IsHome() ? -760.f : Game.Now == Torch::State::Won ? -90.f : -16.f) || Ahead > 260.f || (Game.bChosen && (B.On == Torch::Road::Ocean || B.On == Torch::Road::Underworld) && B.On != Game.Branch)) continue;
		const Torch::Spot Here = Torch::Course::On(B.On, B.S - Torch::Course::StartOf(B.On)); bool bNew = false;
		FTorchVisual* V = Seen(static_cast<uint32>(k) | 0x40000000u, bNew); if (bNew) V->Meshes.Add(Take(TEXT("SM_Brazier")));
		V->Meshes[0]->SetRelativeTransform(FTransform(TorchToUnreal(Here.Turn()), TorchToUnreal(Here.Local(B.X, 0.f)))); if (B.Lit > .02f && Ahead > (Game.Now == Torch::State::Won ? -60.f : -7.f)) Lit.Add({ B.Lit, TorchToUnreal(Here.Local(B.X, 2.1f)) });
	}
	std::vector<Torch::Prop> Loose = Game.Props(); Fx.Props(Loose);
	for (const Torch::Prop& T : Loose)
	{
		bool bNew = false; FTorchVisual* V = Seen(static_cast<uint32>(T.Key) | 0x20000000u, bNew); if (bNew) V->Meshes.Add(Take(UTF8_TO_TCHAR(T.Mesh)));
		V->Meshes[0]->SetRelativeTransform(FTransform(TorchToUnreal(T.Turn), TorchToUnreal(T.P), FVector(FMath::Max(.01f, T.Size))));
	}
	for (auto It = Items.CreateIterator(); It; ++It) if (It.Value().LastSeen != Frame) { GiveBack(It.Value()); It.RemoveCurrent(); }

	const float Flicker = 1.f + .10f * FMath::Sin(Game.Clock * 23.f) + .07f * FMath::Sin(Game.Clock * 37.f + 1.f);
	for (int32 i = 0; i < FireLights.Num(); ++i) { const bool bOn = Lit.IsValidIndex(i); FireLights[i]->SetIntensity(bOn ? 3.2f * Lit[i].Key * Flicker : 0.f); if (bOn) FireLights[i]->SetRelativeLocation(Lit[i].Value); FireLights[i]->SetAttenuationRadius(i == 0 && Blaze > 0.f ? 3200.f : 900.f); }
	const Torch::Figure& F = Game.Hero(); const Torch::Quat H = F.Frame.Turn(); const Torch::Vec3 Grip = F.Frame.Pos + H.Rotate(F.Hold.Grip), Top = Grip + H.Rotate(F.Hold.Up) * .55f;
	TorchMesh->SetRelativeTransform(FTransform(TorchToUnreal(H * Torch::Quat::FromTo(Torch::Vec3(0.f, 1.f, 0.f), F.Hold.Up)), TorchToUnreal(Grip)));
	TorchLight->SetRelativeLocation(TorchToUnreal(Top)); TorchLight->SetIntensity((1.f + 2.6f * Game.Flame) * Flicker * (Game.Now == Torch::State::Fallen ? .1f : 1.f));
}

void ALastTorchDirector::ShowFigures()
{
	const Torch::Figure& F = Game.Hero(); const Torch::Quat H = F.Frame.Turn(); std::array<Torch::Quat, Torch::JointCount> Turn; std::array<Torch::Vec3, Torch::JointCount> At;
	for (size_t j = 0; j < Torch::JointCount; ++j) { Turn[j] = H * F.Body.Turn[j]; At[j] = F.Frame.Pos + H.Rotate(F.Body.At[j]); }
	Hero->Show(At[0], Turn.data(), At.data());
	const Torch::GriffinPose& G = Game.Griffin(); { float Big[Torch::GriffinJoints]; for (float& B : Big) B = G.Size; Griffin->Show(G.Pos, G.Bone.data(), G.At.data(), Big); }
	for (int32 i = 0; i < Hydra.Num(); ++i)
	{
		const Torch::HydraHead& D = Game.Boss.Heads[static_cast<size_t>(i)];
		if (D.bShown && Game.Id != Torch::LevelNight) Hydra[i]->Show(D.At[6], D.Turn.data(), D.At.data(), D.Size.data()); else if (Hydra[i]->IsVisible()) Hydra[i]->SetVisibility(false);
	}
	const Torch::Talos& Giant = Game.Giant; const bool bGiant = Giant.bShown && Game.Id == Torch::LevelNight;
	if (bGiant) Talos->Show(Giant.At[Torch::GHips], Giant.Turn.data(), Giant.At.data()); else if (Talos->IsVisible()) Talos->SetVisibility(false);
}

void ALastTorchDirector::ShowDolphins()
{
	for (int32 i = 0; i < Dolphins.Num(); ++i)
	{
		const FLeap& L = Leaps[i]; const bool bUp = L.T >= 0.f; if (Dolphins[i]->IsVisible() != bUp) Dolphins[i]->SetVisibility(bUp); if (!bUp) continue;
		const float K = L.T / 1.25f; const Torch::Spot Here = Torch::Course::Where(L.S, Game.Branch); Torch::Vec3 P = Seaside(L.S, L.X); P.y += 4.1f * FMath::Sin(K * UE_PI) - .7f;
		Dolphins[i]->SetRelativeTransform(FTransform(TorchToUnreal(Here.Turn()) * FQuat(FVector::RightVector, -FMath::Cos(K * UE_PI) * .95f) * FQuat(FVector::UpVector, UE_HALF_PI), TorchToUnreal(P), FVector(1.15f)));
	}
}

void ALastTorchDirector::FillSection(int32 Section, const std::vector<Torch::FxVertex>& From, UMaterialInstanceDynamic* With)
{
	if (!Capacity.IsValidIndex(Section)) Capacity.SetNumZeroed(Section + 1);
	const int32 Used = static_cast<int32>(From.size()); const bool bGrow = Used > Capacity[Section] || Capacity[Section] == 0;
	if (bGrow) Capacity[Section] = FMath::Max(3000, FMath::DivideAndRoundUp(Used * 3 / 2, 300) * 300);
	const int32 N = Capacity[Section]; TArray<FVector> P; TArray<FVector2D> UV; TArray<FColor> C; const FVector Idle = Used ? TorchToUnreal(From[0].P) : TorchToUnreal(Game.Hero().Frame.Pos);
	P.Init(Idle, N); UV.SetNumZeroed(N); C.SetNumZeroed(N);                  // what is not needed shrinks to a point
	for (int32 i = 0; i < Used; ++i) { const Torch::FxVertex& V = From[static_cast<size_t>(i)]; P[i] = TorchToUnreal(V.P); UV[i] = FVector2D(V.U, V.V); C[i] = TorchToColor(V.C); }
	if (!bGrow) { FxMesh->UpdateMeshSection(Section, P, TArray<FVector>(), UV, C, TArray<FProcMeshTangent>()); return; }
	TArray<int32> T; T.SetNum(N); for (int32 i = 0; i < N; ++i) T[i] = i;
	FxMesh->CreateMeshSection(Section, P, T, TArray<FVector>(), UV, C, TArray<FProcMeshTangent>(), false); FxMesh->SetMaterial(Section, With);
}

void ALastTorchDirector::ShowEffects()
{
	Fx.Build(Game, Layer);
	FillSection(0, Layer.Dust, Material(TEXT("M_Dust"))); FillSection(1, Layer.Flame, Material(TEXT("M_Flame"))); FillSection(2, Layer.Glow, Material(TEXT("M_Glow_Fx")));
}
