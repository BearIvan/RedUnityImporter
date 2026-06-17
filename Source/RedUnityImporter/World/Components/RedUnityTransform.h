#pragma once

#include "RedUnityComponent.h"
#include "RedUnityTransform.generated.h"


/**
 * 
 */
UCLASS(meta = (UnityClassId = 4))
class REDUNITYIMPORTER_API URedUnityTransform : public URedUnityComponent
{
		GENERATED_BODY()
public:
	virtual void ImportComponent(AActor* Parent) override;
	
	FTransform GetTransform() const;
	
	USceneComponent* GetParentComponent();
	
	UPROPERTY(Transient, meta = (Unity))
	TArray<URedUnityTransform*> m_Children;
	
	UPROPERTY(Transient, meta = (Unity))
	URedUnityTransform* m_Father = nullptr;
	
	UPROPERTY(Transient, meta = (Unity))
	URedUnityGameObject* m_GameObject = nullptr;
	
	UPROPERTY(Transient, meta = (Unity))
	FRedUnityVector m_LocalPosition;
	
	UPROPERTY(Transient, meta = (Unity))
	FRedUnityQuat m_LocalRotation;
	
	UPROPERTY(Transient, meta = (Unity))
	FRedUnityVector m_LocalScale;
	
	UPROPERTY(Transient)
	USceneComponent* ImportedComponent = nullptr;
};

UCLASS(meta = (UnityClassId = 224))
class REDUNITYIMPORTER_API URedUnityRectTransform : public URedUnityTransform
{
	GENERATED_BODY()

public:
	UPROPERTY(Transient, meta = (Unity))
	FRedUnityVector2 m_AnchorMin;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityVector2 m_AnchorMax;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityVector2 m_AnchoredPosition;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityVector2 m_SizeDelta;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityVector2 m_Pivot;
};