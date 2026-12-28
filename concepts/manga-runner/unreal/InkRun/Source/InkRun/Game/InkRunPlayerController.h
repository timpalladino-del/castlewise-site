#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InkRunPlayerController.generated.h"

class AInkRunDirector;

/// Keyboard for the desktop. Touch and mouse go to the page widget.
UCLASS()
class AInkRunPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	AInkRunPlayerController();
	virtual void SetupInputComponent() override;

private:
	AInkRunDirector* Director() const;
	void OnLeft(); void OnRight(); void OnUp(); void OnDown(); void OnConfirm(); void OnBack();
};
