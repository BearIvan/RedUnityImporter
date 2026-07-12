#include "RedUnityWorld.h"

#include "Core/RedUnityAsset.h"
#include "RedUnityGameObject.h"
#include "RedUnityPrefabInstance.h"
#include "Components/RedUnityTransform.h"

void URedUnityWorld::ImportWorld(UWorld* To)
{

		URedUnityPrefabInstance::UnPrefab(this);
	


	for (URedUnityObject* Child : m_Roots)
	{
		if (URedUnityTransform* Transform = Cast<URedUnityTransform>(Child))
		{
			ImportToWorld(Transform, To);
		}
		
	}
}

void URedUnityWorld::ImportToWorld(URedUnityTransform* Transform, UWorld* To)
{
 	if (ensure(Transform->m_GameObject))
	{
		Transform->m_GameObject->ImportToWorld(To);
	}
	
	for (URedUnityTransform* Child : Transform->m_Children)
	{
		ImportToWorld(Child, To);
	}
	
}
