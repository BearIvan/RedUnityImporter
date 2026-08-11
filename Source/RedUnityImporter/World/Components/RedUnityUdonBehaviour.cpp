#include "RedUnityUdonBehaviour.h"

#include "Core/RedUnityImporterSubsystem.h"
#include "Kismet2/ComponentEditorUtils.h"
#include "Misc/Base64.h"
#include "Udon/RedUdonBehaviourComponent.h"
#include "Udon/RedUdonDataTypes.h"
#include "Udon/RedUdonProgram.h"
#include "Udon/RedUdonVideoPlayer.h"

namespace
{
class FRedUnityUdonBehaviourPrivate final
{
public:
	static constexpr uint8 OdinObject			 = 0x01;
	static constexpr uint8 OdinExternalReference = 0x0B;
	static constexpr uint8 OdinInt32			 = 0x17;
	static constexpr uint8 OdinUInt32			 = 0x19;
	static constexpr uint8 OdinInt64			 = 0x1B;
	static constexpr uint8 OdinUInt64			 = 0x1D;
	static constexpr uint8 OdinSingle			 = 0x1F;
	static constexpr uint8 OdinDouble			 = 0x21;
	static constexpr uint8 OdinString			 = 0x27;
	static constexpr uint8 OdinBoolean			 = 0x2B;

	static bool MatchesUdonVariableUtf16(const TArray<uint8>& Data, int32 Offset, const TCHAR* Text)
	{
		for (int32 Index = 0; Text[Index] != 0; ++Index)
		{
			const int32 ByteOffset = Offset + Index * 2;
			if (!Data.IsValidIndex(ByteOffset + 1) || Data[ByteOffset] != static_cast<uint8>(Text[Index]) || Data[ByteOffset + 1] != 0)
			{
				return false;
			}
		}
		return true;
	}

	static int32 FindUdonVariableUtf16(const TArray<uint8>& Data, const TCHAR* Text, int32 StartOffset, int32 EndOffset)
	{
		const int32 TextBytes  = FCString::Strlen(Text) * 2;
		const int32 LastOffset = FMath::Min(EndOffset, Data.Num()) - TextBytes;
		for (int32 Offset = FMath::Max(0, StartOffset); Offset <= LastOffset; ++Offset)
		{
			if (MatchesUdonVariableUtf16(Data, Offset, Text))
			{
				return Offset;
			}
		}
		return INDEX_NONE;
	}

	static bool ReadUInt32(const TArray<uint8>& Data, int32 Offset, uint32& OutValue)
	{
		if (Offset < 0 || Offset + 4 > Data.Num())
		{
			return false;
		}
		OutValue = static_cast<uint32>(Data[Offset]) | static_cast<uint32>(Data[Offset + 1]) << 8 | static_cast<uint32>(Data[Offset + 2]) << 16 | static_cast<uint32>(Data[Offset + 3]) << 24;
		return true;
	}

	static bool ReadUInt64(const TArray<uint8>& Data, int32 Offset, uint64& OutValue)
	{
		uint32 Low	= 0;
		uint32 High = 0;
		if (!ReadUInt32(Data, Offset, Low) || !ReadUInt32(Data, Offset + 4, High))
		{
			return false;
		}
		OutValue = static_cast<uint64>(Low) | static_cast<uint64>(High) << 32;
		return true;
	}

	static bool ReadUtf16String(const TArray<uint8>& Data, int32 Offset, int32 Length, FString& OutString)
	{
		if (Length < 0 || Length > (Data.Num() - Offset) / 2)
		{
			return false;
		}
		OutString.Reset(Length);
		for (int32 Index = 0; Index < Length; ++Index)
		{
			const uint16 CodeUnit = static_cast<uint16>(Data[Offset + Index * 2]) | static_cast<uint16>(Data[Offset + Index * 2 + 1]) << 8;
			OutString.AppendChar(static_cast<TCHAR>(CodeUnit));
		}
		return true;
	}

	static bool ReadOdinStringValue(const TArray<uint8>& Data, int32 Offset, FString& OutString)
	{
		// Odin strings may have an explicit non-null marker before their length.
		if (Data.IsValidIndex(Offset) && Data[Offset] == 0x01)
		{
			++Offset;
		}
		uint32 Length = 0;
		return ReadUInt32(Data, Offset, Length) && Length <= static_cast<uint32>(MAX_int32) && ReadUtf16String(Data, Offset + 4, static_cast<int32>(Length), OutString);
	}

	static bool DecodeObjectValue(
		const TArray<uint8>&			   Data,
		int32							   ValueOffset,
		int32							   RecordEnd,
		const TArray<TObjectPtr<UObject>>& ObjectReferences,
		FRedUdonValue&					   OutValue)
	{
		int32 CollectionOffset = INDEX_NONE;
		for (int32 Offset = ValueOffset; Offset + 6 <= RecordEnd; ++Offset)
		{
			if (Data[Offset] == 0x06 && Data[Offset + 1] == 0x03)
			{
				uint32 Count = 0;
				if (ReadUInt32(Data, Offset + 2, Count) && Count <= 100000)
				{
					CollectionOffset = Offset;
					OutValue.Type	 = ERedUdonValueType::ObjectArray;
					OutValue.Objects.Reserve(static_cast<int32>(Count));
					for (int32 Cursor = Offset + 6;
						 Cursor + 5 <= RecordEnd && OutValue.Objects.Num() < static_cast<int32>(Count);
						 ++Cursor)
					{
						if (Data[Cursor] != 0x0C)
						{
							continue;
						}
						uint32 ReferenceIndex = 0;
						if (ReadUInt32(Data, Cursor + 1, ReferenceIndex) && ReferenceIndex <= static_cast<uint32>(MAX_int32) && ObjectReferences.IsValidIndex(static_cast<int32>(ReferenceIndex)))
						{
							OutValue.Objects.Add(ObjectReferences[static_cast<int32>(ReferenceIndex)]);
							Cursor += 4;
						}
					}
					return true;
				}
			}
		}

		for (int32 Offset = ValueOffset; Offset + 5 <= RecordEnd; ++Offset)
		{
			if (Data[Offset] != 0x0C)
			{
				continue;
			}
			uint32 ReferenceIndex = 0;
			if (ReadUInt32(Data, Offset + 1, ReferenceIndex) && ReferenceIndex <= static_cast<uint32>(MAX_int32) && ObjectReferences.IsValidIndex(static_cast<int32>(ReferenceIndex)))
			{
				OutValue.Type	= ERedUdonValueType::Object;
				OutValue.Object = ObjectReferences[static_cast<int32>(ReferenceIndex)];
				return true;
			}
		}
		return CollectionOffset != INDEX_NONE;
	}

	static bool DecodePrimitiveArray(
		const TArray<uint8>& Data,
		int32				 TypeOffset,
		int32				 TypeEnd,
		int32				 ValueOffset,
		int32				 RecordEnd,
		FRedUdonValue&		 OutValue)
	{
		ERedUdonValueType ArrayType	  = ERedUdonValueType::None;
		int32			  ElementSize = 0;
		if (FindUdonVariableUtf16(Data, TEXT("System.Boolean[]"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			ArrayType	= ERedUdonValueType::BooleanArray;
			ElementSize = 1;
		}
		else if (FindUdonVariableUtf16(Data, TEXT("System.Int32[]"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			ArrayType	= ERedUdonValueType::Int32Array;
			ElementSize = 4;
		}
		else if (FindUdonVariableUtf16(Data, TEXT("System.UInt32[]"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			ArrayType	= ERedUdonValueType::UInt32Array;
			ElementSize = 4;
		}
		else if (FindUdonVariableUtf16(Data, TEXT("System.Int64[]"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			ArrayType	= ERedUdonValueType::Int64Array;
			ElementSize = 8;
		}
		else if (FindUdonVariableUtf16(Data, TEXT("System.UInt64[]"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			ArrayType	= ERedUdonValueType::UInt64Array;
			ElementSize = 8;
		}
		else if (FindUdonVariableUtf16(Data, TEXT("System.Single[]"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			ArrayType	= ERedUdonValueType::FloatArray;
			ElementSize = 4;
		}
		else if (FindUdonVariableUtf16(Data, TEXT("System.Double[]"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			ArrayType	= ERedUdonValueType::DoubleArray;
			ElementSize = 8;
		}
		if (ArrayType == ERedUdonValueType::None)
		{
			return false;
		}

		for (int32 Offset = ValueOffset; Offset + 9 <= RecordEnd; ++Offset)
		{
			if (Data[Offset] != 0x08)
			{
				continue;
			}
			uint32 Count = 0;
			if (!ReadUInt32(Data, Offset + 1, Count) || Count > 100000)
			{
				continue;
			}
			const int32 RawDataOffset = Offset + 9;
			if (static_cast<uint64>(RawDataOffset) + static_cast<uint64>(Count) * ElementSize > static_cast<uint64>(RecordEnd))
			{
				continue;
			}

			OutValue.Type = ArrayType;
			switch (ArrayType)
			{
			case ERedUdonValueType::BooleanArray:
				OutValue.Booleans.SetNum(Count);
				for (uint32 Index = 0; Index < Count; ++Index)
					OutValue.Booleans[Index] = Data[RawDataOffset + Index] != 0;
				break;
			case ERedUdonValueType::Int32Array:
				OutValue.Int32s.SetNum(Count);
				FMemory::Memcpy(OutValue.Int32s.GetData(), Data.GetData() + RawDataOffset, Count * ElementSize);
				break;
			case ERedUdonValueType::UInt32Array:
				OutValue.UInt32s.SetNum(Count);
				FMemory::Memcpy(OutValue.UInt32s.GetData(), Data.GetData() + RawDataOffset, Count * ElementSize);
				break;
			case ERedUdonValueType::Int64Array:
				OutValue.Int64s.SetNum(Count);
				FMemory::Memcpy(OutValue.Int64s.GetData(), Data.GetData() + RawDataOffset, Count * ElementSize);
				break;
			case ERedUdonValueType::UInt64Array:
				OutValue.UInt64s.SetNum(Count);
				FMemory::Memcpy(OutValue.UInt64s.GetData(), Data.GetData() + RawDataOffset, Count * ElementSize);
				break;
			case ERedUdonValueType::FloatArray:
				OutValue.Floats.SetNum(Count);
				FMemory::Memcpy(OutValue.Floats.GetData(), Data.GetData() + RawDataOffset, Count * ElementSize);
				break;
			case ERedUdonValueType::DoubleArray:
				OutValue.Doubles.SetNum(Count);
				FMemory::Memcpy(OutValue.Doubles.GetData(), Data.GetData() + RawDataOffset, Count * ElementSize);
				break;
			default:
				break;
			}
			return true;
		}
		return false;
	}

	static bool DecodeValue(
		const TArray<uint8>&			   Data,
		uint8							   Marker,
		int32							   TypeOffset,
		int32							   TypeEnd,
		int32							   ValueOffset,
		int32							   RecordEnd,
		const TArray<TObjectPtr<UObject>>& ObjectReferences,
		UObject*						   ValueOuter,
		FRedUdonValue&					   OutValue)
	{
		if (FindUdonVariableUtf16(Data, TEXT("VRC.SDK3.Data.DataDictionary"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			OutValue.Type		  = ERedUdonValueType::Object;
			OutValue.ObjectStorage = ERedUdonObjectStorage::InlineObject;
			OutValue.InlineObject  = NewObject<URedUdonDataDictionary>(ValueOuter ? ValueOuter : GetTransientPackage());
			OutValue.Object		  = OutValue.InlineObject;
			return true;
		}
		if (FindUdonVariableUtf16(Data, TEXT("VRC.SDK3.Data.DataList"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			OutValue.Type		  = ERedUdonValueType::Object;
			OutValue.ObjectStorage = ERedUdonObjectStorage::InlineObject;
			OutValue.InlineObject  = NewObject<URedUdonDataList>(ValueOuter ? ValueOuter : GetTransientPackage());
			OutValue.Object		  = OutValue.InlineObject;
			return true;
		}
		if (FindUdonVariableUtf16(Data, TEXT("VRC.SDK3.Data.DataToken"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			OutValue.Type		  = ERedUdonValueType::Object;
			OutValue.ObjectStorage = ERedUdonObjectStorage::InlineObject;
			OutValue.InlineObject  = NewObject<URedUdonDataToken>(ValueOuter ? ValueOuter : GetTransientPackage());
			OutValue.Object		  = OutValue.InlineObject;
			return true;
		}
		if (FindUdonVariableUtf16(Data, TEXT("VRC.SDKBase.VRCUrl"), TypeOffset, TypeEnd) != INDEX_NONE)
		{
			const int32 UrlFieldOffset = FindUdonVariableUtf16(Data, TEXT("url"), ValueOffset, RecordEnd);
			FString		UrlString;
			if (UrlFieldOffset != INDEX_NONE)
			{
				ReadOdinStringValue(Data, UrlFieldOffset + 3 * 2, UrlString);
			}
			URedUdonUrl* Url = NewObject<URedUdonUrl>(ValueOuter ? ValueOuter : GetTransientPackage());
			Url->Url		 = MoveTemp(UrlString);
			OutValue.Type		  = ERedUdonValueType::Object;
			OutValue.ObjectStorage = ERedUdonObjectStorage::InlineObject;
			OutValue.InlineObject  = Url;
			OutValue.Object		  = Url;
			return true;
		}
		if (DecodePrimitiveArray(Data, TypeOffset, TypeEnd, ValueOffset, RecordEnd, OutValue))
		{
			return true;
		}
		uint32 Value32 = 0;
		uint64 Value64 = 0;
		switch (Marker)
		{
		case OdinBoolean:
			if (!Data.IsValidIndex(ValueOffset))
				return false;
			OutValue.Type	 = ERedUdonValueType::Boolean;
			OutValue.Boolean = Data[ValueOffset] != 0;
			return true;
		case OdinInt32:
		case OdinUInt32:
			if (!ReadUInt32(Data, ValueOffset, Value32))
				return false;
			OutValue.Type	= Marker == OdinInt32 ? ERedUdonValueType::Int32 : ERedUdonValueType::UInt32;
			OutValue.Int32	= static_cast<int32>(Value32);
			OutValue.UInt32 = Value32;
			return true;
		case OdinInt64:
		case OdinUInt64:
			if (!ReadUInt64(Data, ValueOffset, Value64))
				return false;
			OutValue.Type	= Marker == OdinInt64 ? ERedUdonValueType::Int64 : ERedUdonValueType::UInt64;
			OutValue.Int64	= static_cast<int64>(Value64);
			OutValue.UInt64 = Value64;
			return true;
		case OdinSingle:
			if (!ReadUInt32(Data, ValueOffset, Value32))
				return false;
			OutValue.Type = ERedUdonValueType::Float;
			FMemory::Memcpy(&OutValue.Float, &Value32, sizeof(float));
			return true;
		case OdinDouble:
			if (!ReadUInt64(Data, ValueOffset, Value64))
				return false;
			OutValue.Type = ERedUdonValueType::Double;
			FMemory::Memcpy(&OutValue.Double, &Value64, sizeof(double));
			return true;
		case OdinString:
			OutValue.Type = ERedUdonValueType::String;
			return ReadOdinStringValue(Data, ValueOffset, OutValue.String);
		case OdinExternalReference:
			if (!ReadUInt32(Data, ValueOffset, Value32) || Value32 > static_cast<uint32>(MAX_int32) || !ObjectReferences.IsValidIndex(static_cast<int32>(Value32)))
			{
				return false;
			}
			OutValue.Type	= ERedUdonValueType::Object;
			OutValue.Object = ObjectReferences[static_cast<int32>(Value32)];
			return true;
		case OdinObject:
		{
			// Odin serializes an empty UnityEngine.Object-derived array without any
			// external-reference entries. DecodeObjectValue therefore has nothing to
			// discover and used to drop the public variable completely. The program's
			// initial scalar System.Object value was then exposed in Details as None.
			// Preserve the declared array type even when the collection is empty.
			const bool bDeclaredObjectArray =
				FindUdonVariableUtf16(Data, TEXT("[]"), TypeOffset, TypeEnd) != INDEX_NONE;
			if (!bDeclaredObjectArray)
			{
				return DecodeObjectValue(Data, ValueOffset, RecordEnd, ObjectReferences, OutValue);
			}

			FRedUdonValue DecodedValue;
			if (DecodeObjectValue(Data, ValueOffset, RecordEnd, ObjectReferences, DecodedValue))
			{
				if (DecodedValue.Type == ERedUdonValueType::ObjectArray)
				{
					OutValue = MoveTemp(DecodedValue);
					return true;
				}
				if (DecodedValue.Type == ERedUdonValueType::Object && DecodedValue.Object)
				{
					OutValue.Objects.Add(DecodedValue.Object);
				}
			}
			OutValue.Type = ERedUdonValueType::ObjectArray;
			return true;
		}
		default:
			return false;
		}
	}

	static int32 DecodePublicVariables(
		const FString&					   EncodedVariables,
		const TArray<TObjectPtr<UObject>>& ObjectReferences,
		UObject*						   ValueOuter,
		TMap<FName, FRedUdonValue>&		   OutVariables)
	{
		TArray<uint8> Data;
		if (EncodedVariables.IsEmpty() || !FBase64::Decode(EncodedVariables, Data))
		{
			return 0;
		}

		constexpr int32 SymbolFieldBytes = 10 * 2;
		constexpr int32 ValueFieldBytes	 = 5 * 2;
		int32			DecodedCount	 = 0;
		int32			SearchOffset	 = 0;
		while (true)
		{
			const int32 SymbolOffset = FindUdonVariableUtf16(Data, TEXT("SymbolName"), SearchOffset, Data.Num());
			if (SymbolOffset == INDEX_NONE)
			{
				break;
			}
			SearchOffset = SymbolOffset + SymbolFieldBytes;

			const int32 NameHeader = SymbolOffset + SymbolFieldBytes;
			uint32		NameLength = 0;
			if (!Data.IsValidIndex(NameHeader) || Data[NameHeader] != 0x01 || !ReadUInt32(Data, NameHeader + 1, NameLength) || NameLength > 4096)
			{
				continue;
			}

			FString SymbolName;
			if (!ReadUtf16String(Data, NameHeader + 5, static_cast<int32>(NameLength), SymbolName))
			{
				continue;
			}

			const int32 NextSymbol		 = FindUdonVariableUtf16(Data, TEXT("SymbolName"), NameHeader + 5 + NameLength * 2, Data.Num());
			const int32 RecordEnd		 = NextSymbol == INDEX_NONE ? Data.Num() : NextSymbol;
			const int32 ValueFieldOffset = FindUdonVariableUtf16(Data, TEXT("Value"), NameHeader + 5 + NameLength * 2, RecordEnd);
			if (ValueFieldOffset == INDEX_NONE || ValueFieldOffset < 6)
			{
				continue;
			}

			FRedUdonValue Value;
			const uint8	  Marker	 = Data[ValueFieldOffset - 6];
			const int32	  TypeOffset = NameHeader + 5 + static_cast<int32>(NameLength) * 2;
			if (DecodeValue(
					Data,
					Marker,
					TypeOffset,
					ValueFieldOffset,
					ValueFieldOffset + ValueFieldBytes,
					RecordEnd,
					ObjectReferences,
					ValueOuter,
					Value))
			{
				OutVariables.Add(FName(SymbolName), MoveTemp(Value));
				++DecodedCount;
			}
		}
		return DecodedCount;
	}
};
}

#if WITH_DEV_AUTOMATION_TESTS
int32 URedUnityUdonBehaviour::DecodePublicVariablesForAutomation(
	const FString&					   EncodedVariables,
	const TArray<TObjectPtr<UObject>>& ObjectReferences,
	UObject*						   ValueOuter,
	TMap<FName, FRedUdonValue>&		   OutVariables)
{
	return FRedUnityUdonBehaviourPrivate::DecodePublicVariables(
		EncodedVariables,
		ObjectReferences,
		ValueOuter,
		OutVariables);
}
#endif

void URedUnityUdonBehaviour::ImportComponent(AActor* Parent)
{
	if (!Parent)
	{
		return;
	}

	URedUdonBehaviourComponent* Component = NewObject<URedUdonBehaviourComponent>(Parent, NAME_None, RF_Transactional);
	ImportedComponent					  = Component;
	SetImportedObject(Component);
	TArray<TObjectPtr<UObject>> ObjectReferences;
	ObjectReferences.Reserve(publicVariablesUnityEngineObjects.Num());
	for (URedUnityObject* UnityObject : publicVariablesUnityEngineObjects)
	{
		ObjectReferences.Add(UnityObject);
	}

	const int32 DecodedVariableCount = FRedUnityUdonBehaviourPrivate::DecodePublicVariables(
		serializedPublicVariablesBytesString,
		ObjectReferences,
		Component,
		Component->PublicVariables);
	if (!serializedPublicVariablesBytesString.IsEmpty() && DecodedVariableCount == 0)
	{
		UE_LOG(LogRedUnityImporter, Warning, TEXT("Unable to decode Udon public variables"));
	}

	if (URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>())
	{
		Component->Program = Cast<URedUdonProgram>(ImporterSubsystem->LoadOrImport(serializedProgramAsset));
	}
	if (!Component->Program)
	{
		UE_LOG(
			LogRedUnityImporter,
			Warning,
			TEXT("Unable to load serialized Udon program %s:%lld"),
			*serializedProgramAsset.guid.ToString(),
			serializedProgramAsset.fileID);
	}
	// bIsActive is transient and is not copied into the PIE world. Persist Unity's
	// enabled state through bAutoActivate so BeginPlay can actually run StartUdon().
	Component->SetAutoActivate(m_Enabled);
	Parent->AddInstanceComponent(Component);
	Component->RegisterComponent();
	Component->SetActive(m_Enabled, true);
}

int32 URedUnityUdonBehaviour::ResolveImportedReferences(bool bClearUnresolved)
{
	if (!ImportedComponent)
	{
		return 0;
	}

	int32 UnresolvedCount = 0;
	auto  ResolveObject	  = [bClearUnresolved, &UnresolvedCount](UObject* Object) -> UObject*
	{
		URedUnityObject* UnityObject = Cast<URedUnityObject>(Object);
		if (!UnityObject)
		{
			return Object;
		}
		if (UObject* ImportedObject = UnityObject->ResolveImportedObject())
		{
			return ImportedObject;
		}
		++UnresolvedCount;
		return bClearUnresolved ? nullptr : Object;
	};

	TFunction<void(FRedUdonValue&)> ResolveValue;
	ResolveValue = [this, &ResolveObject, &ResolveValue](FRedUdonValue& Value)
	{
		if (Value.Type == ERedUdonValueType::Object)
		{
			Value.Object = ResolveObject(Value.Object);
			if (UActorComponent* ReferencedComponent = Cast<UActorComponent>(Value.Object))
			{
				Value.ObjectStorage = ERedUdonObjectStorage::ComponentReference;
				Value.ComponentReference.Reference = FComponentEditorUtils::MakeComponentReference(
					ImportedComponent->GetOwner(), ReferencedComponent);
				Value.Object = nullptr;
			}
		}
		else if (Value.Type == ERedUdonValueType::ObjectArray)
		{
			for (TObjectPtr<UObject>& Object : Value.Objects)
			{
				Object = ResolveObject(Object);
			}
			// System.Object[] can contain boxed primitive values as well as Unity
			// object references.  Resolve nested object values too; otherwise a
			// reference stored in a boxed array element remains the imported
			// URedUnityObject wrapper at runtime.
			for (URedUdonBoxedValue* BoxedValue : Value.BoxedValues)
			{
				if (BoxedValue)
				{
					ResolveValue(BoxedValue->Value);
				}
			}
		}
	};

	for (TPair<FName, FRedUdonValue>& Pair : ImportedComponent->PublicVariables)
	{
		ResolveValue(Pair.Value);
	}

	if (ImportedComponent->Program)
	{
		for (FRedUdonHeapVariable& Variable : ImportedComponent->Program->InitialHeap)
		{
			if (Variable.InitialValue.Type != ERedUdonValueType::Object && Variable.InitialValue.Type != ERedUdonValueType::ObjectArray)
			{
				continue;
			}
			ResolveValue(Variable.InitialValue);
		}
		ImportedComponent->Program->MarkPackageDirty();
	}

	if (bClearUnresolved && UnresolvedCount > 0)
	{
		UE_LOG(
			LogRedUnityImporter,
			Warning,
			TEXT("Udon behaviour %s has %d unresolved Unity object reference(s)"),
			*GetPathName(),
			UnresolvedCount);
	}
	return UnresolvedCount;
}
