#pragma once

#include "CoreMinimal.h"
#include "Udon/RedUdonObject.h"
#include "RedUdonRuntimeTypes.generated.h"

UCLASS(BlueprintType)
class REDUNITYGAME_API URedUdonTrackingData : public URedUdonObject
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Udon|Tracking")
	FVector Position = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Udon|Tracking")
	FQuat Rotation = FQuat::Identity;
};

UCLASS(BlueprintType)
class REDUNITYGAME_API URedUdonAsyncGPUReadbackRequest : public URedUdonObject
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Udon|Rendering")
	bool bHasError = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Udon|Rendering")
	TArray<FLinearColor> Colors;
};
