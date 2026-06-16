#pragma once

#include "RedUnityComponent.h"
#include "RedUnityTransform.generated.h"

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

/**
 * 
 */
UCLASS(meta = (UnityClassId = 4))
class REDUNITYIMPORTER_API URedUnityTransform : public URedUnityComponent
{
		GENERATED_BODY()
public:
	FTransform GetTransform() const;
	
	UPROPERTY(Transient, meta = (Unity))
	TArray<URedUnityTransform*> m_Children;
	
	UPROPERTY(Transient, meta = (Unity))
	URedUnityTransform* m_Father;
	
	UPROPERTY(Transient, meta = (Unity))
	URedUnityGameObject* m_GameObject;
	
	UPROPERTY(Transient, meta = (Unity))
	FRedUnityVector m_LocalPosition;
	
	UPROPERTY(Transient, meta = (Unity))
	FRedUnityQuat m_LocalRotation;
	
	UPROPERTY(Transient, meta = (Unity))
	FRedUnityVector m_LocalScale;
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