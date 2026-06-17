// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Core/RedUnityObject.h"
#include "RedUnityComponent.generated.h"

/**
 * 
 */
UCLASS()
class REDUNITYIMPORTER_API URedUnityComponent : public URedUnityObject
{
	GENERATED_BODY()
public:
	virtual void ImportComponent(AActor* Parent);
	
	
};
