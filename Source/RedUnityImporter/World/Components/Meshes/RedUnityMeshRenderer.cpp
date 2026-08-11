#include "RedUnityMeshRenderer.h"

#include "RedUnityMeshFilter.h"
#include "World/RedUnityGameObject.h"

void URedUnityMeshRenderer::ImportComponent(AActor* Parent)
{
	if (bSkip)
	{
		return;
	}
	
	USceneComponent* RootComponent = Parent->GetRootComponent();
	
	if (!ensure(!RootComponent))
	{
		return;
	}
	
	if (!ensure(m_GameObject))
	{
		return;
	}
	
	URedUnityMeshFilter* MeshFilter = m_GameObject->FindComponentByClass<URedUnityMeshFilter>();
	
	if (!ensure(MeshFilter))
	{
		return;
	}
	
	
	const FName ComponentName =
		MakeUniqueObjectName(
			Parent,
			USceneComponent::StaticClass(),
			*FString::Printf(TEXT("MeshRenderer")));

	ImportedComponent = NewObject<UStaticMeshComponent>(
		Parent,
		UStaticMeshComponent::StaticClass(),
		ComponentName,
		RF_Transactional);
	SetImportedObject(ImportedComponent);

	ImportedComponent->Modify();
	//ImportedComponent->SetMobility(EComponentMobility::Static);
	ImportedComponent->SetStaticMesh(MeshFilter->GetMesh());
	ImportedComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ImportedComponent->SetGenerateOverlapEvents(false);
	ImportedComponent->SetVisibility(m_Enabled != 0, true);
	ImportedComponent->SetHiddenInGame(m_Enabled == 0);

	Parent->SetRootComponent(ImportedComponent);
	Parent->AddInstanceComponent(ImportedComponent);
	
	ImportedComponent->RegisterComponent();
	Parent->Modify();
}
