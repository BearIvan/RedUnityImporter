#include "RedUnityGameObject.h"
#include "Components/RedUnityAudioSource.h"
#include "Components/RedUnityTransform.h"
#include "Components/Meshes/RedUnityLODGroup.h"
#include "Components/Meshes/RedUnityMeshCollider.h"
#include "Components/Meshes/RedUnityMeshFilter.h"
#include "Components/Meshes/RedUnityMeshRenderer.h"
#include "Components/RedUnityUdonBehaviour.h"
#include "Components/RedUnityVRCAVProVideo.h"
#include "Udon/RedUnityGameObjectActor.h"


AActor* URedUnityGameObject::ImportToWorld(UWorld* WorkingWorld, bool bImportVisuals)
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
	
	ImportedActor = WorkingWorld->SpawnActor<ARedUnityGameObjectActor>(ARedUnityGameObjectActor::StaticClass(),Transform, SpawnParameters);
	SetImportedObject(ImportedActor);
	
	if (!bSkip && bImportVisuals)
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
	if (bImportVisuals)
	{
		if (URedUnityMeshCollider* MeshCollider = FindComponentByClass<URedUnityMeshCollider>())
		{
			MeshCollider->ImportComponent(ImportedActor);
		}
	}

	for (const FRedUnityComponentRef& ComponentReference : m_Component)
	{
		if (URedUnityAudioSource* AudioSource = Cast<URedUnityAudioSource>(ComponentReference.component))
		{
			AudioSource->ImportComponent(ImportedActor);
		}
	}

	for (const FRedUnityComponentRef& ComponentReference : m_Component)
	{
		if (URedUnityVRCAVProVideoPlayer* VideoPlayer = Cast<URedUnityVRCAVProVideoPlayer>(ComponentReference.component))
		{
			VideoPlayer->ImportComponent(ImportedActor);
		}
	}

	for (const FRedUnityComponentRef& ComponentReference : m_Component)
	{
		if (URedUnityVRCAVProVideoSpeaker* VideoSpeaker = Cast<URedUnityVRCAVProVideoSpeaker>(ComponentReference.component))
		{
			VideoSpeaker->ImportComponent(ImportedActor);
		}
	}

	for (const FRedUnityComponentRef& ComponentReference : m_Component)
	{
		if (URedUnityUdonBehaviour* UdonBehaviour = Cast<URedUnityUdonBehaviour>(ComponentReference.component))
		{
			UdonBehaviour->ImportComponent(ImportedActor);
		}
	}

	CastChecked<ARedUnityGameObjectActor>(ImportedActor)->InitializeUnityActive(m_IsActive != 0);
	ImportedActor->Tags.AddUnique(*FString::Printf(TEXT("UnityLayer_%d"), m_Layer));
	if (!m_TagString.IsEmpty() && !m_TagString.Equals(TEXT("Untagged"), ESearchCase::CaseSensitive))
	{
		ImportedActor->Tags.AddUnique(*FString::Printf(TEXT("UnityTag_%s"), *m_TagString));
	}
	if (m_StaticEditorFlags != 0)
	{
		ImportedActor->Tags.AddUnique(*FString::Printf(TEXT("UnityStaticFlags_%d"), m_StaticEditorFlags));
	}

	TInlineComponentArray<USceneComponent*> SceneComponents(ImportedActor);
	for (USceneComponent* SceneComponent : SceneComponents)
	{
		SceneComponent->SetMobility(IsStatic() ? EComponentMobility::Static : EComponentMobility::Movable);
	}
	
	if (!ImportedActor->GetAttachParentActor())
	{
		static FName NAME_UnityObjects = TEXT("UnityObjects");
		ImportedActor->SetFolderPath(NAME_UnityObjects);
	}
		
	return ImportedActor;
}

bool URedUnityGameObject::IsActiveInHierarchy() const
{
	if (m_IsActive == 0)
	{
		return false;
	}

	const URedUnityTransform* Transform = FindComponentByClass<URedUnityTransform>();
	const URedUnityGameObject* ParentGameObject =
		Transform && Transform->m_Father ? Transform->m_Father->m_GameObject : nullptr;
	return !ParentGameObject || ParentGameObject == this || ParentGameObject->IsActiveInHierarchy();
}

bool URedUnityGameObject::IsNavigationStatic() const
{
	static constexpr int32 NavigationStaticFlag = 1 << 3;
	return (m_StaticEditorFlags & NavigationStaticFlag) != 0;
}

bool URedUnityGameObject::IsStatic() const
{
	return m_StaticEditorFlags != 0;
}
