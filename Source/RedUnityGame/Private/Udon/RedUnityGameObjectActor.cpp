#include "Udon/RedUnityGameObjectActor.h"

#include "Components/ActorComponent.h"
#include "Udon/RedUdonAudioComponent.h"

void ARedUnityGameObjectActor::InitializeUnityActive(bool bInActiveSelf)
{
	bUnityActiveSelf = bInActiveSelf;
	const ARedUnityGameObjectActor* Parent = Cast<ARedUnityGameObjectActor>(GetAttachParentActor());
	const bool bParentActive = !Parent || Parent->IsUnityActiveInHierarchy();
	const bool bDesiredActive = bUnityActiveSelf && bParentActive;
	bUnityActiveInHierarchy = !bDesiredActive;
	RefreshUnityActiveInHierarchy();
}

void ARedUnityGameObjectActor::SetUnityActive(bool bInActiveSelf)
{
	if (bUnityActiveSelf == bInActiveSelf)
	{
		return;
	}
	bUnityActiveSelf = bInActiveSelf;
	RefreshUnityActiveInHierarchy();
}

void ARedUnityGameObjectActor::RefreshUnityActiveInHierarchy()
{
	const ARedUnityGameObjectActor* Parent = Cast<ARedUnityGameObjectActor>(GetAttachParentActor());
	const bool bDesiredActive = bUnityActiveSelf && (!Parent || Parent->IsUnityActiveInHierarchy());
	if (bUnityActiveInHierarchy != bDesiredActive)
	{
		bUnityActiveInHierarchy = bDesiredActive;
		ApplyUnityActiveInHierarchy(bUnityActiveInHierarchy);
	}

	TArray<AActor*> AttachedChildren;
	GetAttachedActors(AttachedChildren, true, false);
	for (AActor* Child : AttachedChildren)
	{
		if (ARedUnityGameObjectActor* UnityChild = Cast<ARedUnityGameObjectActor>(Child))
		{
			UnityChild->RefreshUnityActiveInHierarchy();
		}
	}
}

void ARedUnityGameObjectActor::ApplyUnityActiveInHierarchy(bool bActive)
{
	SetActorHiddenInGame(!bActive);
	SetActorEnableCollision(bActive);
	SetActorTickEnabled(bActive);

	TInlineComponentArray<UActorComponent*> Components(this);
	if (!bActive)
	{
		ComponentsDeactivatedByGameObject.Reset();
		for (UActorComponent* Component : Components)
		{
			if (URedUdonAudioComponent* AudioComponent = Cast<URedUdonAudioComponent>(Component))
			{
				AudioComponent->SetUnityGameObjectActive(false);
			}
			else if (Component && Component->IsActive())
			{
				ComponentsDeactivatedByGameObject.Add(Component);
				Component->Deactivate();
			}
		}
		return;
	}

	for (UActorComponent* Component : Components)
	{
		if (URedUdonAudioComponent* AudioComponent = Cast<URedUdonAudioComponent>(Component))
		{
			AudioComponent->SetUnityGameObjectActive(true);
		}
	}
	for (UActorComponent* Component : ComponentsDeactivatedByGameObject)
	{
		if (Component)
		{
			Component->Activate(true);
		}
	}
	ComponentsDeactivatedByGameObject.Reset();
}
