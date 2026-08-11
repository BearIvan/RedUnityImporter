#pragma once

#include "Core/RedUnityObject.h"
#include "RedUnityComponent.h"
#include "Udon/RedUdonProgram.h"
#include "RedUnityUdonBehaviour.generated.h"

class URedUnityGameObject;
class URedUdonBehaviourComponent;

UCLASS(meta = (UnityScriptGuid = "45115577ef41a5b4ca741ed302693907"))
class REDUNITYIMPORTER_API URedUnityUdonBehaviour : public URedUnityComponent
{
	GENERATED_BODY()

public:
	virtual void	ImportComponent(AActor* Parent) override;
			int32	ResolveImportedReferences(bool bClearUnresolved);

#if WITH_DEV_AUTOMATION_TESTS
	static	int32	DecodePublicVariablesForAutomation(const FString& EncodedVariables,  const TArray<TObjectPtr<UObject>>& ObjectReferences, UObject* ValueOuter, TMap<FName, FRedUdonValue>& OutVariables);
#endif

	UPROPERTY(Transient, meta = (Unity))
	URedUnityGameObject* m_GameObject = nullptr;

	UPROPERTY(Transient, meta = (Unity))
	bool m_Enabled = true;

	UPROPERTY(Transient, meta = (Unity))
	FString interactText;

	UPROPERTY(Transient, meta = (Unity))
	float proximity = 2.0f;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityAssetReference serializedProgramAsset;

	UPROPERTY(Transient, meta = (Unity))
	FString serializedPublicVariablesBytesString;

	UPROPERTY(Transient, meta = (Unity))
	TArray<URedUnityObject*> publicVariablesUnityEngineObjects;

	UPROPERTY(Transient)
	TObjectPtr<URedUdonBehaviourComponent> ImportedComponent;
};
