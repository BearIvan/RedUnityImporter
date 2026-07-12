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
	virtual void ImportComponent(AActor* Parent) override;
	
	UStaticMesh* GetMesh() const;
	void SetOverrideMesh(UStaticMesh* InOverrideMesh);
	
	UPROPERTY(meta=(Unity))
	FRedUnityAssetReference m_Mesh;

	UPROPERTY(Transient)
	UStaticMesh* OverrideMesh = nullptr;
	
	
};
