#include "RedUnityMeshFilter.h"

#include "Core/RedUnityImporterSubsystem.h"

UStaticMesh* URedUnityMeshFilter::GetMesh() const
{
	if (URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>())
	{
		return Cast<UStaticMesh>(ImporterSubsystem->LoadOrImport(m_Mesh));
	}
	return nullptr;
}
