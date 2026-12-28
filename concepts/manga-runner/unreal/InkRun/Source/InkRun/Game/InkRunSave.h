#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "InkRunSave.generated.h"

/// Holds the core's own save text, so the save format lives in one tested place.
UCLASS()
class UInkRunSave : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() FString Data;
};
