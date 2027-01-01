#include "Game/LastTorchGameMode.h"
#include "Engine/World.h"
#include "Game/LastTorchDirector.h"
#include "Game/LastTorchPlayerController.h"

ALastTorchGameMode::ALastTorchGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	PlayerControllerClass = ALastTorchPlayerController::StaticClass();
}

void ALastTorchGameMode::StartPlay()
{
	GetWorld()->SpawnActor<ALastTorchDirector>();
	Super::StartPlay();
}
