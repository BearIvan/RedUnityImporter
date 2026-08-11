#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RedUnityGameObjectActor.generated.h"

UCLASS()
class REDUNITYGAME_API ARedUnityGameObjectActor : public AActor
{
	GENERATED_BODY()

public:
	void 	InitializeUnityActive			(bool bInActiveSelf);
	void 	SetUnityActive					(bool bInActiveSelf);
	bool 	IsUnityActiveSelf				() const { return bUnityActiveSelf; }
	bool 	IsUnityActiveInHierarchy		() const { return bUnityActiveInHierarchy; }

private:
	void 	RefreshUnityActiveInHierarchy	();
	void 	ApplyUnityActiveInHierarchy		(bool bActive);

	UPROPERTY(VisibleAnywhere, Category = "Unity|GameObject")
	bool bUnityActiveSelf = true;

	UPROPERTY(VisibleAnywhere, Category = "Unity|GameObject")
	bool bUnityActiveInHierarchy = true;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UActorComponent>> ComponentsDeactivatedByGameObject;
};
