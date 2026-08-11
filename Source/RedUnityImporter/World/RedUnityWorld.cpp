#include "RedUnityWorld.h"

#include "Core/RedUnityAsset.h"
#include "RedUnityGameObject.h"
#include "RedUnityPrefabInstance.h"
#include "Components/RedUnityTransform.h"
#include "Components/RedUnityUdonBehaviour.h"
#include "Udon/RedUdonBehaviourComponent.h"

URedUnityWorld* URedUnityWorld::FindOrCreateForAsset(URedUnityAsset* Asset)
{
	if (!Asset)
		return nullptr;

	if (URedUnityWorld* SceneRoots = Asset->GetObject<URedUnityWorld>(0x7FFFFFFFFFFFFFFF))
		return SceneRoots;

	URedUnityWorld* ReconstructedWorld = NewObject<URedUnityWorld>(Asset);
	for (const TPair<int64, URedUnityObject*>& Pair : Asset->Objects)
	{
		URedUnityTransform* Transform = Cast<URedUnityTransform>(Pair.Value);
		if (Transform && !Transform->m_Father)
			ReconstructedWorld->m_Roots.Add(Transform);
	}

	return ReconstructedWorld->m_Roots.IsEmpty() ? nullptr : ReconstructedWorld;
}

void URedUnityWorld::ImportWorld(UWorld* To, bool bImportVisuals)
{

		URedUnityPrefabInstance::UnPrefab(this);
	


	for (URedUnityObject* Child : m_Roots)
	{
		if (URedUnityTransform* Transform = Cast<URedUnityTransform>(Child))
		{
			ImportToWorld(Transform, To, bImportVisuals);
		}
		
	}

	if (URedUnityAsset* WorldAsset = GetTypedOuter<URedUnityAsset>())
	{
		for (const TPair<int64, URedUnityObject*>& Pair : WorldAsset->Objects)
		{
			if (URedUnityUdonBehaviour* UdonBehaviour = Cast<URedUnityUdonBehaviour>(Pair.Value))
			{
				if (UdonBehaviour->ImportedComponent)
				{
					UdonBehaviour->ResolveImportedReferences(true);
				}
			}
		}
	}
}

void URedUnityWorld::ImportToWorld(URedUnityTransform* Transform, UWorld* To, bool bImportVisuals)
{
 	if (ensure(Transform->m_GameObject))
	{
		Transform->m_GameObject->ImportToWorld(To, bImportVisuals);
	}
	
	for (URedUnityTransform* Child : Transform->m_Children)
	{
		ImportToWorld(Child, To, bImportVisuals);
	}
	
}
