#pragma once
#include "RedUnityObject.generated.h"
struct FRedUnityYamlValue;

class URedUnityAsset;

USTRUCT()
struct FRedUnityVector
{
	GENERATED_BODY()

	UPROPERTY(meta=(Unity))
	float x;
	
	UPROPERTY(meta=(Unity))
	float y;
	
	UPROPERTY(meta=(Unity))
	float z;
	
	operator FVector() const
	{
		return FVector(z, x, y);
	}
};


USTRUCT()
struct FRedUnityQuat
{
	GENERATED_BODY()

	UPROPERTY(meta=(Unity))
	float x;
	
	UPROPERTY(meta=(Unity))
	float y;
	
	UPROPERTY(meta=(Unity))
	float z;
	
	UPROPERTY(meta=(Unity))
	float w;
	
	operator FQuat() const;
	
};

USTRUCT()
struct FRedUnityVector2
{
	GENERATED_BODY();

	UPROPERTY(meta=(Unity))
	float x = 0.0f;

	UPROPERTY(meta=(Unity))
	float y = 0.0f;
};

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
	
	operator bool() const { return fileID != 0; }
	
	URedUnityObject* GetObject(URedUnityObject*From) const;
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
	virtual UObject*	ResolveImportedObject();

	void SetImportedObject(UObject* InObject)
	{
		ImportedUEObject = InObject;
	}

public:
	UPROPERTY(Transient,meta=(Unity))
	URedUnityObject* m_CorrespondingSourceObject = nullptr;
	
	UPROPERTY(Transient,meta=(Unity))
	class URedUnityPrefabInstance* m_PrefabInstance = nullptr;
	
	UPROPERTY(Transient,meta=(Unity))
	FRedUnityAssetReference m_PrefabAsset;
	
	UPROPERTY(Transient)
	int64 FiledId = INDEX_NONE;

	UPROPERTY(Transient)
	TObjectPtr<UObject> ImportedUEObject;
};
