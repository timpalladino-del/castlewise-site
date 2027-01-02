#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "LastTorchPlayerController.generated.h"

class ALastTorchDirector;

/// Keyboard for the desktop. Touch and mouse go to the page widget.
UCLASS()
class ALastTorchPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	ALastTorchPlayerController();
	virtual void SetupInputComponent() override;

private:
	ALastTorchDirector* Director() const;
	void OnLeft(); void OnRight(); void OnUp(); void OnSpace(); void OnDown(); void OnConfirm(); void OnBack();
};
