#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LastTorchGameMode.generated.h"

/// Runs on any map: everything the game shows is created by the director, so the empty engine map is enough.
UCLASS()
class ALastTorchGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ALastTorchGameMode();
	virtual void StartPlay() override;
};
