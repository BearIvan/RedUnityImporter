#pragma once
#include "RedUnityObject.generated.h"

class URedUnityAsset;

USTRUCT()
struct FRedUnityAssetReference
{
	GENERATED_BODY()
	
	UPROPERTY(meta=(Unity))
	FGuid guid;
	
	UPROPERTY(meta=(Unity))
	int64 fileID;
	
	UPROPERTY(meta=(Unity))
	int32 type;
};

/**
 *
 */
UCLASS()
class REDUNITYIMPORTER_API URedUnityObject : public UObject
{
	GENERATED_BODY()
public:
	virtual void		YamlSerialize	(const FRedUnityYamlValue& From);
	virtual void		YamlSerialize	(UStruct* ThisType, void* InContainer, const FRedUnityYamlValue& From);
	virtual UObject*	Import			(class URedUnityImporter* InImporter);

public:
	
	UPROPERTY(Transient)
	int64 FiledId = INDEX_NONE;
};
