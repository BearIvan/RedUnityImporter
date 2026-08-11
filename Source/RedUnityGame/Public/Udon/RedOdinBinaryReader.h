#pragma once

#include "CoreMinimal.h"

enum class ERedOdinBinaryEntryType : uint8
{
	Invalid = 0x00,
	NamedStartOfReferenceNode = 0x01,
	UnnamedStartOfReferenceNode = 0x02,
	NamedStartOfStructNode = 0x03,
	UnnamedStartOfStructNode = 0x04,
	EndOfNode = 0x05,
	StartOfArray = 0x06,
	EndOfArray = 0x07,
	PrimitiveArray = 0x08,
	NamedInternalReference = 0x09,
	UnnamedInternalReference = 0x0A,
	NamedExternalReferenceByIndex = 0x0B,
	UnnamedExternalReferenceByIndex = 0x0C,
	NamedExternalReferenceByGuid = 0x0D,
	UnnamedExternalReferenceByGuid = 0x0E,
	NamedSByte = 0x0F,
	UnnamedSByte = 0x10,
	NamedByte = 0x11,
	UnnamedByte = 0x12,
	NamedShort = 0x13,
	UnnamedShort = 0x14,
	NamedUShort = 0x15,
	UnnamedUShort = 0x16,
	NamedInt = 0x17,
	UnnamedInt = 0x18,
	NamedUInt = 0x19,
	UnnamedUInt = 0x1A,
	NamedLong = 0x1B,
	UnnamedLong = 0x1C,
	NamedULong = 0x1D,
	UnnamedULong = 0x1E,
	NamedFloat = 0x1F,
	UnnamedFloat = 0x20,
	NamedDouble = 0x21,
	UnnamedDouble = 0x22,
	NamedDecimal = 0x23,
	UnnamedDecimal = 0x24,
	NamedChar = 0x25,
	UnnamedChar = 0x26,
	NamedString = 0x27,
	UnnamedString = 0x28,
	NamedGuid = 0x29,
	UnnamedGuid = 0x2A,
	NamedBoolean = 0x2B,
	UnnamedBoolean = 0x2C,
	NamedNull = 0x2D,
	UnnamedNull = 0x2E,
	TypeName = 0x2F,
	TypeId = 0x30,
	EndOfStream = 0x31,
	NamedExternalReferenceByString = 0x32,
	UnnamedExternalReferenceByString = 0x33
};

struct REDUNITYGAME_API FRedOdinBinaryValue
{
	ERedOdinBinaryEntryType EntryType = ERedOdinBinaryEntryType::Invalid;
	FString Name;
	FString TypeName;
	FString StringValue;
	int32 TypeId = INDEX_NONE;
	int32 ReferenceId = INDEX_NONE;
	int32 SourceOffset = INDEX_NONE;
	int64 ArrayLength = INDEX_NONE;
	int32 PrimitiveElementCount = 0;
	int32 PrimitiveElementSize = 0;
	int64 SignedValue = 0;
	uint64 UnsignedValue = 0;
	double FloatingValue = 0.0;
	bool BooleanValue = false;
	TArray<uint8> Payload;
	TArray<FRedOdinBinaryValue> Children;

	bool IsNode() const;
	bool IsReferenceNode() const;
	bool IsArray() const;
	bool IsNull() const;
	const FRedOdinBinaryValue* FindChild(const TCHAR* ChildName) const;
	void FindChildren(const TCHAR* ChildName, TArray<const FRedOdinBinaryValue*>& OutChildren) const;
};

class REDUNITYGAME_API FRedOdinBinaryReader final
{
public:
	bool Read(const TArray<uint8>& Data, TArray<FRedOdinBinaryValue>& OutValues, FString& OutError);

	const TMap<int32, FString>& GetTypes() const { return Types; }
	const TMap<int32, const FRedOdinBinaryValue*>& GetReferences() const { return References; }

private:
	bool ReadValue(FRedOdinBinaryValue& OutValue);
	bool ReadNode(FRedOdinBinaryValue& OutValue);
	bool ReadArray(FRedOdinBinaryValue& OutValue);
	bool ReadType(FRedOdinBinaryValue& OutValue);
	bool ReadName(ERedOdinBinaryEntryType EntryType, FString& OutName);
	bool ReadString(FString& OutValue);
	bool ReadBytes(int64 Count, TArray<uint8>& OutValue);
	bool Fail(const TCHAR* Message);

	template <typename T>
	bool ReadPod(T& OutValue)
	{
		if (Offset < 0 || static_cast<int64>(Offset) + sizeof(T) > DataView.Num())
		{
			return Fail(TEXT("Unexpected end of Odin binary stream."));
		}
		FMemory::Memcpy(&OutValue, DataView.GetData() + Offset, sizeof(T));
		Offset += sizeof(T);
		return true;
	}

	TConstArrayView<uint8> DataView;
	int32 Offset = 0;
	FString Error;
	TMap<int32, FString> Types;
	TMap<int32, const FRedOdinBinaryValue*> References;
};
