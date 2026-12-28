#include "Game/InkRunGameMode.h"
#include "Engine/World.h"
#include "Game/InkRunDirector.h"
#include "Game/InkRunPlayerController.h"

AInkRunGameMode::AInkRunGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	PlayerControllerClass = AInkRunPlayerController::StaticClass();
}

void AInkRunGameMode::StartPlay()
{
	GetWorld()->SpawnActor<AInkRunDirector>();
	Super::StartPlay();
}
