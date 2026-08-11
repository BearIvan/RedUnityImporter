#pragma once

#include "EditorSubsystem.h"
#include "RedUnityImporterSubsystem.generated.h"

class URedUnityImporter;
class URedUnityAsset;
class URedUnityObject;
struct FRedUnityMeshLODGroupImportData;
struct FRedUnityYamlValue;



/**
 * 
 */
UCLASS(Transient,BlueprintType)
class REDUNITYIMPORTER_API URedUnityImporterSubsystem : public UEditorSubsystem
{
	GENERATED_BODY()
public:
	
	UFUNCTION(BlueprintCallable)
	void Clear();
	
	UFUNCTION(BlueprintCallable)
	void RefreshClasses();
	
	UFUNCTION(BlueprintCallable)
	void SetProjectPath(const FString& Path);
	
	UFUNCTION(BlueprintCallable)
	void ImportWorld(const FString& FileName);
	
	UFUNCTION(BlueprintCallable)
	URedUnityAsset* LoadAsset(const FString& FileName);
	
	UFUNCTION(BlueprintCallable)
	void RefreshClassesIfNecessary();
	
	URedUnityObject* NewObject(
		URedUnityAsset* AssetOwner,
		int64 ClassID,
		int64 FileId = 0,
		const FRedUnityYamlValue* SerializedObject = nullptr);
	
	UObject* LoadOrImport(const FRedUnityAssetReference& Reference);
	
	UPROPERTY(Transient,BlueprintReadOnly)
	TMap<int64,TSubclassOf<URedUnityObject>> Classes;

	UPROPERTY(Transient)
	TMap<FString,TSubclassOf<URedUnityObject>> ScriptClasses;
	
	UPROPERTY(Transient,BlueprintReadOnly)
	TMap<FString,TSubclassOf<URedUnityImporter>> ImporterClasses;
	
	UPROPERTY(Transient,BlueprintReadOnly)
	TMap<FString,URedUnityAsset*> Assets;
	
	UPROPERTY(Transient,BlueprintReadOnly)
	FString ProjectPath;
	
	UPROPERTY(Transient,BlueprintReadOnly)
	TMap<FGuid,URedUnityImporter*> AssetsByGuid;
private:
	TSet<int64> UnknownClasses;
	TSet<FString> UnknownScriptGuids;
};
