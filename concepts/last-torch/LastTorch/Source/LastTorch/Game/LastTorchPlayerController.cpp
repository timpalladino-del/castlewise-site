#include "Game/LastTorchPlayerController.h"
#include "Components/InputComponent.h"
#include "EngineUtils.h"
#include "Game/LastTorchDirector.h"
#include "InputCoreTypes.h"

ALastTorchPlayerController::ALastTorchPlayerController()
{
	bShowMouseCursor = true;
	bAutoManageActiveCameraTarget = false;
}

void ALastTorchPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	check(InputComponent);
	const auto Bind = [this](std::initializer_list<FKey> Keys, void (ALastTorchPlayerController::*Handler)()) { for (const FKey& K : Keys) InputComponent->BindKey(K, IE_Pressed, this, Handler); };
	Bind({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left }, &ALastTorchPlayerController::OnLeft);
	Bind({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right }, &ALastTorchPlayerController::OnRight);
	Bind({ EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up }, &ALastTorchPlayerController::OnUp);
	Bind({ EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom }, &ALastTorchPlayerController::OnSpace);
	Bind({ EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_FaceButton_Right }, &ALastTorchPlayerController::OnDown);
	Bind({ EKeys::Enter, EKeys::Gamepad_Special_Right }, &ALastTorchPlayerController::OnConfirm);
	Bind({ EKeys::Escape, EKeys::P, EKeys::Android_Back }, &ALastTorchPlayerController::OnBack);
}

ALastTorchDirector* ALastTorchPlayerController::Director() const
{
	TActorIterator<ALastTorchDirector> It(GetWorld());
	return It ? *It : nullptr;
}

void ALastTorchPlayerController::OnLeft() { if (ALastTorchDirector* D = Director()) D->Move(Torch::Swipe::Left); }
void ALastTorchPlayerController::OnRight() { if (ALastTorchDirector* D = Director()) D->Move(Torch::Swipe::Right); }
void ALastTorchPlayerController::OnDown() { if (ALastTorchDirector* D = Director()) D->Move(Torch::Swipe::Down); }
void ALastTorchPlayerController::OnUp() { if (ALastTorchDirector* D = Director()) D->Move(Torch::Swipe::Up); }
void ALastTorchPlayerController::OnSpace() { if (ALastTorchDirector* D = Director()) { if (D->IsRunning()) D->Move(Torch::Swipe::Up); else D->Confirm(); } }
void ALastTorchPlayerController::OnConfirm() { if (ALastTorchDirector* D = Director()) D->Confirm(); }
void ALastTorchPlayerController::OnBack() { if (ALastTorchDirector* D = Director()) D->Back(); }
