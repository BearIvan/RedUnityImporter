#pragma once

#include "CoreMinimal.h"
#include "Udon/RedOdinBinaryReader.h"
#include "Udon/RedUdonProgram.h"

class FRedUdonOdinProgramDecoder final
{
public:
	bool Decode(
		const TArray<uint8>& Data,
		const TArray<TObjectPtr<UObject>>& UnityObjects,
		UObject* ValueOuter,
		TArray<uint8>& OutByteCode,
		TMap<FName, int32>& OutSymbols,
		TMap<FName, int32>& OutEntryPoints,
		TArray<FRedUdonHeapVariable>& OutHeap,
		FString& OutError);

private:
	void DecodeProgramTables(TMap<FName, int32>& OutSymbols, TMap<FName, int32>& OutEntryPoints) const;
	void DecodeSymbolTable(const FRedOdinBinaryValue& Table, TMap<FName, int32>& OutSymbols) const;
	void DecodeHeap(
		const TMap<FName, int32>& Symbols,
		const TArray<TObjectPtr<UObject>>& UnityObjects,
		UObject* ValueOuter,
		TArray<FRedUdonHeapVariable>& OutHeap) const;
	void DecodeHeapRecord(
		const FRedOdinBinaryValue& Record,
		const TMap<int32, FName>& SymbolsByAddress,
		const TArray<TObjectPtr<UObject>>& UnityObjects,
		UObject* ValueOuter,
		TArray<FRedUdonHeapVariable>& OutHeap) const;
	void DecodeHeapValue(
		const FRedOdinBinaryValue& Item,
		const FRedOdinBinaryValue& Value,
		const FString& TypeHint,
		const TArray<TObjectPtr<UObject>>& UnityObjects,
		UObject* ValueOuter,
		FRedUdonHeapVariable& OutVariable) const;

	const FRedOdinBinaryValue* FindNamed(const TCHAR* Name) const;
	const FRedOdinBinaryValue* FindNamed(const FRedOdinBinaryValue& Parent, const TCHAR* Name) const;
	const FRedOdinBinaryValue* FindEntry(const FRedOdinBinaryValue& Parent, ERedOdinBinaryEntryType EntryType) const;
	const FRedOdinBinaryValue* Resolve(const FRedOdinBinaryValue* Value) const;
	bool ReadInteger(const FRedOdinBinaryValue& Value, int64& OutValue) const;
	bool ReadNumber(const FRedOdinBinaryValue& Value, double& OutValue) const;
	bool ReadString(const FRedOdinBinaryValue& Value, FString& OutValue) const;
	bool ReadFloatMember(const FRedOdinBinaryValue& Value, const TCHAR* Name, float& OutValue) const;
	void CollectMetadata(const FRedOdinBinaryValue& Value, FString& OutMetadata, TSet<const FRedOdinBinaryValue*>& Visited) const;
	void CollectPairs(const FRedOdinBinaryValue& Value, TArray<const FRedOdinBinaryValue*>& OutPairs) const;
	int32 FindExternalObjectIndex(const FRedOdinBinaryValue& Value, TSet<const FRedOdinBinaryValue*>& Visited) const;

	FRedOdinBinaryReader Reader;
	TArray<FRedOdinBinaryValue> Roots;
};
