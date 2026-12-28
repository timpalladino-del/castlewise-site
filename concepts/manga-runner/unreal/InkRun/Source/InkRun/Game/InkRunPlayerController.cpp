#include "Game/InkRunPlayerController.h"
#include "Components/InputComponent.h"
#include "EngineUtils.h"
#include "Game/InkRunDirector.h"
#include "InputCoreTypes.h"

AInkRunPlayerController::AInkRunPlayerController()
{
	bShowMouseCursor = true;
	bAutoManageActiveCameraTarget = false;
}

void AInkRunPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	check(InputComponent);
	const auto Bind = [this](std::initializer_list<FKey> Keys, void (AInkRunPlayerController::*Handler)()) { for (const FKey& K : Keys) InputComponent->BindKey(K, IE_Pressed, this, Handler); };
	Bind({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left }, &AInkRunPlayerController::OnLeft);
	Bind({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right }, &AInkRunPlayerController::OnRight);
	Bind({ EKeys::Up, EKeys::W, EKeys::SpaceBar, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_FaceButton_Bottom }, &AInkRunPlayerController::OnUp);
	Bind({ EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_FaceButton_Right }, &AInkRunPlayerController::OnDown);
	Bind({ EKeys::Enter, EKeys::Gamepad_Special_Right }, &AInkRunPlayerController::OnConfirm);
	Bind({ EKeys::Escape, EKeys::P, EKeys::Android_Back }, &AInkRunPlayerController::OnBack);
}

AInkRunDirector* AInkRunPlayerController::Director() const
{
	for (TActorIterator<AInkRunDirector> It(GetWorld()); It; ++It) return *It;
	return nullptr;
}

void AInkRunPlayerController::OnLeft() { if (AInkRunDirector* D = Director()) D->Swipe(InkRun::Swipe::Left); }
void AInkRunPlayerController::OnRight() { if (AInkRunDirector* D = Director()) D->Swipe(InkRun::Swipe::Right); }
void AInkRunPlayerController::OnDown() { if (AInkRunDirector* D = Director()) D->Swipe(InkRun::Swipe::Down); }
void AInkRunPlayerController::OnUp() { if (AInkRunDirector* D = Director()) { if (D->IsRunning()) D->Swipe(InkRun::Swipe::Up); else D->Confirm(); } }
void AInkRunPlayerController::OnConfirm() { if (AInkRunDirector* D = Director()) D->Confirm(); }
void AInkRunPlayerController::OnBack() { if (AInkRunDirector* D = Director()) D->Back(); }
