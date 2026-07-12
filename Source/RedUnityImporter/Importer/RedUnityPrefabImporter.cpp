#include "RedUnityPrefabImporter.h"

#include "Core/RedUnityAsset.h"
#include "Core/RedUnityImporterSubsystem.h"
#include "Resources/RedUnityPrefab.h"

UObject* URedUnityPrefabImporter::LoadOrImport()
{
	checkNoEntry();
	return nullptr;
}

URedUnityAsset* URedUnityPrefabImporter::GetOrLoadAsset()
{
	if (UnityAsset)
	{
		return UnityAsset;
	}
	
	Super::GetOrLoadAsset();
	
	{
		URedUnityObject* UnityObject = ::NewObject<URedUnityPrefab>(UnityAsset);
		UnityAsset->Objects.Add(100100000, UnityObject);
		UnityObject->FiledId = 100100000;
	}
	
	return UnityAsset;
}
