#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RedUdonObject.generated.h"

/** Base for UObject-backed values created and owned by the Udon runtime. */
UCLASS(Abstract, BlueprintType)
class REDUNITYGAME_API URedUdonObject : public UObject
{
	GENERATED_BODY()
};
