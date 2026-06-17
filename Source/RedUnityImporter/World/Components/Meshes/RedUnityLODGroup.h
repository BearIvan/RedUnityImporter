#pragma once

#include "World/Components/RedUnityComponent.h"
#include "RedUnityLODGroup.generated.h"

class URedUnityMeshRenderer;

USTRUCT()
struct FRedUnityLODRenderer
{
	GENERATED_BODY()

	UPROPERTY(Transient, meta=(Unity))
	URedUnityMeshRenderer* renderer = nullptr;
};

USTRUCT()
struct FRedUnityLOD
{
	GENERATED_BODY()

	UPROPERTY(Transient, meta=(Unity))
	float screenRelativeHeight = 0.0f;

	UPROPERTY(Transient, meta=(Unity))
	float fadeTransitionWidth = 0.0f;

	UPROPERTY(Transient, meta=(Unity))
	TArray<FRedUnityLODRenderer> renderers;
};

/**
 * 
 */
UCLASS(meta = (UnityClassId = 205))
class REDUNITYIMPORTER_API URedUnityLODGroup : public URedUnityComponent
{
	GENERATED_BODY()
public:
	virtual void ImportComponent(AActor* Parent) override;
	
	UPROPERTY(Transient, meta=(Unity))
	URedUnityGameObject* m_GameObject = nullptr;

	UPROPERTY(Transient, meta=(Unity))
	int32 serializedVersion = 0;

	UPROPERTY(Transient, meta=(Unity))
	FRedUnityVector m_LocalReferencePoint;

	UPROPERTY(Transient, meta=(Unity))
	float m_Size = 0.0f;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_FadeMode = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_AnimateCrossFading = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_LastLODIsBillboard = 0;

	UPROPERTY(Transient, meta=(Unity))
	TArray<FRedUnityLOD> m_LODs;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_Enabled = 1;
};
