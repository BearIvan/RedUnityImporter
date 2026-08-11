#pragma once

#include "World/Components/RedUnityComponent.h"
#include "RedUnityMeshRenderer.generated.h"

class URedUnityGameObject;

/**
 * 
 */
UCLASS(meta = (UnityClassId = 23))
class REDUNITYIMPORTER_API URedUnityMeshRenderer : public URedUnityComponent
{
	GENERATED_BODY()
public:
	virtual void ImportComponent(AActor* Parent) override;
	
	UPROPERTY(Transient, meta=(Unity))
	URedUnityGameObject* m_GameObject = nullptr;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_Enabled = 1;
	
	UPROPERTY(Transient)
	UStaticMeshComponent* ImportedComponent = nullptr;
	
	UPROPERTY(Transient)
	bool bSkip = false;
};
