#pragma once

#include "RedUnityImporter.h"
#include "RedUnityNativeImporter.generated.h"

/**
 * 
 */
UCLASS(meta=(UnityImporter=NativeFormatImporter))
class REDUNITYIMPORTER_API URedUnityNativeImporter : public URedUnityImporter
{
	GENERATED_BODY()
public:
	virtual UObject*	LoadOrImport	() override;
	
	UPROPERTY(meta=(Unity))
	int64 mainObjectFileID = INDEX_NONE;
	
	UPROPERTY()
	UObject* ImportedObject = nullptr;
};
