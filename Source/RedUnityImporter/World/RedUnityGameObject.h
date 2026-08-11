#pragma once

#include "Core/RedUnityObject.h"
#include "RedUnityGameObject.generated.h"

class URedUnityComponent;
/**
 * 
 */


USTRUCT()
struct FRedUnityComponentRef
{
	GENERATED_BODY()
	
	UPROPERTY(Transient,meta=(Unity))
	URedUnityComponent* component;
};


UCLASS(meta = (UnityClassId = 1))
class REDUNITYIMPORTER_API URedUnityGameObject : public URedUnityObject
{
	GENERATED_BODY()
public:
	AActor* ImportToWorld(UWorld* To, bool bImportVisuals = true);
	bool IsActiveInHierarchy() const;
	bool IsNavigationStatic() const;
	bool IsStatic() const;
	
	template<typename T> 
	T* FindComponentByClass() const
	{
		for (const FRedUnityComponentRef& Component : m_Component)
		{
			if (T* Result = Cast<T>(Component.component))
			{
				return Result;
			}
		}

		return nullptr;
	}
	
	UPROPERTY(Transient,meta=(Unity))
	TArray<FRedUnityComponentRef> m_Component;
	
	UPROPERTY(Transient,meta=(Unity))
	FString m_Name;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_Layer = 0;

	UPROPERTY(Transient, meta=(Unity))
	FString m_TagString = TEXT("Untagged");

	UPROPERTY(Transient, meta=(Unity))
	int32 m_StaticEditorFlags = 0;

	UPROPERTY(Transient, meta=(Unity))
	int32 m_IsActive = 1;
	
	UPROPERTY(Transient);
	AActor* ImportedActor = nullptr;
	
	UPROPERTY(Transient);
	bool bSkip = false;
};
