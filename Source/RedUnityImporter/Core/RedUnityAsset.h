#pragma once
#include "Importer/RedUnityImporter.h"

#include "RedUnityAsset.generated.h"

struct FRedUnityYamlValue;
class URedUnityObject;

/**
 * 
 */
UCLASS()
class REDUNITYIMPORTER_API URedUnityAsset : public UObject
{
	GENERATED_BODY()
	
public:
	virtual void YamlSerialize(const FRedUnityYamlValue& From);

	int64 AllocateFileId();
	
	template<typename T> 
	T* GetObject(int64 FileId)
	{
		return Cast<T>(Objects.FindRef(FileId));
	}
	
	URedUnityObject* GetObject(int64 FileId)
	{
		return Objects.FindRef(FileId);
	}
	
	UPROPERTY(Transient,BlueprintReadOnly)
	FString FilePathName;
	
	UPROPERTY(Transient,BlueprintReadOnly)
	TMap<int64,URedUnityObject*> Objects;
	
	UPROPERTY(Transient)
	FGuid Guid;

private:
	int64 NextAllocatedFileId = INDEX_NONE;
};
