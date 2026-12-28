#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "InkRunGameMode.generated.h"

/// Runs on any map: everything the game shows is created by the director, so the empty engine map is enough.
UCLASS()
class AInkRunGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AInkRunGameMode();
	virtual void StartPlay() override;
};
