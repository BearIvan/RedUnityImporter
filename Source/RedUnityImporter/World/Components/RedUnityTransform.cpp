#include "RedUnityTransform.h"


void URedUnityTransform::ImportComponent(AActor* Parent)
{
	Parent->Modify();
	
	if (!ensure(!m_CorrespondingSourceObject))
	{
		return;
	}
	
	if (!ensure(!m_PrefabInstance))
	{
		return;
	}
	
	if (!ensure(!m_PrefabAsset))
	{
		return;
	}
	
	USceneComponent* Component = Parent->GetRootComponent();

	if (!Component)
	{
		const FName ComponentName = MakeUniqueObjectName(
			Parent,
			USceneComponent::StaticClass(),
			*FString::Printf(TEXT("UnityTransform")));

		Component = NewObject<USceneComponent>(
			Parent,
			USceneComponent::StaticClass(),
			ComponentName,
			RF_Transactional);

		Parent->SetRootComponent(Component);
		Parent->AddInstanceComponent(Component);
		Component->RegisterComponent();
	}

	ImportedComponent = Component;
	SetImportedObject(ImportedComponent);

	ImportedComponent->Modify();

	ImportedComponent->SetRelativeTransform(GetTransform());

	if (USceneComponent* InParent = GetParentComponent())
	{
		ImportedComponent->AttachToComponent(InParent, FAttachmentTransformRules::KeepRelativeTransform);
	}

}

FTransform URedUnityTransform::GetTransform() const
{
	return FTransform(m_LocalRotation,(FVector)m_LocalPosition*100.f, m_LocalScale);;
}

USceneComponent* URedUnityTransform::GetParentComponent()
{
	if ( m_Father)
	{
		return m_Father->ImportedComponent? m_Father->ImportedComponent : m_Father->GetParentComponent();
	}
	return nullptr;
}

