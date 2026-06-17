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

	ImportedComponent->Modify();
	//ImportedComponent->SetMobility(EComponentMobility::Static);
	ImportedComponent->SetStaticMesh(MeshFilter->GetMesh());

	Parent->SetRootComponent(ImportedComponent);
	Parent->AddInstanceComponent(ImportedComponent);
	
	ImportedComponent->RegisterComponent();
	Parent->Modify();
}
