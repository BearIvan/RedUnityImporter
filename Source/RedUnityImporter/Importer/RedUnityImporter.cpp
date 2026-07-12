#include "RedUnityImporter.h"

#include "ObjectTools.h"
#include "PackageTools.h"
#include "Core/RedUnityAsset.h"
#include "Core/RedUnityImporterSubsystem.h"

FString URedUnityImporter::GetPackagePath() const
{
	URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>();
	if (ensure(ImporterSubsystem))
	{
		FString RelativePath = FPaths::GetPath(FileName);
		FPaths::MakePathRelativeTo(RelativePath, *ImporterSubsystem->ProjectPath);
		RelativePath.RemoveFromStart(TEXT("Assets/"));
		RelativePath = TEXT("/Game") / UPackageTools::SanitizePackageName(RelativePath) / GetObjectName();
		return MoveTemp(RelativePath);
	}
	return TEXT("");
}

FString URedUnityImporter::GetObjectName() const
{
	return ObjectTools::SanitizeInvalidChars(FPaths::GetBaseFilename(FileName), INVALID_OBJECTNAME_CHARACTERS);
}

FString URedUnityImporter::GetObjectPath() const
{
	return GetPackagePath() + TEXT(".") + GetObjectName();
}

URedUnityAsset* URedUnityImporter::GetOrLoadAsset()
{
	if (UnityAsset)
	{
		return UnityAsset;
	}
	if (URedUnityImporterSubsystem* Subsystem = GetTypedOuter<URedUnityImporterSubsystem>())
	{
		UnityAsset = Subsystem->LoadAsset(FileName);
	}
	
	if (UnityAsset)
	{
		UnityAsset->Guid = Guid;
	}
	
	return UnityAsset;
}
