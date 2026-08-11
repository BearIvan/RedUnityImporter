#include "Udon/RedOdinBinaryReader.h"

namespace
{
bool IsNamedEntry(const ERedOdinBinaryEntryType EntryType)
{
	switch (EntryType)
	{
	case ERedOdinBinaryEntryType::NamedStartOfReferenceNode:
	case ERedOdinBinaryEntryType::NamedStartOfStructNode:
	case ERedOdinBinaryEntryType::NamedInternalReference:
	case ERedOdinBinaryEntryType::NamedExternalReferenceByIndex:
	case ERedOdinBinaryEntryType::NamedExternalReferenceByGuid:
	case ERedOdinBinaryEntryType::NamedExternalReferenceByString:
	case ERedOdinBinaryEntryType::NamedSByte:
	case ERedOdinBinaryEntryType::NamedByte:
	case ERedOdinBinaryEntryType::NamedShort:
	case ERedOdinBinaryEntryType::NamedUShort:
	case ERedOdinBinaryEntryType::NamedInt:
	case ERedOdinBinaryEntryType::NamedUInt:
	case ERedOdinBinaryEntryType::NamedLong:
	case ERedOdinBinaryEntryType::NamedULong:
	case ERedOdinBinaryEntryType::NamedFloat:
	case ERedOdinBinaryEntryType::NamedDouble:
	case ERedOdinBinaryEntryType::NamedDecimal:
	case ERedOdinBinaryEntryType::NamedChar:
	case ERedOdinBinaryEntryType::NamedString:
	case ERedOdinBinaryEntryType::NamedGuid:
	case ERedOdinBinaryEntryType::NamedBoolean:
	case ERedOdinBinaryEntryType::NamedNull:
		return true;
	default:
		return false;
	}
}
}

bool FRedOdinBinaryValue::IsNode() const
{
	return EntryType == ERedOdinBinaryEntryType::NamedStartOfReferenceNode ||
		EntryType == ERedOdinBinaryEntryType::UnnamedStartOfReferenceNode ||
		EntryType == ERedOdinBinaryEntryType::NamedStartOfStructNode ||
		EntryType == ERedOdinBinaryEntryType::UnnamedStartOfStructNode;
}

bool FRedOdinBinaryValue::IsReferenceNode() const
{
	return EntryType == ERedOdinBinaryEntryType::NamedStartOfReferenceNode ||
		EntryType == ERedOdinBinaryEntryType::UnnamedStartOfReferenceNode;
}

bool FRedOdinBinaryValue::IsArray() const
{
	return EntryType == ERedOdinBinaryEntryType::StartOfArray ||
		EntryType == ERedOdinBinaryEntryType::PrimitiveArray;
}

bool FRedOdinBinaryValue::IsNull() const
{
	return EntryType == ERedOdinBinaryEntryType::NamedNull ||
		EntryType == ERedOdinBinaryEntryType::UnnamedNull;
}

const FRedOdinBinaryValue* FRedOdinBinaryValue::FindChild(const TCHAR* ChildName) const
{
	return Children.FindByPredicate(
		[ChildName](const FRedOdinBinaryValue& Child)
		{
			return Child.Name.Equals(ChildName, ESearchCase::CaseSensitive);
		});
}

void FRedOdinBinaryValue::FindChildren(const TCHAR* ChildName, TArray<const FRedOdinBinaryValue*>& OutChildren) const
{
	for (const FRedOdinBinaryValue& Child : Children)
	{
		if (Child.Name.Equals(ChildName, ESearchCase::CaseSensitive))
		{
			OutChildren.Add(&Child);
		}
		Child.FindChildren(ChildName, OutChildren);
	}
}

bool FRedOdinBinaryReader::Read(
	const TArray<uint8>& Data,
	TArray<FRedOdinBinaryValue>& OutValues,
	FString& OutError)
{
	DataView = Data;
	Offset = 0;
	Error.Reset();
	Types.Reset();
	References.Reset();
	OutValues.Reset();

	while (Offset < DataView.Num())
	{
		if (DataView[Offset] == static_cast<uint8>(ERedOdinBinaryEntryType::EndOfStream))
		{
			++Offset;
			break;
		}
		FRedOdinBinaryValue& Value = OutValues.AddDefaulted_GetRef();
		if (!ReadValue(Value))
		{
			OutValues.Reset();
			OutError = Error;
			return false;
		}
	}

	if (Offset != DataView.Num())
	{
		Fail(TEXT("Data follows Odin EndOfStream entry."));
		OutValues.Reset();
		OutError = Error;
		return false;
	}

	// Tree construction may move values while arrays grow. Build stable pointers only after parsing.
	TArray<const FRedOdinBinaryValue*> Pending;
	for (const FRedOdinBinaryValue& Root : OutValues)
	{
		Pending.Add(&Root);
	}
	while (!Pending.IsEmpty())
	{
		const FRedOdinBinaryValue* Value = Pending.Pop(EAllowShrinking::No);
		if (Value->IsReferenceNode())
		{
			if (Value->ReferenceId < 0 || References.Contains(Value->ReferenceId))
			{
				Error = FString::Printf(TEXT("Invalid or duplicate Odin reference id %d at byte %d."), Value->ReferenceId, Value->SourceOffset);
				OutValues.Reset();
				References.Reset();
				OutError = Error;
				return false;
			}
			References.Add(Value->ReferenceId, Value);
		}
		for (const FRedOdinBinaryValue& Child : Value->Children)
		{
			Pending.Add(&Child);
		}
	}

	OutError.Reset();
	return true;
}

bool FRedOdinBinaryReader::ReadValue(FRedOdinBinaryValue& OutValue)
{
	OutValue.SourceOffset = Offset;
	uint8 Marker = 0;
	if (!ReadPod(Marker))
	{
		return false;
	}
	OutValue.EntryType = static_cast<ERedOdinBinaryEntryType>(Marker);
	if (Marker > static_cast<uint8>(ERedOdinBinaryEntryType::UnnamedExternalReferenceByString))
	{
		return Fail(TEXT("Unknown Odin binary entry type."));
	}
	if (!ReadName(OutValue.EntryType, OutValue.Name))
	{
		return false;
	}

	switch (OutValue.EntryType)
	{
	case ERedOdinBinaryEntryType::NamedStartOfReferenceNode:
	case ERedOdinBinaryEntryType::UnnamedStartOfReferenceNode:
	case ERedOdinBinaryEntryType::NamedStartOfStructNode:
	case ERedOdinBinaryEntryType::UnnamedStartOfStructNode:
		return ReadNode(OutValue);
	case ERedOdinBinaryEntryType::StartOfArray:
		return ReadArray(OutValue);
	case ERedOdinBinaryEntryType::PrimitiveArray:
	{
		if (!ReadPod(OutValue.PrimitiveElementCount) || !ReadPod(OutValue.PrimitiveElementSize))
		{
			return false;
		}
		if (OutValue.PrimitiveElementCount < 0 || OutValue.PrimitiveElementSize <= 0)
		{
			return Fail(TEXT("Invalid Odin primitive-array dimensions."));
		}
		const int64 ByteCount = static_cast<int64>(OutValue.PrimitiveElementCount) * OutValue.PrimitiveElementSize;
		return ReadBytes(ByteCount, OutValue.Payload);
	}
	case ERedOdinBinaryEntryType::NamedInternalReference:
	case ERedOdinBinaryEntryType::UnnamedInternalReference:
	case ERedOdinBinaryEntryType::NamedExternalReferenceByIndex:
	case ERedOdinBinaryEntryType::UnnamedExternalReferenceByIndex:
		return ReadPod(OutValue.ReferenceId);
	case ERedOdinBinaryEntryType::NamedExternalReferenceByGuid:
	case ERedOdinBinaryEntryType::UnnamedExternalReferenceByGuid:
	case ERedOdinBinaryEntryType::NamedGuid:
	case ERedOdinBinaryEntryType::UnnamedGuid:
	case ERedOdinBinaryEntryType::NamedDecimal:
	case ERedOdinBinaryEntryType::UnnamedDecimal:
		return ReadBytes(16, OutValue.Payload);
	case ERedOdinBinaryEntryType::NamedExternalReferenceByString:
	case ERedOdinBinaryEntryType::UnnamedExternalReferenceByString:
	case ERedOdinBinaryEntryType::NamedString:
	case ERedOdinBinaryEntryType::UnnamedString:
		return ReadString(OutValue.StringValue);
	case ERedOdinBinaryEntryType::NamedSByte:
	case ERedOdinBinaryEntryType::UnnamedSByte:
	{
		int8 Value = 0;
		if (!ReadPod(Value)) return false;
		OutValue.SignedValue = Value;
		return true;
	}
	case ERedOdinBinaryEntryType::NamedByte:
	case ERedOdinBinaryEntryType::UnnamedByte:
	{
		uint8 Value = 0;
		if (!ReadPod(Value)) return false;
		OutValue.UnsignedValue = Value;
		return true;
	}
	case ERedOdinBinaryEntryType::NamedShort:
	case ERedOdinBinaryEntryType::UnnamedShort:
	{
		int16 Value = 0;
		if (!ReadPod(Value)) return false;
		OutValue.SignedValue = Value;
		return true;
	}
	case ERedOdinBinaryEntryType::NamedUShort:
	case ERedOdinBinaryEntryType::UnnamedUShort:
	case ERedOdinBinaryEntryType::NamedChar:
	case ERedOdinBinaryEntryType::UnnamedChar:
	{
		uint16 Value = 0;
		if (!ReadPod(Value)) return false;
		OutValue.UnsignedValue = Value;
		return true;
	}
	case ERedOdinBinaryEntryType::NamedInt:
	case ERedOdinBinaryEntryType::UnnamedInt:
	{
		int32 Value = 0;
		if (!ReadPod(Value)) return false;
		OutValue.SignedValue = Value;
		return true;
	}
	case ERedOdinBinaryEntryType::NamedUInt:
	case ERedOdinBinaryEntryType::UnnamedUInt:
	{
		uint32 Value = 0;
		if (!ReadPod(Value)) return false;
		OutValue.UnsignedValue = Value;
		return true;
	}
	case ERedOdinBinaryEntryType::NamedLong:
	case ERedOdinBinaryEntryType::UnnamedLong:
	{
		return ReadPod(OutValue.SignedValue);
	}
	case ERedOdinBinaryEntryType::NamedULong:
	case ERedOdinBinaryEntryType::UnnamedULong:
		return ReadPod(OutValue.UnsignedValue);
	case ERedOdinBinaryEntryType::NamedFloat:
	case ERedOdinBinaryEntryType::UnnamedFloat:
	{
		float Value = 0.0f;
		if (!ReadPod(Value)) return false;
		OutValue.FloatingValue = Value;
		return true;
	}
	case ERedOdinBinaryEntryType::NamedDouble:
	case ERedOdinBinaryEntryType::UnnamedDouble:
		return ReadPod(OutValue.FloatingValue);
	case ERedOdinBinaryEntryType::NamedBoolean:
	case ERedOdinBinaryEntryType::UnnamedBoolean:
	{
		uint8 Value = 0;
		if (!ReadPod(Value)) return false;
		OutValue.BooleanValue = Value != 0;
		return true;
	}
	case ERedOdinBinaryEntryType::NamedNull:
	case ERedOdinBinaryEntryType::UnnamedNull:
		return true;
	case ERedOdinBinaryEntryType::EndOfNode:
	case ERedOdinBinaryEntryType::EndOfArray:
	case ERedOdinBinaryEntryType::TypeName:
	case ERedOdinBinaryEntryType::TypeId:
	case ERedOdinBinaryEntryType::EndOfStream:
	case ERedOdinBinaryEntryType::Invalid:
	default:
		return Fail(TEXT("Unexpected structural Odin entry."));
	}
}

bool FRedOdinBinaryReader::ReadNode(FRedOdinBinaryValue& OutValue)
{
	if (!ReadType(OutValue))
	{
		return false;
	}
	if (OutValue.IsReferenceNode() && !ReadPod(OutValue.ReferenceId))
	{
		return false;
	}

	while (Offset < DataView.Num())
	{
		if (DataView[Offset] == static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode))
		{
			++Offset;
			return true;
		}
		FRedOdinBinaryValue& Child = OutValue.Children.AddDefaulted_GetRef();
		if (!ReadValue(Child))
		{
			return false;
		}
	}
	return Fail(TEXT("Unterminated Odin node."));
}

bool FRedOdinBinaryReader::ReadArray(FRedOdinBinaryValue& OutValue)
{
	if (!ReadPod(OutValue.ArrayLength) || OutValue.ArrayLength < 0)
	{
		return Fail(TEXT("Invalid Odin array length."));
	}

	while (Offset < DataView.Num())
	{
		if (DataView[Offset] == static_cast<uint8>(ERedOdinBinaryEntryType::EndOfArray))
		{
			++Offset;
			return true;
		}
		FRedOdinBinaryValue& Child = OutValue.Children.AddDefaulted_GetRef();
		if (!ReadValue(Child))
		{
			return false;
		}
	}
	return Fail(TEXT("Unterminated Odin array."));
}

bool FRedOdinBinaryReader::ReadType(FRedOdinBinaryValue& OutValue)
{
	uint8 Marker = 0;
	if (!ReadPod(Marker))
	{
		return false;
	}
	switch (static_cast<ERedOdinBinaryEntryType>(Marker))
	{
	case ERedOdinBinaryEntryType::TypeName:
		if (!ReadPod(OutValue.TypeId) || OutValue.TypeId < 0 || !ReadString(OutValue.TypeName))
		{
			return false;
		}
		if (Types.Contains(OutValue.TypeId))
		{
			return Fail(TEXT("Duplicate Odin type id."));
		}
		Types.Add(OutValue.TypeId, OutValue.TypeName);
		return true;
	case ERedOdinBinaryEntryType::TypeId:
		if (!ReadPod(OutValue.TypeId))
		{
			return false;
		}
		if (const FString* TypeName = Types.Find(OutValue.TypeId))
		{
			OutValue.TypeName = *TypeName;
			return true;
		}
		return Fail(TEXT("Unknown Odin type id."));
	case ERedOdinBinaryEntryType::UnnamedNull:
		return true;
	default:
		return Fail(TEXT("Expected Odin TypeName, TypeID or UnnamedNull."));
	}
}

bool FRedOdinBinaryReader::ReadName(const ERedOdinBinaryEntryType EntryType, FString& OutName)
{
	return !IsNamedEntry(EntryType) || ReadString(OutName);
}

bool FRedOdinBinaryReader::ReadString(FString& OutValue)
{
	uint8 CharacterSize = 0;
	int32 CharacterCount = 0;
	if (!ReadPod(CharacterSize) || !ReadPod(CharacterCount))
	{
		return false;
	}
	if (CharacterSize > 1 || CharacterCount < 0)
	{
		return Fail(TEXT("Invalid Odin string header."));
	}
	const int64 ByteCount = static_cast<int64>(CharacterCount) * (CharacterSize == 0 ? 1 : 2);
	if (static_cast<int64>(Offset) + ByteCount > DataView.Num())
	{
		return Fail(TEXT("Odin string exceeds the binary stream."));
	}

	OutValue.Reset(CharacterCount);
	for (int32 Index = 0; Index < CharacterCount; ++Index)
	{
		if (CharacterSize == 0)
		{
			OutValue.AppendChar(static_cast<TCHAR>(DataView[Offset++]));
		}
		else
		{
			const uint16 Character = static_cast<uint16>(DataView[Offset]) |
				static_cast<uint16>(DataView[Offset + 1]) << 8;
			Offset += 2;
			OutValue.AppendChar(static_cast<TCHAR>(Character));
		}
	}
	return true;
}

bool FRedOdinBinaryReader::ReadBytes(const int64 Count, TArray<uint8>& OutValue)
{
	if (Count < 0 || static_cast<int64>(Offset) + Count > DataView.Num() || Count > MAX_int32)
	{
		return Fail(TEXT("Odin payload exceeds the binary stream."));
	}
	OutValue.Reset(static_cast<int32>(Count));
	OutValue.Append(DataView.GetData() + Offset, static_cast<int32>(Count));
	Offset += static_cast<int32>(Count);
	return true;
}

bool FRedOdinBinaryReader::Fail(const TCHAR* Message)
{
	if (Error.IsEmpty())
	{
		Error = FString::Printf(TEXT("%s Offset: %d."), Message, Offset);
	}
	return false;
}
