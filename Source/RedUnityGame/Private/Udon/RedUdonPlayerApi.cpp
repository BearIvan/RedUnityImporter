#include "Udon/RedUdonPlayerApi.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

void URedUdonPlayerApi::Initialize(APlayerController* InPlayerController)
{
	PlayerController = InPlayerController;
}

bool URedUdonPlayerApi::IsValidPlayer() const
{
	return PlayerController.IsValid();
}

bool URedUdonPlayerApi::IsLocal() const
{
	const APlayerController* Controller = PlayerController.Get();
	return Controller && Controller->IsLocalController();
}

FString URedUdonPlayerApi::GetDisplayName() const
{
	const APlayerController* Controller = PlayerController.Get();
	return Controller && Controller->PlayerState ? Controller->PlayerState->GetPlayerName() : FString();
}

FVector URedUdonPlayerApi::GetPosition() const
{
	const APlayerController* Controller = PlayerController.Get();
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	return Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
}

FRotator URedUdonPlayerApi::GetRotation() const
{
	const APlayerController* Controller = PlayerController.Get();
	const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
	return Pawn ? Pawn->GetActorRotation() : FRotator::ZeroRotator;
}
