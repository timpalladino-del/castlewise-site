#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/InkStreet.h"
#include "Sim/InkTour.h"
#include "InkRunDirector.generated.h"

class SInkPages;
class UCameraComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInkFigure;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USkyLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/// The meshes standing in for one obstacle, coin or piece of street.
USTRUCT()
struct FInkVisual
{
	GENERATED_BODY()
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Meshes;
	uint32 LastSeen = 0;
};

USTRUCT()
struct FInkMeshPool
{
	GENERATED_BODY()
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Free;
};

/// Owns the game core and shows it: street, figures, light, effects, sounds, saving and the pages.
/// All rules live in Sim/, which knows nothing about Unreal.
UCLASS()
class AInkRunDirector : public AActor
{
	GENERATED_BODY()
public:
	AInkRunDirector();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	void Swipe(InkRun::Swipe S) { Game.OnSwipe(S); }
	void Confirm() { Pages.Confirm(Game); }
	void Back() { Pages.Back(Game); }
	bool IsRunning() const { return Game.State() == InkRun::GameState::Running; }

	InkRun::Game Game;
	InkRun::Hud Pages;

private:
	UStaticMesh* Mesh(const TCHAR* Name);
	UStaticMeshComponent* NewMesh(const TCHAR* Name);
	UMaterialInstanceDynamic* Material(const TCHAR* Name);
	UInkFigure* NewFigure(const TCHAR* Name);
	UStaticMeshComponent* Take(const TCHAR* Name);
	void GiveBack(FInkVisual& V);
	void ShowAll();
	void ShowView();
	void ShowStreet();
	void ShowItems();
	void ShowEffects();
	void FillSection(int32 Section, const std::vector<InkRun::FxVertex>& From, UMaterialInstanceDynamic* With);
	void HandleEvents(const std::vector<InkRun::Event>& Events);
	void Load();
	void Save();
	void OnActivation(bool bActive);
	void TickTour();
	void TickFilm();

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Haze;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Sky;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> FxMesh;
	UPROPERTY() TObjectPtr<UInkFigure> Hero;
	UPROPERTY() TObjectPtr<UInkFigure> Crew;
	UPROPERTY() TMap<FName, TObjectPtr<UStaticMesh>> Meshes;
	UPROPERTY() TMap<FName, TObjectPtr<UMaterialInstanceDynamic>> Materials;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TMap<FName, FInkMeshPool> Pools;
	UPROPERTY() TMap<uint32, FInkVisual> Items;
	UPROPERTY() TMap<uint32, FInkVisual> Blocks;                             // pieces of street

	InkRun::Street Street;
	InkRun::Effects Fx;
	InkRun::FxLayer Layer;
	TArray<int32> Capacity;
	bool bStreetReady = false;
	float StreetAt = 0.f;

	TSharedPtr<SInkPages> Widget;
	FDelegateHandle ActivationHandle;
	uint32 Frame = 0;
	int32 MissingAssets = 0;

	TUniquePtr<InkRun::Tour> Tour;                                           // -InkTour: play itself, take the pictures, quit
	int32 TourHold = 0;
	FString TourFolder;
	TUniquePtr<InkRun::AutoPilot> Pilot;                                     // -InkFilm=<seconds>: play itself and save every frame at 30 a second
	int32 FilmFrames = 0, FilmFrame = 0;
};
