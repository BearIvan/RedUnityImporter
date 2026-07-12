#include "RedUnityGameObject.h"
#include "Components/RedUnityTransform.h"
#include "Components/Meshes/RedUnityLODGroup.h"
#include "Components/Meshes/RedUnityMeshFilter.h"
#include "Components/Meshes/RedUnityMeshRenderer.h"


AActor* URedUnityGameObject::ImportToWorld(UWorld* WorkingWorld)
{
	if (ImportedActor)
	{
		return ImportedActor;
	}
	
	if (!ensure(!m_CorrespondingSourceObject))
	{
		return nullptr;
	}
	
	if (!ensure(!m_PrefabInstance))
	{
		return nullptr;
	}
	
	if (!ensure(!m_PrefabAsset))
	{
		return nullptr;
	}
	
	FActorSpawnParameters SpawnParameters = {};
	SpawnParameters.InitialActorLabel = m_Name;
	FTransform Transform;
	
	ImportedActor = WorkingWorld->SpawnActor<AActor>(AActor::StaticClass(),Transform, SpawnParameters);
	
	if (!bSkip)
	{
		if (URedUnityLODGroup* LODGroup = FindComponentByClass<URedUnityLODGroup>())
		{
			LODGroup->ImportComponent(ImportedActor);
		}
	
		else if (URedUnityMeshRenderer* MeshRenderer = FindComponentByClass<URedUnityMeshRenderer>())
		{
			MeshRenderer->ImportComponent(ImportedActor);
		}
	}
	if (URedUnityTransform* TransformComponent = FindComponentByClass<URedUnityTransform>())
	{
		TransformComponent->ImportComponent(ImportedActor);
	}
	
	if (!ImportedActor->GetAttachParentActor())
	{
		static FName NAME_UnityObjects = TEXT("UnityObjects");
		ImportedActor->SetFolderPath(NAME_UnityObjects);
	}
		
	return ImportedActor;
}
