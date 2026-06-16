#include "RedUnityWorld.h"

#include "RedUnityGameObject.h"
#include "Components/RedUnityTransform.h"

void URedUnityWorld::ImportWorld(UWorld* To)
{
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
	AActor* Parent = nullptr;
	if (Transform->m_Father)
	{
		if (ensure(Transform->m_Father->m_GameObject))
		{
			Parent = Transform->m_Father->m_GameObject->ImportedActor;
		}
	}
	if (ensure(Transform->m_GameObject))
	{
		Transform->m_GameObject->ImportToWorld(To,Parent);
	}
	
	for (URedUnityTransform* Child : Transform->m_Children)
	{
		ImportToWorld(Child, To);
	}
}
