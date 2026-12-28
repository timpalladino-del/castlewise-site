#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/InkTour.h"
#include "InkRunDirector.generated.h"

class SInkPages;
class UCameraComponent;
class UMaterialInstanceDynamic;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/// One jointed figure: a root with a mesh per body part, each with its origin on the joint.
USTRUCT()
struct FInkFigure
{
	GENERATED_BODY()
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;              // Body, Head, ArmL, ArmR, LegL, LegR
	FVector Joints[6];
};

/// The meshes standing in for one track item.
USTRUCT()
struct FInkItemVisual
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

/// Owns the game core and shows it: moves meshes, tints the chapter colour, plays sounds, saves, and hosts the pages.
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
	UStaticMeshComponent* NewMesh(const TCHAR* Name, USceneComponent* Parent);
	void Paint(UStaticMeshComponent* C, UMaterialInstanceDynamic* Everything = nullptr);
	void BuildFigure(FInkFigure& F, const TCHAR* Name, const struct FInkFigureJoints& J);
	void ShowFigure(FInkFigure& F, const InkRun::Pose& P);
	UStaticMeshComponent* Take(const TCHAR* Name);
	void GiveBack(FInkItemVisual& V);
	void ShowItems();
	void ShowWorld();
	void HandleEvents(const std::vector<InkRun::Event>& Events);
	void Load();
	void Save();
	void OnActivation(bool bActive);
	void TickTour();

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TMap<FName, TObjectPtr<UStaticMesh>> Meshes;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TMap<FName, FInkMeshPool> Pools;
	UPROPERTY() TMap<uint32, FInkItemVisual> Items;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AccentInk;              // every chapter-coloured surface
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AccentFlat;             // the sun and moon, without screentone
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SkyFlat;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Backdrop;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Sun;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> MoonBite;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HeroShadow;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> CrewShadow;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Kaiju;
	UPROPERTY() FInkFigure Hero;
	UPROPERTY() FInkFigure Crew;
	UPROPERTY() TArray<FInkFigure> Gang;
	UPROPERTY() TMap<FString, FInkMeshPool> OutfitParts;                     // the worn extras, by outfit id

	TSharedPtr<SInkPages> Widget;
	FDelegateHandle ActivationHandle;
	uint32 Frame = 0;
	int32 MissingAssets = 0;

	TUniquePtr<InkRun::Tour> Tour;                                           // -InkTour: play itself, take the pictures, quit
	int32 TourHold = 0;
	FString TourFolder;
};
