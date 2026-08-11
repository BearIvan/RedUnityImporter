#include "RedUnityAudioImporter.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Core/RedUnityAsset.h"
#include "Core/RedUnityImporterSubsystem.h"
#include "Factories/SoundFactory.h"
#include "Sound/SoundWave.h"

UObject* URedUnityAudioClip::ResolveImportedObject()
{
	if (ImportedUEObject)
	{
		return ImportedUEObject;
	}
	const URedUnityAsset* Asset = GetTypedOuter<URedUnityAsset>();
	URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>();
	if (!Asset || !ImporterSubsystem)
	{
		return nullptr;
	}
	if (URedUnityImporter* Importer = ImporterSubsystem->AssetsByGuid.FindRef(Asset->Guid))
	{
		ImportedUEObject = Importer->LoadOrImport();
	}
	return ImportedUEObject;
}

URedUnityAsset* URedUnityAudioImporter::GetOrLoadAsset()
{
	if (UnityAsset)
	{
		return UnityAsset;
	}
	URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>();
	if (!ImporterSubsystem)
	{
		return nullptr;
	}
	UnityAsset = NewObject<URedUnityAsset>(ImporterSubsystem, NAME_None, RF_Transient);
	UnityAsset->FilePathName = FileName;
	UnityAsset->Guid = Guid;
	URedUnityAudioClip* AudioClip = NewObject<URedUnityAudioClip>(UnityAsset);
	AudioClip->FiledId = 8300000;
	UnityAsset->Objects.Add(AudioClip->FiledId, AudioClip);
	return UnityAsset;
}

UObject* URedUnityAudioImporter::LoadOrImport()
{
	if (ImportedObject)
	{
		return ImportedObject;
	}

	const FString ObjectPath = GetObjectPath();
	ImportedObject = LoadObject<USoundWave>(nullptr, *ObjectPath);
	if (ImportedObject)
	{
		return ImportedObject;
	}

	if (!FPaths::FileExists(FileName))
	{
		UE_LOG(LogRedUnityImporter, Error, TEXT("Audio source file does not exist: %s"), *FileName);
		return nullptr;
	}

	UPackage* Package = CreatePackage(*GetPackagePath());
	if (!Package)
	{
		UE_LOG(LogRedUnityImporter, Error, TEXT("Unable to create package for audio source %s"), *FileName);
		return nullptr;
	}

	USoundFactory* Factory = NewObject<USoundFactory>();
	Factory->SuppressImportDialogs();
	ImportedObject = UFactory::StaticImportObject(
		USoundWave::StaticClass(),
		Package,
		FName(*GetObjectName()),
		RF_Public | RF_Standalone | RF_Transactional,
		*FileName,
		nullptr,
		Factory);

	if (!ImportedObject)
	{
		UE_LOG(LogRedUnityImporter, Error, TEXT("Unable to import Unity AudioClip %s"), *FileName);
		return nullptr;
	}

	FAssetRegistryModule::AssetCreated(ImportedObject);
	ImportedObject->MarkPackageDirty();
	return ImportedObject;
}
