#pragma once

#include "Core/RedUnityObject.h"
#include "RedUnityWorld.generated.h"

/**
 * 
 */
UCLASS(meta=(UnityClassId = 1660057539))
class REDUNITYIMPORTER_API URedUnityWorld : public URedUnityObject
{
	GENERATED_BODY()
public:
	static URedUnityWorld* FindOrCreateForAsset(URedUnityAsset* Asset);

	void ImportWorld(UWorld* To, bool bImportVisuals = true);
private:
	void ImportToWorld(URedUnityTransform* Transform, UWorld* To, bool bImportVisuals);
public:
	UPROPERTY(Transient, meta=(Unity))
	int64 m_ObjectHideFlags = 0;
	
	UPROPERTY(Transient, meta=(Unity))
	TArray<URedUnityObject*> m_Roots;
};
