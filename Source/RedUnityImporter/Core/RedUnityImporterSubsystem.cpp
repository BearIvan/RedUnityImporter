#include "RedUnityImporterSubsystem.h"

#include "RedUnityAsset.h"
#include "RedUnityObject.h"
#include "RedUnityYamlParser.h"
#include "Importer/RedUnityImporter.h"
#include "Importer/RedUnityNativeImporter.h"
#include "Resources/RedUnityMesh.h"
#include "World/RedUnityWorld.h"

void URedUnityImporterSubsystem::Clear()
{
	UnknownClasses.Empty();
	UnknownScriptGuids.Empty();
	Classes.Empty();
	ImporterClasses.Empty();
	ProjectPath.Empty();
	Assets.Empty();
	AssetsByGuid.Empty();
	CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
}

void URedUnityImporterSubsystem::RefreshClasses()
{
	UnknownClasses.Empty();
	UnknownScriptGuids.Empty();
	Classes.Empty();
	ScriptClasses.Empty();
	// {
	//      FARFilter Filter;
	//      Filter.ClassPaths.Add(UBlueprint::StaticClass()->GetClassPathName());
	//      Filter.bRecursiveClasses = true;
	//      Filter.TagsAndValues.Add(FBlueprintTags::NativeParentClassPath, FObjectPropertyBase::GetExportPath(URedUnityObject::StaticClass()));
	//
	//      const FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	//
	//      TArray<FAssetData> AssetDataList;
	//      AssetRegistryModule.Get().GetAssets(Filter, AssetDataList);
	//
	//      for (const FAssetData& InAssetData : AssetDataList)
	//      {
	//          int32 BPClassFlagsInt;
	//          InAssetData.GetTagValue(FBlueprintTags::ClassFlags, BPClassFlagsInt);
	//
	//          if (!!(BPClassFlagsInt & static_cast<int32>( CLASS_Abstract | CLASS_HideDropDown | CLASS_Deprecated | CLASS_NewerVersionExists)))
	//          {
	//              continue;
	//          }
	//          if (!InAssetData.IsAssetLoaded())
	//          {
	//              InAssetData.GetAsset();
	//          }
	//      }
	//  }
	//
	TArray<UClass*> Libraries;
	GetDerivedClasses(URedUnityObject::StaticClass(), Libraries);
	for (UClass* LibraryClass : Libraries)
	{
		if (LibraryClass->HasMetaData(TEXT("UnityClassId")))
		{
			Classes.Add(LibraryClass->GetIntMetaData(TEXT("UnityClassId")), LibraryClass);
		}
		if (LibraryClass->HasMetaData(TEXT("UnityScriptGuid")))
		{
			FString ScriptGuid = LibraryClass->GetMetaData(TEXT("UnityScriptGuid"));
			ScriptGuid.ToLowerInline();
			if (ScriptGuid.Len() == 32)
			{
				ScriptClasses.Add(ScriptGuid, LibraryClass);
			}
		}
		if (LibraryClass->HasMetaData(TEXT("UnityImporter")))
		{
			ImporterClasses.Add(LibraryClass->GetMetaData(TEXT("UnityImporter")), LibraryClass);
		}
	}
}

void URedUnityImporterSubsystem::SetProjectPath(const FString& Path)
{
	Clear();
	
	RefreshClasses();
	
	ProjectPath = FPaths::ConvertRelativePathToFull(Path);;

	TArray<FString> MetaFiles;

	IFileManager::Get().FindFilesRecursive(
		MetaFiles,
		*ProjectPath,
		TEXT("*.meta"),
		true,  // Files
		false, // Directories
		true   // Recursive
	);

	for (const FString& MetaFile : MetaFiles)
	{
		if (MetaFile.StartsWith(ProjectPath/TEXT("Library")))
		{
			continue;
		}
		FRedUnityYamlParser Parser;
		if (Parser.Parse(MetaFile))
		{
			for (auto& [Key, Class] :ImporterClasses)
			{
				if (Parser.Root.Has(TEXT("guid")) && Parser.Root.Has(Key))
				{
					URedUnityImporter* Importer = ::NewObject<URedUnityImporter>(this, Class);
					Importer->FileName = FPaths::GetBaseFilename(MetaFile,false);
					Importer->YamlSerialize(Parser.Root[Key]);
					FGuid InGuid = Parser.Root[TEXT("guid")];
					AssetsByGuid.Add(InGuid, Importer);
					Importer->Guid = InGuid;
				}
			}
		}
	}
}

void URedUnityImporterSubsystem::ImportWorld(const FString& FileName)
{
	RefreshClassesIfNecessary();

	URedUnityAsset* WorldAsset = LoadAsset(FileName);
	if (!WorldAsset)
	{
		UE_LOG(LogRedUnityImporter, Log, TEXT("Cant loading World %s"), *FileName);
		return;
	}
	
	
	URedUnityWorld* UnityWorld = URedUnityWorld::FindOrCreateForAsset(WorldAsset);
	if (!UnityWorld)
	{
		UE_LOG(LogRedUnityImporter, Log, TEXT("Cant find or reconstruct SceneRoots in %s"), *FileName);
		return;
	}
	
	UnityWorld->ImportWorld(GWorld);
	
	//
	// UE_LOG(LogRedUnityImporter, Log, TEXT("Loading World %s"), *FileName);
	//
	// FRedUnityYamlParser Parser;
	// Parser.Parse(FileName);
	//
	// UE_LOG(LogRbmkUnityImporter, Log, TEXT("Objects Count: %d"), Parser.Root.ObjectByID.Num());
	//
	//
	// UWorld* WorkingWorld = GWorld;
	//
	// TFunction<void(AActor* OwnerActor, FRedUnityYamlValue& Transform)> SpawnActor = [this,&SpawnActor,&Parser,WorkingWorld](AActor* OwnerActor, FRedUnityYamlValue& Transform)
	// {
	// 	if (Transform.ClassId != 4)
	// 	{
	// 		return;
	// 	}
	//
	// 	FActorSpawnParameters SpawnParameters = {};
	// 	SpawnParameters.Owner = OwnerActor;
	// 	FVector Position = FVector(Transform[TEXT("m_LocalPosition")][TEXT("z")], Transform[TEXT("m_LocalPosition")][TEXT("x")], Transform[TEXT("m_LocalPosition")][TEXT("y")]);
	//
	// 	Position *= 100.f;
	// 	{
	// 		int64 fileID = Transform[TEXT("m_GameObject")][TEXT("fileID")];
	// 		if (TSharedPtr<FRedUnityYamlValue>* GameObjectSharedPtr = Parser.Root.ObjectByID.Find(fileID))
	// 		{
	// 			FRedUnityYamlValue& GameObject = *GameObjectSharedPtr->Get();
	// 			if (GameObject.ClassId == 1)
	// 			{
	// 				SpawnParameters.InitialActorLabel = GameObject[TEXT("m_Name")].Scalar;
	// 			}
	// 		}
	// 	}
	//
	// 	AActor* OutActor = WorkingWorld->SpawnActor<ATargetPoint>(Position, FRotator::ZeroRotator, SpawnParameters);
	//
	// 	if (OwnerActor)
	// 	{
	// 		OutActor->AttachToActor(OwnerActor, FAttachmentTransformRules::KeepRelativeTransform);
	// 	}
	// 	else
	// 	{
	// 		static FName NAME_UnityObjects = TEXT("UnityObjects");
	// 		OutActor->SetFolderPath(NAME_UnityObjects);
	// 	}
	//
	// 	FRedUnityYamlValue& m_Children = Transform[TEXT("m_Children")];
	// 	for (int32 i = 0; i < m_Children.Num(); i++)
	// 	{
	// 		int64 fileID = m_Children[i][TEXT("fileID")];
	// 		if (TSharedPtr<FRedUnityYamlValue>* ComponentValueSharedPtr = Parser.Root.ObjectByID.Find(fileID))
	// 		{
	// 			FRedUnityYamlValue& ChildrenTransform = *ComponentValueSharedPtr->Get();
	// 			SpawnActor(OutActor, ChildrenTransform);
	// 		}
	// 	}
	// };
	//
	// if (TSharedPtr<FRedUnityYamlValue>* SceneRootsValueSharedPtr = Parser.Root.ObjectByID.Find(0x7FFFFFFFFFFFFFFF))
	// {
	// 	FRedUnityYamlValue& SceneRoots = *SceneRootsValueSharedPtr->Get();
	// 	FRedUnityYamlValue& Roots = SceneRoots[TEXT("m_Roots")];
	// 	for (int32 i = 0; i < Roots.Num(); i++)
	// 	{
	// 		int64 fileID = Roots[i][TEXT("fileID")];
	// 		if (TSharedPtr<FRedUnityYamlValue>* ComponentValueSharedPtr = Parser.Root.ObjectByID.Find(fileID))
	// 		{
	// 			FRedUnityYamlValue& Transform = *ComponentValueSharedPtr->Get();
	// 			SpawnActor(nullptr, Transform);
	// 		}
	// 	}
	// }
}

URedUnityAsset* URedUnityImporterSubsystem::LoadAsset(const FString& FileName)
{
	RefreshClassesIfNecessary();

	FString FixFullPath = FPaths::ConvertRelativePathToFull(FileName);
	if (Assets.Contains(FixFullPath))
	{
		return Assets[FixFullPath];
	}
	
	if (!FixFullPath.StartsWith(ProjectPath))
	{
		return nullptr;
	}

	UE_LOG(LogRedUnityImporter, Log, TEXT("Loading Asset %s"), *FixFullPath);
	URedUnityAsset* NewAsset = ::NewObject<URedUnityAsset>(this,URedUnityAsset::StaticClass(),NAME_None,RF_Transient);
	NewAsset->FilePathName = FixFullPath;
	
	FRedUnityYamlParser Parser;
	if (!Parser.Parse(FixFullPath))
	{
		UE_LOG(LogRedUnityImporter, Log, TEXT("Cant loading Asset %s"), *FixFullPath);
		NewAsset->MarkAsGarbage();
		return nullptr;
	}
	NewAsset->YamlSerialize(Parser.Root);
	
	Assets.Add(FixFullPath, NewAsset);
	return NewAsset;
}

void URedUnityImporterSubsystem::RefreshClassesIfNecessary()
{
	if (Classes.IsEmpty())
	{
		RefreshClasses();
	}
}

URedUnityObject* URedUnityImporterSubsystem::NewObject(
	URedUnityAsset* AssetOwner,
	int64 ClassId,
	int64 FileId,
	const FRedUnityYamlValue* SerializedObject)
{
	if (ClassId != 114 && UnknownClasses.Contains(ClassId))
	{
		return nullptr;
	}

	TSubclassOf<URedUnityObject> ObjectClass;
	FString ScriptGuid;
	if (ClassId == 114 && SerializedObject && SerializedObject->Has(TEXT("m_Script")))
	{
		const FRedUnityYamlValue& ScriptReference = (*SerializedObject)[TEXT("m_Script")];
		if (ScriptReference.Has(TEXT("guid")))
		{
			ScriptGuid = ScriptReference[TEXT("guid")].Scalar;
			ScriptGuid.ToLowerInline();
			if (UnknownScriptGuids.Contains(ScriptGuid))
			{
				return nullptr;
			}
			ObjectClass = ScriptClasses.FindRef(ScriptGuid);
		}
	}
	else
	{
		ObjectClass = Classes.FindRef(ClassId);
	}

	if (ObjectClass)
	{
		URedUnityObject* UnityObject = ::NewObject<URedUnityObject>(AssetOwner, ObjectClass);
		AssetOwner->Objects.Add(FileId, UnityObject);
		UnityObject->FiledId = FileId;
		return UnityObject;
	}

	if (ClassId != 114)
	{
		UnknownClasses.Add(ClassId);
	}
	else if (!ScriptGuid.IsEmpty())
	{
		UnknownScriptGuids.Add(ScriptGuid);
		UE_LOG(
			LogRedUnityImporter,
			Warning,
			TEXT("Unknown Unity MonoBehaviour script %s (FileID %lld) while importing asset %s"),
			*ScriptGuid,
			FileId,
			AssetOwner ? *AssetOwner->GetName() : TEXT("<null>"));
		return nullptr;
	}

	UE_LOG(
		LogRedUnityImporter,
		Error,
		TEXT("Unknown Unity ClassID %lld (FileID %lld) while importing asset %s"),
		ClassId,
		FileId,
		AssetOwner ? *AssetOwner->GetName() : TEXT("<null>")
	);

	return nullptr;
}

UObject* URedUnityImporterSubsystem::LoadOrImport(const FRedUnityAssetReference& Reference)
{
	if (URedUnityImporter* Importer = AssetsByGuid.FindRef(Reference.guid))
	{
		return Importer->LoadOrImport();
	}
	return nullptr;
}
