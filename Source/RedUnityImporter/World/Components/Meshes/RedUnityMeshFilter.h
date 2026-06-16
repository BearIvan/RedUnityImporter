#pragma once

#include "World/Components/RedUnityComponent.h"
#include "RedUnityMeshFilter.generated.h"

/**
 * 
 */
UCLASS(meta = (UnityClassId = 33))
class REDUNITYIMPORTER_API URedUnityMeshFilter : public URedUnityComponent
{
	GENERATED_BODY()
public:
	UStaticMesh* GetMesh() const;
	
	UPROPERTY(meta=(Unity))
	FRedUnityAssetReference m_Mesh;
	
	
};
