#pragma once

#include "Core/RedUnityObject.h"
#include "RedUnitySerializedUdonProgramAsset.generated.h"

class URedUdonProgram;

UCLASS(meta = (UnityScriptGuid = "bf61d954ecb803046953c666facfb904"))
class REDUNITYIMPORTER_API URedUnitySerializedUdonProgramAsset : public URedUnityObject
{
	GENERATED_BODY()

public:
	virtual UObject*			Import					(URedUnityImporter* InImporter) override;
			URedUdonProgram*	CreateRuntimeProgram	(UObject* Outer) const;

private:
	static bool					DecompressGzip			(const TArray<uint8>& CompressedData, TArray<uint8>& OutData);
	URedUdonProgram*			CreateProgram			(UObject* Outer, FName Name, EObjectFlags Flags) const;

public:
	UPROPERTY(Transient, meta = (Unity))
	TArray<uint8> serializedProgramCompressedBytes;

	UPROPERTY(Transient, meta = (Unity))
	FString serializedProgramBytesString;

	UPROPERTY(Transient, meta = (Unity))
	FString serializedSignature;

	UPROPERTY(Transient, meta = (Unity))
	TArray<URedUnityObject*> programUnityEngineObjects;

	UPROPERTY(Transient, meta = (Unity))
	int32 serializationDataFormat = 0;
};
