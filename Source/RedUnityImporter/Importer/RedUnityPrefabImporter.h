#pragma once

#include "RedUnityImporter.h"
#include "RedUnityPrefabImporter.generated.h"

/**
 * 
 */
UCLASS(meta=(UnityImporter=PrefabImporter))
class REDUNITYIMPORTER_API URedUnityPrefabImporter : public URedUnityImporter
{
	GENERATED_BODY()
public:
	virtual UObject*			LoadOrImport	() override;
	virtual URedUnityAsset*		GetOrLoadAsset	() override;
};
