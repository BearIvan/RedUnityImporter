#pragma once

#include "Core/RedUnityObject.h"
#include "RedUnityImporter.generated.h"

/**
 * 
 */
UCLASS(Abstract)
class REDUNITYIMPORTER_API URedUnityImporter : public URedUnityObject
{
	GENERATED_BODY()
public:
	virtual UObject*			LoadOrImport	() PURE_VIRTUAL(URedUnityImporter::LoadOrImport,return nullptr; );
			FString				GetPackagePath	() const;
			FString				GetObjectName	() const;
			FString				GetObjectPath	() const;
	virtual URedUnityAsset*		GetOrLoadAsset	();
	
	UPROPERTY()
	URedUnityAsset* UnityAsset = nullptr;
	
	UPROPERTY()
	FString FileName;
	
	UPROPERTY()
	FGuid Guid;
};
