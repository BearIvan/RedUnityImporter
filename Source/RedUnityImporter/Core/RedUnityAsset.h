#pragma once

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
	
	template<typename T> 
	T* GetObject(int64 FileId)
	{
		return Cast<T>(Objects.FindRef(FileId));
	}
	
	UPROPERTY(Transient,BlueprintReadOnly)
	FString FilePathName;
	
	UPROPERTY(Transient,BlueprintReadOnly)
	TMap<int64,URedUnityObject*> Objects;
};
