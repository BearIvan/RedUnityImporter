#pragma once

#include "Core/RedUnityObject.h"
#include "Resources/RedUnityPrefab.h"
#include "RedUnityPrefabInstance.generated.h"

class URedUnityWorld;

USTRUCT()
struct FRedUnityPrefabPropertyModification
{
	GENERATED_BODY()

	UPROPERTY(meta = (Unity))
	URedUnityObject* target;

	UPROPERTY(meta = (Unity))
	FString propertyPath;

	UPROPERTY(meta = (Unity))
	FString value;

	UPROPERTY( meta = (Unity))
	FRedUnityAssetReference objectReference;
};

USTRUCT()
struct FRedUnityPrefabModification
{
	GENERATED_BODY()

	UPROPERTY(meta = (Unity))
	TArray<FRedUnityPrefabPropertyModification> m_Modifications;
};

/**
 * 
 */
UCLASS(meta = (UnityClassId = 1001))
class REDUNITYIMPORTER_API URedUnityPrefabInstance : public URedUnityObject
{
	GENERATED_BODY()
public:
	static void UnPrefab(URedUnityObject* WorldOrPrefab);
	void UnPrefab(URedUnityObject* WorldOrPrefab,TMap<UObject*, UObject*>& OwnerObjectRemap);
	static void PostUnPrefab(URedUnityObject* WorldOrPrefab,const TMap<UObject*, UObject*>& OwnerObjectRemap);

	UPROPERTY(Transient)
	bool bUnPrefabed = false;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityPrefabModification m_Modification;
	
	UPROPERTY(Transient,meta=(Unity))
	URedUnityPrefab* m_SourcePrefab;
	
	UPROPERTY(Transient)
	TArray<URedUnityObject*> ObjectsToReplace; 

};
