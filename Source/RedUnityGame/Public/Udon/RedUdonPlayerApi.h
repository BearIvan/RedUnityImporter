#pragma once

#include "CoreMinimal.h"
#include "Udon/RedUdonObject.h"
#include "RedUdonPlayerApi.generated.h"

class APlayerController;

UCLASS(BlueprintType)
class REDUNITYGAME_API URedUdonPlayerApi : public URedUdonObject
{
	GENERATED_BODY()

public:
	void Initialize(APlayerController* InPlayerController);

	UFUNCTION(BlueprintPure, Category = "Udon|Player")
	bool IsValidPlayer() const;

	UFUNCTION(BlueprintPure, Category = "Udon|Player")
	bool IsLocal() const;

	UFUNCTION(BlueprintPure, Category = "Udon|Player")
	FString GetDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "Udon|Player")
	FVector GetPosition() const;

	UFUNCTION(BlueprintPure, Category = "Udon|Player")
	FRotator GetRotation() const;

	APlayerController* GetPlayerController() const { return PlayerController.Get(); }

private:
	UPROPERTY(Transient)
	TWeakObjectPtr<APlayerController> PlayerController;
};
