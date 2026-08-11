#include "RedUnityNativeImporter.h"

#include "Core/RedUnityAsset.h"
#include "Core/RedUnityImporterSubsystem.h"

UObject* URedUnityNativeImporter::LoadOrImport()
{
	if (ImportedObject)
	{
		return ImportedObject;
	}
	
	FString ObjectPath =  GetObjectPath();
	
	ImportedObject = LoadObject<UObject>(nullptr,ObjectPath);
	
	if (ImportedObject)
	{
		return ImportedObject;
	}
	
	if (URedUnityAsset* Asset = GetOrLoadAsset())
	{
		if (URedUnityObject* MainObject = Asset->GetObject<URedUnityObject>(mainObjectFileID))
		{
			ImportedObject = MainObject->Import(this);
			MainObject->SetImportedObject(ImportedObject);
		}
	}
	
	return ImportedObject;
	
}
