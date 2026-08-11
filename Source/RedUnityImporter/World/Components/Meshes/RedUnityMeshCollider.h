#pragma once

#include "World/Components/RedUnityComponent.h"
#include "RedUnityMeshCollider.generated.h"

class URedUnityGameObject;

UCLASS(meta = (UnityClassId = 64))
class REDUNITYIMPORTER_API URedUnityMeshCollider : public URedUnityComponent
{
	GENERATED_BODY()

public:
	virtual void ImportComponent(AActor* Parent) override;

	UPROPERTY(Transient, meta=(Unity))
	URedUnityGameObject* m_GameObject = nullptr;

	UPROPERTY(Transient, meta=(Unity))
	FRedUnityAssetReference m_Material;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_IsTrigger = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_ProvidesContacts = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_Enabled = 1;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_Convex = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_CookingOptions = 0;

	UPROPERTY(Transient, meta=(Unity))
	FRedUnityAssetReference m_Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ImportedComponent;

private:
	bool ConfigureConvexCollision(UStaticMesh* StaticMesh) const;
	bool ConfigureTriangleCollision(UStaticMesh* StaticMesh) const;
	UStaticMesh* GetCollisionMesh(UStaticMesh* SourceMesh) const;
	UStaticMesh* GetMesh() const;
};
