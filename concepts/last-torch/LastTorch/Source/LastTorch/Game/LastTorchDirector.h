#pragma once
#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "GameFramework/Actor.h"
#include "Sim/TorchAutoPilot.h"
#include "Sim/TorchFx.h"
#include "Sim/TorchHud.h"
#include "Sim/TorchMix.h"
#include "LastTorchDirector.generated.h"

class STorchPages;
class UAudioComponent;
class UCameraComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UProceduralMeshComponent;
class USkyLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTorchFigure;

/// The meshes standing in for one thing on the road.
USTRUCT()
struct FTorchVisual
{
	GENERATED_BODY()
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Meshes;
	uint32 LastSeen = 0;
};

USTRUCT()
struct FTorchMeshPool
{
	GENERATED_BODY()
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Free;
};

/// Owns the game core and shows it: world, figures, light, effects, sounds and the pages.
/// All rules live in Sim/, which knows nothing about Unreal.
UCLASS()
class ALastTorchDirector : public AActor
{
	GENERATED_BODY()
public:
	ALastTorchDirector();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	/// An arrow key: her move when she runs, a step through the buttons on a page.
	void Move(Torch::Swipe S) { Pages.bKeys = true; if (IsRunning()) Game.OnSwipe(S); else Pages.Navigate(Game, S); }
	void Confirm() { Pages.bKeys = true; Pages.Confirm(Game); }
	void Back() { Pages.bKeys = true; Pages.Back(Game); }
	bool IsRunning() const { return Game.Now == Torch::State::Running; }

	Torch::Game Game;
	Torch::Hud Pages;

private:
	UStaticMesh* Mesh(const FString& Name);
	UStaticMeshComponent* NewMesh(const FString& Name);
	UMaterialInstanceDynamic* Material(const FString& Name);
	void Dress(UPrimitiveComponent* C);
	UTorchFigure* NewFigure(const TCHAR* Name, const char* const* Joints, int32 Count, float Bounds);
	UStaticMeshComponent* Take(const FString& Name);
	void GiveBack(FTorchVisual& V);
	void BuildWorld();
	void Step(float Seconds);
	void ShowAll();
	void ShowView();
	void ShowItems();
	void ShowFigures();
	void ShowDolphins();
	void ShowEffects();
	void FillSection(int32 Section, const std::vector<Torch::FxVertex>& From, UMaterialInstanceDynamic* With);
	void HandleEvents(const std::vector<Torch::Event>& Events);
	void Play(const FString& Id, float Volume);
	void Speak(const FString& Id);                                            // one voice at a time
	void Quiet();
	void TickTracks(float Seconds);
	void TickPages(float Seconds);                                            // the pages while the world stands still
	USoundBase* Sound(const FString& Id);
	Torch::Vec3 Seaside(float Along, float Across) const;                     // a point on the water beside the road
	void OnActivation(bool bActive);
	void TickFilm();
	void Asked(const char* What);                                             // the pages want something only the host can do
	FString KeptAt() const;
	void FitWindow();
	void FilmStarts(bool bLearn);
	void TapKey(const FKey& Key);                                             // goes through the whole input system, like a real key

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Haze;
	UPROPERTY() TObjectPtr<UPointLightComponent> TorchLight;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> FireLights;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Sky;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mountains;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RoadEnds[2];
	UPROPERTY() TObjectPtr<UStaticMeshComponent> TorchMesh;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> FxMesh;
	UPROPERTY() TObjectPtr<UTorchFigure> Hero;
	UPROPERTY() TObjectPtr<UTorchFigure> Griffin;
	UPROPERTY() TArray<TObjectPtr<UTorchFigure>> Hydra;
	UPROPERTY() TObjectPtr<UTorchFigure> Talos;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Dolphins;
	UPROPERTY() TMap<FName, TObjectPtr<UStaticMesh>> Meshes;
	UPROPERTY() TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Materials;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TMap<FName, FTorchMeshPool> Pools;
	UPROPERTY() TMap<uint32, FTorchVisual> Items;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Loops;                     // one for every Torch::Track
	UPROPERTY() TObjectPtr<UAudioComponent> Voice;

	Torch::Effects Fx;
	Torch::FxLayer Layer;
	std::vector<Torch::Event> Extra;                                          // splashes of the dolphins, which the rules know nothing about
	struct FLeap { float T = -1.f, S = 0.f, X = 0.f; };
	TStaticArray<FLeap, 3> Leaps;
	TArray<int32> Capacity;
	TSharedPtr<STorchPages> Widget;
	FDelegateHandle ActivationHandle;
	uint32 Frame = 0;
	int32 MissingAssets = 0;
	Torch::Levels Loud{}, Logged{}; float VoiceLeft = 0.f; TMap<FName, int32> LastTake;

	TUniquePtr<Torch::AutoPilot> Pilot;                                       // -TorchFilm=<seconds>: play itself and save every frame at 30 a second
	bool bFilmNight = false;                                                  // -TorchRoad=harbour
	TArray<float> Shots;                                                      // -TorchShots=1.5+7+14: play itself and save these moments only
	FString FilmFolder, SoundLog, FilmPage;
	TArray<FString> Keys; float KeyIn = 2.5f;                                 // -TorchKeys=Down+Right+Enter: a key every second and a half, to try the real game out
	int32 FitIn = 0, CentreIn = 0;
	bool bFilmLearns = false;                                                 // -TorchLearn: from the first page through the lesson, with real key presses
	float FilmTime = 0.f, FilmFrom = 0.f;
	bool bTimed = false; TArray<float> Times;                                 // -TorchTimed: play in real time, save no pictures, and say how long the frames took
	int32 FilmHold = 0, FilmFrames = 0, FilmFrame = 0;
};
