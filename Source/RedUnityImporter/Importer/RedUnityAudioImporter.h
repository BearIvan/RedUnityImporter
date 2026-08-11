#pragma once

#include "RedUnityImporter.h"
#include "RedUnityAudioImporter.generated.h"

UCLASS()
class REDUNITYIMPORTER_API URedUnityAudioClip : public URedUnityObject
{
	GENERATED_BODY()

public:
	virtual UObject* ResolveImportedObject() override;
};

UCLASS(meta = (UnityImporter = AudioImporter))
class REDUNITYIMPORTER_API URedUnityAudioImporter : public URedUnityImporter
{
	GENERATED_BODY()

public:
	virtual UObject*		LoadOrImport	() override;
	virtual URedUnityAsset* GetOrLoadAsset	() override;

	UPROPERTY(Transient)
	TObjectPtr<UObject> ImportedObject;
};
