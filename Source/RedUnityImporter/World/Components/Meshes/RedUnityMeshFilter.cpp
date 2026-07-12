#include "RedUnityMeshFilter.h"

#include "Core/RedUnityImporterSubsystem.h"

void URedUnityMeshFilter::ImportComponent(AActor* Parent)
{
	Super::ImportComponent(Parent);
}

UStaticMesh* URedUnityMeshFilter::GetMesh() const
{
	if (OverrideMesh)
	{
		return OverrideMesh;
	}

	if (URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>())
	{
		return Cast<UStaticMesh>(ImporterSubsystem->LoadOrImport(m_Mesh));
	}
	return nullptr;
}

void URedUnityMeshFilter::SetOverrideMesh(UStaticMesh* InOverrideMesh)
{
	OverrideMesh = InOverrideMesh;
}
