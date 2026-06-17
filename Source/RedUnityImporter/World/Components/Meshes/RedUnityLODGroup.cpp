#include "RedUnityLODGroup.h"

#include "RedUnityMeshRenderer.h"
#include "World/RedUnityGameObject.h"

void URedUnityLODGroup::ImportComponent(AActor* Parent)
{
	if (m_LODs.Num() == 0)
	{
		return;
	}
	for (int32 i = 1; i < m_LODs.Num(); i++)
	{
		for (const FRedUnityLODRenderer& Renderer: m_LODs[i].renderers)
		{
			if (Renderer.renderer)
			{
				Renderer.renderer->bSkip = true;
			}
		}
	}
	
}
