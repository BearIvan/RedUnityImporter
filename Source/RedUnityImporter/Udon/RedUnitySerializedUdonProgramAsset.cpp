#include "RedUnitySerializedUdonProgramAsset.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Importer/RedUnityImporter.h"
#include "Misc/Base64.h"
#include "RbmkUnityImporterPCH.h"
#include "Udon/RedUdonProgram.h"
#include "zlib.h"

bool URedUnitySerializedUdonProgramAsset::DecompressGzip(const TArray<uint8>& CompressedData, TArray<uint8>& OutData)
{
	if (CompressedData.Num() < 18 || CompressedData[0] != 0x1f || CompressedData[1] != 0x8b)
	{
		return false;
	}

	z_stream Stream = {};
	Stream.next_in	= const_cast<Bytef*>(reinterpret_cast<const Bytef*>(CompressedData.GetData()));
	Stream.avail_in = static_cast<uInt>(CompressedData.Num());

	if (inflateInit2(&Stream, MAX_WBITS + 16) != Z_OK)
	{
		return false;
	}

	constexpr int32 ChunkSize	  = 64 * 1024;
	int32			InflateResult = Z_OK;
	while (InflateResult == Z_OK)
	{
		const int32 WriteOffset = OutData.Num();
		OutData.AddUninitialized(ChunkSize);
		Stream.next_out	 = reinterpret_cast<Bytef*>(OutData.GetData() + WriteOffset);
		Stream.avail_out = ChunkSize;

		InflateResult = inflate(&Stream, Z_NO_FLUSH);
		OutData.SetNum(WriteOffset + ChunkSize - static_cast<int32>(Stream.avail_out), EAllowShrinking::No);
	}

	inflateEnd(&Stream);
	if (InflateResult != Z_STREAM_END)
	{
		OutData.Reset();
		return false;
	}

	return true;
}

UObject* URedUnitySerializedUdonProgramAsset::Import(URedUnityImporter* InImporter)
{
	if (!InImporter)
	{
		return nullptr;
	}

	UPackage* AssetPackage = CreatePackage(*InImporter->GetPackagePath());
	if (!AssetPackage)
	{
		return nullptr;
	}

	URedUdonProgram* Program = CreateProgram(
		AssetPackage,
		FName(*InImporter->GetObjectName()),
		RF_Public | RF_Standalone | RF_Transactional);
	if (!Program)
	{
		return nullptr;
	}

	FAssetRegistryModule::AssetCreated(Program);
	Program->MarkPackageDirty();
	return Program;
}

URedUdonProgram* URedUnitySerializedUdonProgramAsset::CreateRuntimeProgram(UObject* Outer) const
{
	return CreateProgram(Outer, NAME_None, RF_Transient);
}

URedUdonProgram* URedUnitySerializedUdonProgramAsset::CreateProgram(
	UObject*	 Outer,
	FName		 Name,
	EObjectFlags Flags) const
{
	if (!Outer)
	{
		return nullptr;
	}

	TArray<uint8> SerializedProgramData;
	if (!serializedProgramCompressedBytes.IsEmpty())
	{
		if (!DecompressGzip(serializedProgramCompressedBytes, SerializedProgramData))
		{
			UE_LOG(
				LogRedUnityImporter,
				Error,
				TEXT("Failed to decompress SerializedUdonProgramAsset %s[%lld]"),
				*GetName(),
				FiledId);
			return nullptr;
		}
	}
	else if (!serializedProgramBytesString.IsEmpty())
	{
		if (!FBase64::Decode(serializedProgramBytesString, SerializedProgramData))
		{
			UE_LOG(
				LogRedUnityImporter,
				Error,
				TEXT("Failed to decode SerializedUdonProgramAsset %s[%lld]"),
				*GetName(),
				FiledId);
			return nullptr;
		}
	}
	else
	{
		UE_LOG(
			LogRedUnityImporter,
			Warning,
			TEXT("SerializedUdonProgramAsset %s[%lld] contains no program data"),
			*GetName(),
			FiledId);
		return nullptr;
	}

	URedUdonProgram* RuntimeProgram		  = NewObject<URedUdonProgram>(Outer, Name, Flags);
	RuntimeProgram->SerializedProgramData = MoveTemp(SerializedProgramData);
	RuntimeProgram->SerializedUnityObjects.Reserve(programUnityEngineObjects.Num());
	for (URedUnityObject* UnityObject : programUnityEngineObjects)
	{
		RuntimeProgram->SerializedUnityObjects.Add(UnityObject);
	}
	if (!RuntimeProgram->DecodeSerializedProgram())
	{
		UE_LOG(
			LogRedUnityImporter,
			Error,
			TEXT("Failed to decode SerializedUdonProgramAsset %s[%lld]: %s"),
			*GetName(),
			FiledId,
			*RuntimeProgram->Information);
		return nullptr;
	}

	return RuntimeProgram;
}
