#include "RedUnityGameObject.h"
#include "Components/RedUnityTransform.h"
#include "Components/Meshes/RedUnityMeshFilter.h"


AActor* URedUnityGameObject::ImportToWorld(UWorld* WorkingWorld, AActor* Parent)
{
	if (ImportedActor)
	{
		return ImportedActor;
	}
	
	FActorSpawnParameters SpawnParameters = {};
	SpawnParameters.Owner = Parent;
	SpawnParameters.InitialActorLabel = m_Name;
	FTransform Transform;
	
	if (URedUnityTransform* TransformComponent = FindComponentByClass<URedUnityTransform>())
	{
		Transform = TransformComponent->GetTransform();	
	}
	
	ImportedActor = WorkingWorld->SpawnActor<ATargetPoint>(ATargetPoint::StaticClass(),Transform, SpawnParameters);
	
	if (Parent)
	{
		ImportedActor->AttachToActor(Parent, FAttachmentTransformRules::KeepRelativeTransform);
	}
	else
	{
		static FName NAME_UnityObjects = TEXT("UnityObjects");
		ImportedActor->SetFolderPath(NAME_UnityObjects);
	}
	if (URedUnityMeshFilter* MeshFilter = FindComponentByClass<URedUnityMeshFilter>())
	{
		MeshFilter->GetMesh();
	}
	
	return ImportedActor;
}
