#include "Udon/RedUdonOdinProgramDecoder.h"

#include "Udon/RedUdonDataTypes.h"
#include "Udon/RedUdonRuntimeTypes.h"
#include "Udon/RedUdonVideoPlayer.h"

#include <type_traits>

bool FRedUdonOdinProgramDecoder::Decode(
	const TArray<uint8>& Data,
	const TArray<TObjectPtr<UObject>>& UnityObjects,
	UObject* ValueOuter,
	TArray<uint8>& OutByteCode,
	TMap<FName, int32>& OutSymbols,
	TMap<FName, int32>& OutEntryPoints,
	TArray<FRedUdonHeapVariable>& OutHeap,
	FString& OutError)
{
	OutByteCode.Reset();
	OutSymbols.Reset();
	OutEntryPoints.Reset();
	OutHeap.Reset();
	if (!Reader.Read(Data, Roots, OutError))
	{
		return false;
	}

	DecodeProgramTables(OutSymbols, OutEntryPoints);
	DecodeHeap(OutSymbols, UnityObjects, ValueOuter, OutHeap);

	const FRedOdinBinaryValue* ByteCode = FindNamed(TEXT("ByteCode"));
	if (ByteCode && ByteCode->EntryType != ERedOdinBinaryEntryType::PrimitiveArray)
	{
		ByteCode = FindEntry(*ByteCode, ERedOdinBinaryEntryType::PrimitiveArray);
	}
	if (!ByteCode || ByteCode->PrimitiveElementSize != 1)
	{
		OutError = TEXT("Odin ByteCode primitive byte array was not found.");
		return false;
	}
	OutByteCode = ByteCode->Payload;
	return true;
}

void FRedUdonOdinProgramDecoder::DecodeProgramTables(
	TMap<FName, int32>& OutSymbols,
	TMap<FName, int32>& OutEntryPoints) const
{
	if (const FRedOdinBinaryValue* EntryPoints = FindNamed(TEXT("EntryPoints")))
	{
		DecodeSymbolTable(*EntryPoints, OutEntryPoints);
	}
	if (const FRedOdinBinaryValue* SymbolTable = FindNamed(TEXT("SymbolTable")))
	{
		DecodeSymbolTable(*SymbolTable, OutSymbols);
	}
}

void FRedUdonOdinProgramDecoder::DecodeSymbolTable(
	const FRedOdinBinaryValue& Table,
	TMap<FName, int32>& OutSymbols) const
{
	const FRedOdinBinaryValue* Name = Table.FindChild(TEXT("Name"));
	const FRedOdinBinaryValue* Address = Table.FindChild(TEXT("Address"));
	if (Name && Address)
	{
		FString SymbolName;
		int64 SymbolAddress = 0;
		if (ReadString(*Name, SymbolName) && ReadInteger(*Address, SymbolAddress) &&
			!SymbolName.IsEmpty() && SymbolAddress >= 0 && SymbolAddress <= MAX_int32)
		{
			OutSymbols.Add(FName(SymbolName), static_cast<int32>(SymbolAddress));
		}
	}
	for (const FRedOdinBinaryValue& Child : Table.Children)
	{
		DecodeSymbolTable(Child, OutSymbols);
	}
}

void FRedUdonOdinProgramDecoder::DecodeHeap(
	const TMap<FName, int32>& Symbols,
	const TArray<TObjectPtr<UObject>>& UnityObjects,
	UObject* ValueOuter,
	TArray<FRedUdonHeapVariable>& OutHeap) const
{
	const FRedOdinBinaryValue* HeapDump = FindNamed(TEXT("HeapDump"));
	if (!HeapDump)
	{
		return;
	}

	TMap<int32, FName> SymbolsByAddress;
	for (const TPair<FName, int32>& Symbol : Symbols)
	{
		SymbolsByAddress.FindOrAdd(Symbol.Value, Symbol.Key);
	}
	TArray<const FRedOdinBinaryValue*> Pairs;
	CollectPairs(*HeapDump, Pairs);
	for (const FRedOdinBinaryValue* Pair : Pairs)
	{
		DecodeHeapRecord(*Pair, SymbolsByAddress, UnityObjects, ValueOuter, OutHeap);
	}
}

void FRedUdonOdinProgramDecoder::DecodeHeapRecord(
	const FRedOdinBinaryValue& Record,
	const TMap<int32, FName>& SymbolsByAddress,
	const TArray<TObjectPtr<UObject>>& UnityObjects,
	UObject* ValueOuter,
	TArray<FRedUdonHeapVariable>& OutHeap) const
{
	const FRedOdinBinaryValue* Item1 = Record.FindChild(TEXT("Item1"));
	const FRedOdinBinaryValue* Item2 = Record.FindChild(TEXT("Item2"));
	if (!Item1 || !Item2)
	{
		return;
	}
	int64 Address = 0;
	if (!ReadInteger(*Item1, Address) || Address < 0 || Address > MAX_int32)
	{
		return;
	}
	const FRedOdinBinaryValue* Value = FindNamed(*Item2, TEXT("Value"));
	if (!Value)
	{
		return;
	}

	FString TypeHint;
	TSet<const FRedOdinBinaryValue*> Visited;
	CollectMetadata(*Item2, TypeHint, Visited);
	FRedUdonHeapVariable& Variable = OutHeap.AddDefaulted_GetRef();
	Variable.Address = static_cast<int32>(Address);
	Variable.Symbol = SymbolsByAddress.Contains(Variable.Address)
		? SymbolsByAddress[Variable.Address]
		: FName(*FString::Printf(TEXT("Heap_%08X"), Variable.Address));
	Variable.SerializedTypeMetadata = TypeHint;
	DecodeHeapValue(*Item2, *Value, TypeHint, UnityObjects, ValueOuter, Variable);
}

void FRedUdonOdinProgramDecoder::DecodeHeapValue(
	const FRedOdinBinaryValue& Item,
	const FRedOdinBinaryValue& InValue,
	const FString& TypeHint,
	const TArray<TObjectPtr<UObject>>& UnityObjects,
	UObject* ValueOuter,
	FRedUdonHeapVariable& OutVariable) const
{
	const FRedOdinBinaryValue* Value = Resolve(&InValue);
	if (!Value)
	{
		OutVariable.InitialValue.Type = ERedUdonValueType::Object;
		OutVariable.UdonType = TEXT("SystemObject");
		OutVariable.ValueText = TEXT("null");
		return;
	}
	auto SetType = [&OutVariable](const ERedUdonValueType Type, const TCHAR* TypeName)
	{
		OutVariable.InitialValue.Type = Type;
		OutVariable.UdonType = FName(TypeName);
	};
	auto HasType = [&TypeHint](const TCHAR* TypeName)
	{
		return TypeHint.Contains(TypeName, ESearchCase::CaseSensitive);
	};
	const FRedOdinBinaryValue* ArrayValue = FindEntry(*Value, ERedOdinBinaryEntryType::StartOfArray);
	const FRedOdinBinaryValue* PrimitiveArray = FindEntry(*Value, ERedOdinBinaryEntryType::PrimitiveArray);
	auto SetArrayText = [&OutVariable](const TCHAR* TypeName, const int32 Count)
	{
		OutVariable.ValueText = FString::Printf(TEXT("%s[%d]"), TypeName, Count);
	};
	auto ReadPrimitivePayload = [PrimitiveArray](auto& OutValues)
	{
		using ElementType = typename std::remove_reference_t<decltype(OutValues)>::ElementType;
		if (!PrimitiveArray || PrimitiveArray->PrimitiveElementSize != sizeof(ElementType) ||
			PrimitiveArray->Payload.Num() != PrimitiveArray->PrimitiveElementCount * static_cast<int32>(sizeof(ElementType)))
		{
			return false;
		}
		OutValues.SetNumUninitialized(PrimitiveArray->PrimitiveElementCount);
		if (!OutValues.IsEmpty())
		{
			FMemory::Memcpy(OutValues.GetData(), PrimitiveArray->Payload.GetData(), PrimitiveArray->Payload.Num());
		}
		return true;
	};
	auto GetArrayChildren = [this, ArrayValue]()
	{
		TArray<const FRedOdinBinaryValue*> Children;
		if (!ArrayValue) return Children;
		for (const FRedOdinBinaryValue& Child : ArrayValue->Children)
		{
			if (Child.EntryType != ERedOdinBinaryEntryType::PrimitiveArray)
			{
				Children.Add(Resolve(&Child));
			}
		}
		return Children;
	};

	if (HasType(TEXT("System.Boolean[]")))
	{
		SetType(ERedUdonValueType::BooleanArray, TEXT("SystemBooleanArray"));
		if (PrimitiveArray && PrimitiveArray->PrimitiveElementSize == 1)
		{
			OutVariable.InitialValue.Booleans.Reserve(PrimitiveArray->PrimitiveElementCount);
			for (const uint8 ItemValue : PrimitiveArray->Payload) OutVariable.InitialValue.Booleans.Add(ItemValue != 0);
		}
		else for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			OutVariable.InitialValue.Booleans.Add(Child && Child->BooleanValue);
		}
		SetArrayText(TEXT("Boolean"), OutVariable.InitialValue.Booleans.Num());
	}
	else if (HasType(TEXT("System.Int32[]")))
	{
		SetType(ERedUdonValueType::Int32Array, TEXT("SystemInt32Array"));
		if (!ReadPrimitivePayload(OutVariable.InitialValue.Int32s)) for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			int64 ItemValue = 0; if (Child && ReadInteger(*Child, ItemValue)) OutVariable.InitialValue.Int32s.Add(static_cast<int32>(ItemValue));
		}
		SetArrayText(TEXT("Int32"), OutVariable.InitialValue.Int32s.Num());
	}
	else if (HasType(TEXT("System.UInt32[]")) || HasType(TEXT("System.Byte[]")))
	{
		SetType(ERedUdonValueType::UInt32Array, HasType(TEXT("System.Byte[]")) ? TEXT("SystemByteArray") : TEXT("SystemUInt32Array"));
		if (HasType(TEXT("System.Byte[]")) && PrimitiveArray && PrimitiveArray->PrimitiveElementSize == 1)
		{
			OutVariable.InitialValue.UInt32s.Reserve(PrimitiveArray->PrimitiveElementCount);
			for (const uint8 ItemValue : PrimitiveArray->Payload) OutVariable.InitialValue.UInt32s.Add(ItemValue);
		}
		else if (!ReadPrimitivePayload(OutVariable.InitialValue.UInt32s)) for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			int64 ItemValue = 0; if (Child && ReadInteger(*Child, ItemValue)) OutVariable.InitialValue.UInt32s.Add(static_cast<uint32>(ItemValue));
		}
		SetArrayText(HasType(TEXT("System.Byte[]")) ? TEXT("Byte") : TEXT("UInt32"), OutVariable.InitialValue.UInt32s.Num());
	}
	else if (HasType(TEXT("System.Int64[]")))
	{
		SetType(ERedUdonValueType::Int64Array, TEXT("SystemInt64Array"));
		if (!ReadPrimitivePayload(OutVariable.InitialValue.Int64s)) for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			int64 ItemValue = 0; if (Child && ReadInteger(*Child, ItemValue)) OutVariable.InitialValue.Int64s.Add(ItemValue);
		}
		SetArrayText(TEXT("Int64"), OutVariable.InitialValue.Int64s.Num());
	}
	else if (HasType(TEXT("System.UInt64[]")))
	{
		SetType(ERedUdonValueType::UInt64Array, TEXT("SystemUInt64Array"));
		ReadPrimitivePayload(OutVariable.InitialValue.UInt64s);
		SetArrayText(TEXT("UInt64"), OutVariable.InitialValue.UInt64s.Num());
	}
	else if (HasType(TEXT("System.Single[]")))
	{
		SetType(ERedUdonValueType::FloatArray, TEXT("SystemSingleArray"));
		if (!ReadPrimitivePayload(OutVariable.InitialValue.Floats)) for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			double ItemValue = 0.0; if (Child && ReadNumber(*Child, ItemValue)) OutVariable.InitialValue.Floats.Add(static_cast<float>(ItemValue));
		}
		SetArrayText(TEXT("Single"), OutVariable.InitialValue.Floats.Num());
	}
	else if (HasType(TEXT("System.Double[]")))
	{
		SetType(ERedUdonValueType::DoubleArray, TEXT("SystemDoubleArray"));
		if (!ReadPrimitivePayload(OutVariable.InitialValue.Doubles)) for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			double ItemValue = 0.0; if (Child && ReadNumber(*Child, ItemValue)) OutVariable.InitialValue.Doubles.Add(ItemValue);
		}
		SetArrayText(TEXT("Double"), OutVariable.InitialValue.Doubles.Num());
	}
	else if (HasType(TEXT("System.String[]")))
	{
		SetType(ERedUdonValueType::StringArray, TEXT("SystemStringArray"));
		for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			FString ItemValue; if (Child && ReadString(*Child, ItemValue)) OutVariable.InitialValue.Strings.Add(MoveTemp(ItemValue)); else OutVariable.InitialValue.Strings.AddDefaulted();
		}
		SetArrayText(TEXT("String"), OutVariable.InitialValue.Strings.Num());
	}
	else if (HasType(TEXT("UnityEngine.Vector2[]")))
	{
		SetType(ERedUdonValueType::Vector2Array, TEXT("UnityEngineVector2Array"));
		for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			float X = 0.0f, Y = 0.0f; if (Child) { ReadFloatMember(*Child, TEXT("x"), X); ReadFloatMember(*Child, TEXT("y"), Y); }
			OutVariable.InitialValue.Vector2s.Emplace(X, Y);
		}
		SetArrayText(TEXT("Vector2"), OutVariable.InitialValue.Vector2s.Num());
	}
	else if (HasType(TEXT("UnityEngine.Vector3[]")))
	{
		SetType(ERedUdonValueType::Vector3Array, TEXT("UnityEngineVector3Array"));
		for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			float X = 0.0f, Y = 0.0f, Z = 0.0f; if (Child) { ReadFloatMember(*Child, TEXT("x"), X); ReadFloatMember(*Child, TEXT("y"), Y); ReadFloatMember(*Child, TEXT("z"), Z); }
			OutVariable.InitialValue.Vector3s.Emplace(X, Y, Z);
		}
		SetArrayText(TEXT("Vector3"), OutVariable.InitialValue.Vector3s.Num());
	}
	else if (HasType(TEXT("UnityEngine.Vector4[]")))
	{
		SetType(ERedUdonValueType::Vector4Array, TEXT("UnityEngineVector4Array"));
		for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			float X = 0.0f, Y = 0.0f, Z = 0.0f, W = 0.0f; if (Child) { ReadFloatMember(*Child, TEXT("x"), X); ReadFloatMember(*Child, TEXT("y"), Y); ReadFloatMember(*Child, TEXT("z"), Z); ReadFloatMember(*Child, TEXT("w"), W); }
			OutVariable.InitialValue.Vector4s.Emplace(X, Y, Z, W);
		}
		SetArrayText(TEXT("Vector4"), OutVariable.InitialValue.Vector4s.Num());
	}
	else if (HasType(TEXT("UnityEngine.Vector2Int[]")))
	{
		SetType(ERedUdonValueType::Vector2IntArray, TEXT("UnityEngineVector2IntArray"));
		for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			int64 X = 0, Y = 0; if (Child) { if (const FRedOdinBinaryValue* Member = FindNamed(*Child, TEXT("m_X"))) ReadInteger(*Member, X); if (const FRedOdinBinaryValue* Member = FindNamed(*Child, TEXT("m_Y"))) ReadInteger(*Member, Y); }
			OutVariable.InitialValue.Vector2Ints.Emplace(static_cast<int32>(X), static_cast<int32>(Y));
		}
		SetArrayText(TEXT("Vector2Int"), OutVariable.InitialValue.Vector2Ints.Num());
	}
	else if (HasType(TEXT("UnityEngine.Quaternion[]")))
	{
		SetType(ERedUdonValueType::QuaternionArray, TEXT("UnityEngineQuaternionArray"));
		for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			float X = 0.0f, Y = 0.0f, Z = 0.0f, W = 1.0f; if (Child) { ReadFloatMember(*Child, TEXT("x"), X); ReadFloatMember(*Child, TEXT("y"), Y); ReadFloatMember(*Child, TEXT("z"), Z); ReadFloatMember(*Child, TEXT("w"), W); }
			OutVariable.InitialValue.Quaternions.Emplace(X, Y, Z, W);
		}
		SetArrayText(TEXT("Quaternion"), OutVariable.InitialValue.Quaternions.Num());
	}
	else if (HasType(TEXT("UnityEngine.Color[]")))
	{
		SetType(ERedUdonValueType::ColorArray, TEXT("UnityEngineColorArray"));
		for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			float R = 0.0f, G = 0.0f, B = 0.0f, A = 1.0f; if (Child) { ReadFloatMember(*Child, TEXT("r"), R); ReadFloatMember(*Child, TEXT("g"), G); ReadFloatMember(*Child, TEXT("b"), B); ReadFloatMember(*Child, TEXT("a"), A); }
			OutVariable.InitialValue.Colors.Emplace(R, G, B, A);
		}
		SetArrayText(TEXT("Color"), OutVariable.InitialValue.Colors.Num());
	}
	else if (HasType(TEXT("UnityEngine.Matrix4x4[]")))
	{
		SetType(ERedUdonValueType::Matrix4x4Array, TEXT("UnityEngineMatrix4x4Array"));
		for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			FMatrix Matrix = FMatrix::Identity;
			if (Child) for (int32 Row = 0; Row < 4; ++Row) for (int32 Column = 0; Column < 4; ++Column)
			{
				float Component = 0.0f; ReadFloatMember(*Child, *FString::Printf(TEXT("m%d%d"), Row, Column), Component); Matrix.M[Row][Column] = Component;
			}
			OutVariable.InitialValue.Matrices.Add(Matrix);
		}
		SetArrayText(TEXT("Matrix4x4"), OutVariable.InitialValue.Matrices.Num());
	}
	else if (TypeHint.Contains(TEXT("[]"), ESearchCase::CaseSensitive))
	{
		SetType(ERedUdonValueType::ObjectArray, TEXT("SystemObjectArray"));
		for (const FRedOdinBinaryValue* Child : GetArrayChildren())
		{
			UObject* Object = nullptr;
			URedUdonBoxedValue* BoxedValue = nullptr;
			if (Child)
			{
				TSet<const FRedOdinBinaryValue*> VisitedObjects;
				const int32 ExternalIndex = FindExternalObjectIndex(*Child, VisitedObjects);
				if (UnityObjects.IsValidIndex(ExternalIndex)) Object = UnityObjects[ExternalIndex];
				else if (!Child->IsNull())
				{
					FString ChildMetadata;
					TSet<const FRedOdinBinaryValue*> VisitedMetadata;
					CollectMetadata(*Child, ChildMetadata, VisitedMetadata);
					FRedUdonHeapVariable ChildVariable;
					DecodeHeapValue(*Child, *Child, ChildMetadata, UnityObjects, ValueOuter, ChildVariable);
					if (ChildVariable.InitialValue.Type == ERedUdonValueType::Object && ChildVariable.InitialValue.Object)
					{
						Object = ChildVariable.InitialValue.Object;
					}
					else
					{
						BoxedValue = NewObject<URedUdonBoxedValue>(ValueOuter ? ValueOuter : GetTransientPackage());
						BoxedValue->Value = MoveTemp(ChildVariable.InitialValue);
					}
				}
			}
			OutVariable.InitialValue.Objects.Add(Object);
			OutVariable.InitialValue.BoxedValues.Add(BoxedValue);
		}
		SetArrayText(TEXT("Object"), OutVariable.InitialValue.Objects.Num());
	}
	else if (HasType(TEXT("System.Type")))
	{
		SetType(ERedUdonValueType::Object, TEXT("SystemType"));
		URedUdonSystemType* RuntimeType = NewObject<URedUdonSystemType>(ValueOuter ? ValueOuter : GetTransientPackage());
		TArray<FString> MetadataLines;
		TypeHint.ParseIntoArrayLines(MetadataLines, true);
		for (const FString& Line : MetadataLines)
		{
			if (!Line.Contains(TEXT("StrongBox")) && !Line.StartsWith(TEXT("System.RuntimeType")) && !Line.StartsWith(TEXT("System.Type")))
			{
				RuntimeType->TypeName = Line;
			}
		}
		RuntimeType->ValueType = ERedUdonValueType::Object;
		if (RuntimeType->TypeName.StartsWith(TEXT("System.Boolean"))) RuntimeType->ValueType = ERedUdonValueType::Boolean;
		else if (RuntimeType->TypeName.StartsWith(TEXT("System.Int32")) || RuntimeType->TypeName.StartsWith(TEXT("System.Int16")) || RuntimeType->TypeName.StartsWith(TEXT("System.SByte"))) RuntimeType->ValueType = ERedUdonValueType::Int32;
		else if (RuntimeType->TypeName.StartsWith(TEXT("System.UInt32")) || RuntimeType->TypeName.StartsWith(TEXT("System.UInt16")) || RuntimeType->TypeName.StartsWith(TEXT("System.Byte"))) RuntimeType->ValueType = ERedUdonValueType::UInt32;
		else if (RuntimeType->TypeName.StartsWith(TEXT("System.Int64"))) RuntimeType->ValueType = ERedUdonValueType::Int64;
		else if (RuntimeType->TypeName.StartsWith(TEXT("System.UInt64"))) RuntimeType->ValueType = ERedUdonValueType::UInt64;
		else if (RuntimeType->TypeName.StartsWith(TEXT("System.Single"))) RuntimeType->ValueType = ERedUdonValueType::Float;
		else if (RuntimeType->TypeName.StartsWith(TEXT("System.Double"))) RuntimeType->ValueType = ERedUdonValueType::Double;
		else if (RuntimeType->TypeName.StartsWith(TEXT("System.String"))) RuntimeType->ValueType = ERedUdonValueType::String;
		else if (RuntimeType->TypeName.StartsWith(TEXT("UnityEngine.Vector2,"))) RuntimeType->ValueType = ERedUdonValueType::Vector2;
		else if (RuntimeType->TypeName.StartsWith(TEXT("UnityEngine.Vector3"))) RuntimeType->ValueType = ERedUdonValueType::Vector3;
		else if (RuntimeType->TypeName.StartsWith(TEXT("UnityEngine.Vector4"))) RuntimeType->ValueType = ERedUdonValueType::Vector4;
		else if (RuntimeType->TypeName.StartsWith(TEXT("UnityEngine.Vector2Int"))) RuntimeType->ValueType = ERedUdonValueType::Vector2Int;
		else if (RuntimeType->TypeName.StartsWith(TEXT("UnityEngine.Quaternion"))) RuntimeType->ValueType = ERedUdonValueType::Quaternion;
		else if (RuntimeType->TypeName.StartsWith(TEXT("UnityEngine.Color"))) RuntimeType->ValueType = ERedUdonValueType::Color;
		else if (RuntimeType->TypeName.StartsWith(TEXT("UnityEngine.Matrix4x4"))) RuntimeType->ValueType = ERedUdonValueType::Matrix4x4;
		OutVariable.InitialValue.ObjectStorage = ERedUdonObjectStorage::InlineObject;
		OutVariable.InitialValue.InlineObject = RuntimeType;
		OutVariable.InitialValue.Object = RuntimeType;
		OutVariable.ValueText = RuntimeType->TypeName.IsEmpty() ? TEXT("System.Type") : RuntimeType->TypeName;
	}
	else if (HasType(TEXT("VRC.SDK3.Data.DataDictionary")) || HasType(TEXT("VRC.SDK3.Data.DataList")) || HasType(TEXT("VRC.SDK3.Data.DataToken")))
	{
		SetType(ERedUdonValueType::Object,
			HasType(TEXT("DataDictionary")) ? TEXT("VRCSDK3DataDataDictionary") :
			HasType(TEXT("DataList")) ? TEXT("VRCSDK3DataDataList") : TEXT("VRCSDK3DataDataToken"));
		OutVariable.InitialValue.ObjectStorage = ERedUdonObjectStorage::InlineObject;
		if (HasType(TEXT("DataDictionary")))
			OutVariable.InitialValue.InlineObject = NewObject<URedUdonDataDictionary>(ValueOuter ? ValueOuter : GetTransientPackage());
		else if (HasType(TEXT("DataList")))
			OutVariable.InitialValue.InlineObject = NewObject<URedUdonDataList>(ValueOuter ? ValueOuter : GetTransientPackage());
		else
			OutVariable.InitialValue.InlineObject = NewObject<URedUdonDataToken>(ValueOuter ? ValueOuter : GetTransientPackage());
		OutVariable.InitialValue.Object = OutVariable.InitialValue.InlineObject;
		OutVariable.ValueText = HasType(TEXT("DataDictionary")) ? TEXT("DataDictionary (empty)") : HasType(TEXT("DataList")) ? TEXT("DataList (empty)") : TEXT("DataToken.Null");
	}
	else if (HasType(TEXT("VRC.Udon.Common.UdonGameObjectComponentHeapReference")))
	{
		SetType(ERedUdonValueType::Object, TEXT("VRCUdonCommonUdonGameObjectComponentHeapReference"));
		OutVariable.HeapReferenceType = HasType(TEXT("UnityEngine.GameObject")) ? ERedUdonHeapReferenceType::GameObject :
			HasType(TEXT("UnityEngine.Transform")) ? ERedUdonHeapReferenceType::Transform : ERedUdonHeapReferenceType::UdonBehaviour;
		OutVariable.ValueText = OutVariable.HeapReferenceType == ERedUdonHeapReferenceType::GameObject ? TEXT("self GameObject") :
			OutVariable.HeapReferenceType == ERedUdonHeapReferenceType::Transform ? TEXT("self Transform") : TEXT("self UdonBehaviour");
	}
	else if (HasType(TEXT("VRC.SDKBase.VRCUrl")))
	{
		SetType(ERedUdonValueType::Object, TEXT("VRCSDKBaseVRCUrl"));
		URedUdonUrl* Url = NewObject<URedUdonUrl>(ValueOuter ? ValueOuter : GetTransientPackage());
		FString UrlString;
		ReadString(*Value, UrlString);
		Url->Url = UrlString;
		OutVariable.InitialValue.ObjectStorage = ERedUdonObjectStorage::InlineObject;
		OutVariable.InitialValue.InlineObject = Url;
		OutVariable.InitialValue.Object = Url;
		OutVariable.ValueText = Url->Url.IsEmpty() ? TEXT("VRCUrl.Empty") : Url->Url;
	}
	else if (Value->EntryType == ERedOdinBinaryEntryType::NamedString || Value->EntryType == ERedOdinBinaryEntryType::UnnamedString || HasType(TEXT("System.String")))
	{
		SetType(ERedUdonValueType::String, TEXT("SystemString"));
		ReadString(*Value, OutVariable.InitialValue.String);
		OutVariable.ValueText = FString::Printf(TEXT("\"%s\""), *OutVariable.InitialValue.String);
	}
	else if (Value->EntryType == ERedOdinBinaryEntryType::NamedBoolean || Value->EntryType == ERedOdinBinaryEntryType::UnnamedBoolean || HasType(TEXT("System.Boolean")))
	{
		SetType(ERedUdonValueType::Boolean, TEXT("SystemBoolean"));
		OutVariable.InitialValue.Boolean = Value->BooleanValue;
		OutVariable.ValueText = Value->BooleanValue ? TEXT("true") : TEXT("false");
	}
	else if (HasType(TEXT("System.UInt64")) || Value->EntryType == ERedOdinBinaryEntryType::NamedULong || Value->EntryType == ERedOdinBinaryEntryType::UnnamedULong)
	{
		SetType(ERedUdonValueType::UInt64, TEXT("SystemUInt64"));
		OutVariable.InitialValue.UInt64 = Value->UnsignedValue;
		OutVariable.ValueText = FString::Printf(TEXT("%llu"), Value->UnsignedValue);
	}
	else if (HasType(TEXT("System.Int64")) || Value->EntryType == ERedOdinBinaryEntryType::NamedLong || Value->EntryType == ERedOdinBinaryEntryType::UnnamedLong)
	{
		SetType(ERedUdonValueType::Int64, TEXT("SystemInt64"));
		OutVariable.InitialValue.Int64 = Value->SignedValue;
		OutVariable.ValueText = FString::Printf(TEXT("%lld"), Value->SignedValue);
	}
	else if (HasType(TEXT("System.UInt32")) || HasType(TEXT("System.UInt16")) || HasType(TEXT("System.Byte")) ||
		Value->EntryType == ERedOdinBinaryEntryType::NamedUInt || Value->EntryType == ERedOdinBinaryEntryType::UnnamedUInt ||
		Value->EntryType == ERedOdinBinaryEntryType::NamedUShort || Value->EntryType == ERedOdinBinaryEntryType::UnnamedUShort ||
		Value->EntryType == ERedOdinBinaryEntryType::NamedByte || Value->EntryType == ERedOdinBinaryEntryType::UnnamedByte)
	{
		SetType(ERedUdonValueType::UInt32, HasType(TEXT("UInt16")) ? TEXT("SystemUInt16") : HasType(TEXT("Byte")) ? TEXT("SystemByte") : TEXT("SystemUInt32"));
		OutVariable.InitialValue.UInt32 = static_cast<uint32>(Value->UnsignedValue);
		OutVariable.ValueText = FString::Printf(TEXT("%u"), OutVariable.InitialValue.UInt32);
	}
	else if (HasType(TEXT("System.Int32")) || HasType(TEXT("System.Int16")) || Value->EntryType == ERedOdinBinaryEntryType::NamedInt || Value->EntryType == ERedOdinBinaryEntryType::UnnamedInt ||
		Value->EntryType == ERedOdinBinaryEntryType::NamedShort || Value->EntryType == ERedOdinBinaryEntryType::UnnamedShort ||
		Value->EntryType == ERedOdinBinaryEntryType::NamedSByte || Value->EntryType == ERedOdinBinaryEntryType::UnnamedSByte)
	{
		SetType(ERedUdonValueType::Int32, HasType(TEXT("Int16")) ? TEXT("SystemInt16") : TEXT("SystemInt32"));
		OutVariable.InitialValue.Int32 = static_cast<int32>(Value->SignedValue);
		OutVariable.ValueText = FString::FromInt(OutVariable.InitialValue.Int32);
	}
	else if (HasType(TEXT("System.Single")) || Value->EntryType == ERedOdinBinaryEntryType::NamedFloat || Value->EntryType == ERedOdinBinaryEntryType::UnnamedFloat)
	{
		SetType(ERedUdonValueType::Float, TEXT("SystemSingle"));
		OutVariable.InitialValue.Float = static_cast<float>(Value->FloatingValue);
		OutVariable.ValueText = FString::SanitizeFloat(OutVariable.InitialValue.Float);
	}
	else if (HasType(TEXT("System.Double")) || Value->EntryType == ERedOdinBinaryEntryType::NamedDouble || Value->EntryType == ERedOdinBinaryEntryType::UnnamedDouble)
	{
		SetType(ERedUdonValueType::Double, TEXT("SystemDouble"));
		OutVariable.InitialValue.Double = Value->FloatingValue;
		OutVariable.ValueText = FString::SanitizeFloat(Value->FloatingValue);
	}
	else if (HasType(TEXT("System.DateTime")) || HasType(TEXT("System.TimeSpan")))
	{
		int64 Ticks = 0;
		ReadInteger(*Value, Ticks);
		SetType(ERedUdonValueType::Int64, HasType(TEXT("System.DateTime")) ? TEXT("SystemDateTime") : TEXT("SystemTimeSpan"));
		OutVariable.InitialValue.Int64 = Ticks;
		OutVariable.ValueText = FString::Printf(TEXT("%lld ticks"), Ticks);
	}
	else if (HasType(TEXT("UnityEngine.LayerMask")))
	{
		int64 Mask = 0;
		if (const FRedOdinBinaryValue* MaskValue = FindNamed(*Value, TEXT("m_Mask"))) ReadInteger(*MaskValue, Mask);
		SetType(ERedUdonValueType::Int32, TEXT("UnityEngineLayerMask"));
		OutVariable.InitialValue.Int32 = static_cast<int32>(Mask);
		OutVariable.ValueText = FString::Printf(TEXT("0x%08X"), OutVariable.InitialValue.Int32);
	}
	else if (HasType(TEXT("UnityEngine.Vector2Int")))
	{
		int64 X = 0, Y = 0;
		if (const FRedOdinBinaryValue* Member = FindNamed(*Value, TEXT("m_X"))) ReadInteger(*Member, X);
		if (const FRedOdinBinaryValue* Member = FindNamed(*Value, TEXT("m_Y"))) ReadInteger(*Member, Y);
		SetType(ERedUdonValueType::Vector2Int, TEXT("UnityEngineVector2Int"));
		OutVariable.InitialValue.Vector2Int = FIntPoint(static_cast<int32>(X), static_cast<int32>(Y));
		OutVariable.ValueText = OutVariable.InitialValue.Vector2Int.ToString();
	}
	else if (HasType(TEXT("UnityEngine.Vector2")))
	{
		float X = 0.0f, Y = 0.0f;
		ReadFloatMember(*Value, TEXT("x"), X); ReadFloatMember(*Value, TEXT("y"), Y);
		SetType(ERedUdonValueType::Vector2, TEXT("UnityEngineVector2"));
		OutVariable.InitialValue.Vector2 = FVector2D(X, Y);
		OutVariable.ValueText = OutVariable.InitialValue.Vector2.ToString();
	}
	else if (HasType(TEXT("UnityEngine.Vector3")))
	{
		SetType(ERedUdonValueType::Vector3, TEXT("UnityEngineVector3"));
		float X = 0.0f, Y = 0.0f, Z = 0.0f;
		ReadFloatMember(*Value, TEXT("x"), X); ReadFloatMember(*Value, TEXT("y"), Y); ReadFloatMember(*Value, TEXT("z"), Z);
		OutVariable.InitialValue.Vector3 = FVector(X, Y, Z);
		OutVariable.ValueText = OutVariable.InitialValue.Vector3.ToString();
	}
	else if (HasType(TEXT("UnityEngine.Vector4")))
	{
		float X = 0.0f, Y = 0.0f, Z = 0.0f, W = 0.0f;
		ReadFloatMember(*Value, TEXT("x"), X); ReadFloatMember(*Value, TEXT("y"), Y);
		ReadFloatMember(*Value, TEXT("z"), Z); ReadFloatMember(*Value, TEXT("w"), W);
		SetType(ERedUdonValueType::Vector4, TEXT("UnityEngineVector4"));
		OutVariable.InitialValue.Vector4 = FVector4(X, Y, Z, W);
		OutVariable.ValueText = OutVariable.InitialValue.Vector4.ToString();
	}
	else if (HasType(TEXT("UnityEngine.Quaternion")) || HasType(TEXT("UnityEngine.Color")))
	{
		float X = 0.0f, Y = 0.0f, Z = 0.0f, W = 0.0f;
		ReadFloatMember(*Value, TEXT("x"), X); ReadFloatMember(*Value, TEXT("r"), X);
		ReadFloatMember(*Value, TEXT("y"), Y); ReadFloatMember(*Value, TEXT("g"), Y);
		ReadFloatMember(*Value, TEXT("z"), Z); ReadFloatMember(*Value, TEXT("b"), Z);
		ReadFloatMember(*Value, TEXT("w"), W); ReadFloatMember(*Value, TEXT("a"), W);
		if (HasType(TEXT("Quaternion")))
		{
			SetType(ERedUdonValueType::Quaternion, TEXT("UnityEngineQuaternion"));
			OutVariable.InitialValue.Quaternion = FQuat(X, Y, Z, W);
			OutVariable.ValueText = OutVariable.InitialValue.Quaternion.ToString();
		}
		else
		{
			SetType(ERedUdonValueType::Color, TEXT("UnityEngineColor"));
			OutVariable.InitialValue.Color = FLinearColor(X, Y, Z, W);
			OutVariable.ValueText = OutVariable.InitialValue.Color.ToString();
		}
	}
	else if (HasType(TEXT("UnityEngine.Matrix4x4")))
	{
		SetType(ERedUdonValueType::Matrix4x4, TEXT("UnityEngineMatrix4x4"));
		for (int32 Row = 0; Row < 4; ++Row) for (int32 Column = 0; Column < 4; ++Column)
		{
			float Component = 0.0f;
			ReadFloatMember(*Value, *FString::Printf(TEXT("m%d%d"), Row, Column), Component);
			OutVariable.InitialValue.Matrix4x4.M[Row][Column] = Component;
		}
		OutVariable.ValueText = OutVariable.InitialValue.Matrix4x4.ToString();
	}
	else if (HasType(TEXT("UnityEngine.Rect,")))
	{
		float X = 0.0f, Y = 0.0f, Width = 0.0f, Height = 0.0f;
		ReadFloatMember(*Value, TEXT("m_XMin"), X); ReadFloatMember(*Value, TEXT("m_YMin"), Y);
		ReadFloatMember(*Value, TEXT("m_Width"), Width); ReadFloatMember(*Value, TEXT("m_Height"), Height);
		SetType(ERedUdonValueType::Rect, TEXT("UnityEngineRect"));
		OutVariable.InitialValue.Rect = FVector4(X, Y, Width, Height);
		OutVariable.ValueText = FString::Printf(TEXT("X=%g Y=%g W=%g H=%g"), X, Y, Width, Height);
	}
	else if (HasType(TEXT("UnityEngine.Bounds,")))
	{
		FVector Center = FVector::ZeroVector, Extents = FVector::ZeroVector;
		if (const FRedOdinBinaryValue* CenterValue = FindNamed(*Value, TEXT("m_Center")))
		{
			float X = 0.0f, Y = 0.0f, Z = 0.0f; ReadFloatMember(*CenterValue, TEXT("x"), X); ReadFloatMember(*CenterValue, TEXT("y"), Y); ReadFloatMember(*CenterValue, TEXT("z"), Z); Center = FVector(X, Y, Z);
		}
		if (const FRedOdinBinaryValue* ExtentsValue = FindNamed(*Value, TEXT("m_Extents")))
		{
			float X = 0.0f, Y = 0.0f, Z = 0.0f; ReadFloatMember(*ExtentsValue, TEXT("x"), X); ReadFloatMember(*ExtentsValue, TEXT("y"), Y); ReadFloatMember(*ExtentsValue, TEXT("z"), Z); Extents = FVector(X, Y, Z);
		}
		SetType(ERedUdonValueType::Bounds, TEXT("UnityEngineBounds"));
		OutVariable.InitialValue.Bounds = FBox(Center - Extents, Center + Extents);
		OutVariable.ValueText = FString::Printf(TEXT("Center=%s Extents=%s"), *Center.ToString(), *Extents.ToString());
	}
	else if (HasType(TEXT("VRC.SDKBase.VRCPlayerApi+TrackingData,")))
	{
		SetType(ERedUdonValueType::Object, TEXT("VRCSDKBaseVRCPlayerApiTrackingData"));
		URedUdonTrackingData* TrackingData = NewObject<URedUdonTrackingData>(ValueOuter ? ValueOuter : GetTransientPackage());
		if (const FRedOdinBinaryValue* Position = FindNamed(*Value, TEXT("position")))
		{
			float X = 0.0f, Y = 0.0f, Z = 0.0f; ReadFloatMember(*Position, TEXT("x"), X); ReadFloatMember(*Position, TEXT("y"), Y); ReadFloatMember(*Position, TEXT("z"), Z); TrackingData->Position = FVector(X, Y, Z);
		}
		if (const FRedOdinBinaryValue* Rotation = FindNamed(*Value, TEXT("rotation")))
		{
			float X = 0.0f, Y = 0.0f, Z = 0.0f, W = 1.0f; ReadFloatMember(*Rotation, TEXT("x"), X); ReadFloatMember(*Rotation, TEXT("y"), Y); ReadFloatMember(*Rotation, TEXT("z"), Z); ReadFloatMember(*Rotation, TEXT("w"), W); TrackingData->Rotation = FQuat(X, Y, Z, W);
		}
		OutVariable.InitialValue.ObjectStorage = ERedUdonObjectStorage::InlineObject;
		OutVariable.InitialValue.InlineObject = TrackingData;
		OutVariable.InitialValue.Object = TrackingData;
		OutVariable.ValueText = TEXT("TrackingData");
	}
	else if (int64 NumericValue = 0;
		Value->Children.Num() <= 1 && ReadInteger(*Value, NumericValue) && NumericValue >= MIN_int32 && NumericValue <= MAX_int32)
	{
		// Odin may encode an integer-backed enum directly as any signed/unsigned
		// integral primitive, or wrap that primitive in a single value node.
		SetType(ERedUdonValueType::Int32, TEXT("SystemInt32"));
		OutVariable.InitialValue.Int32 = static_cast<int32>(NumericValue);
		OutVariable.ValueText = FString::FromInt(OutVariable.InitialValue.Int32);
	}
	else if (const FRedOdinBinaryValue* EnumValue = FindNamed(*Value, TEXT("value__")))
	{
		int64 EnumNumericValue = 0;
		if (ReadInteger(*EnumValue, EnumNumericValue) && EnumNumericValue >= MIN_int32 && EnumNumericValue <= MAX_int32)
		{
			// Udon stores enum heap values as their Int32 backing value. Keeping the
			// enum object here prevents EXTERN parameter marshalling from seeing it.
			SetType(ERedUdonValueType::Int32, TEXT("SystemInt32"));
			OutVariable.InitialValue.Int32 = static_cast<int32>(EnumNumericValue);
			OutVariable.ValueText = FString::FromInt(OutVariable.InitialValue.Int32);
		}
		else
		{
			SetType(ERedUdonValueType::Object, TEXT("SystemObject"));
			OutVariable.ValueText = TEXT("<invalid enum>");
		}
	}
	else if (Value->IsNode())
	{
		SetType(ERedUdonValueType::Object, TEXT("SystemObject"));
		URedUdonStructuredValue* StructuredValue = NewObject<URedUdonStructuredValue>(ValueOuter ? ValueOuter : GetTransientPackage());
		StructuredValue->TypeName = Value->TypeName;
		for (const FRedOdinBinaryValue& Child : Value->Children)
		{
			const FRedOdinBinaryValue* ResolvedChild = Resolve(&Child);
			if (!ResolvedChild || Child.Name.IsEmpty()) continue;
			FString ChildMetadata;
			TSet<const FRedOdinBinaryValue*> VisitedMetadata;
			CollectMetadata(Child, ChildMetadata, VisitedMetadata);
			FRedUdonHeapVariable ChildVariable;
			DecodeHeapValue(Child, *ResolvedChild, ChildMetadata, UnityObjects, ValueOuter, ChildVariable);
			URedUdonBoxedValue* BoxedField = NewObject<URedUdonBoxedValue>(StructuredValue);
			BoxedField->Value = MoveTemp(ChildVariable.InitialValue);
			StructuredValue->Fields.Add(Child.Name, BoxedField);
		}
		OutVariable.InitialValue.ObjectStorage = ERedUdonObjectStorage::InlineObject;
		OutVariable.InitialValue.InlineObject = StructuredValue;
		OutVariable.InitialValue.Object = StructuredValue;
		OutVariable.ValueText = StructuredValue->TypeName.IsEmpty() ? TEXT("<structured value>") : StructuredValue->TypeName;
	}
	else
	{
		SetType(ERedUdonValueType::Object, TEXT("SystemObject"));
		TSet<const FRedOdinBinaryValue*> Visited;
		const int32 ExternalIndex = FindExternalObjectIndex(*Value, Visited);
		if (UnityObjects.IsValidIndex(ExternalIndex))
		{
			OutVariable.InitialValue.Object = UnityObjects[ExternalIndex];
			OutVariable.ValueText = GetNameSafe(OutVariable.InitialValue.Object);
		}
		else
		{
			OutVariable.ValueText = Value->IsNull() ? TEXT("null") : TEXT("<serialized object>");
		}
	}
}

const FRedOdinBinaryValue* FRedUdonOdinProgramDecoder::FindNamed(const TCHAR* Name) const
{
	for (const FRedOdinBinaryValue& Root : Roots)
	{
		if (Root.Name.Equals(Name, ESearchCase::CaseSensitive)) return &Root;
		if (const FRedOdinBinaryValue* Value = FindNamed(Root, Name)) return Value;
	}
	return nullptr;
}

const FRedOdinBinaryValue* FRedUdonOdinProgramDecoder::FindNamed(const FRedOdinBinaryValue& Parent, const TCHAR* Name) const
{
	for (const FRedOdinBinaryValue& Child : Parent.Children)
	{
		if (Child.Name.Equals(Name, ESearchCase::CaseSensitive)) return &Child;
		if (const FRedOdinBinaryValue* Value = FindNamed(Child, Name)) return Value;
	}
	return nullptr;
}

const FRedOdinBinaryValue* FRedUdonOdinProgramDecoder::FindEntry(const FRedOdinBinaryValue& Parent, const ERedOdinBinaryEntryType EntryType) const
{
	if (Parent.EntryType == EntryType) return &Parent;
	for (const FRedOdinBinaryValue& Child : Parent.Children)
	{
		if (const FRedOdinBinaryValue* Value = FindEntry(Child, EntryType)) return Value;
	}
	return nullptr;
}

const FRedOdinBinaryValue* FRedUdonOdinProgramDecoder::Resolve(const FRedOdinBinaryValue* Value) const
{
	TSet<int32> Visited;
	while (Value && (Value->EntryType == ERedOdinBinaryEntryType::NamedInternalReference || Value->EntryType == ERedOdinBinaryEntryType::UnnamedInternalReference))
	{
		if (Visited.Contains(Value->ReferenceId)) return nullptr;
		Visited.Add(Value->ReferenceId);
		const FRedOdinBinaryValue* const* Referenced = Reader.GetReferences().Find(Value->ReferenceId);
		Value = Referenced ? *Referenced : nullptr;
	}
	return Value;
}

bool FRedUdonOdinProgramDecoder::ReadInteger(const FRedOdinBinaryValue& InValue, int64& OutValue) const
{
	const FRedOdinBinaryValue* Value = Resolve(&InValue);
	if (!Value) return false;
	switch (Value->EntryType)
	{
	case ERedOdinBinaryEntryType::NamedSByte: case ERedOdinBinaryEntryType::UnnamedSByte:
	case ERedOdinBinaryEntryType::NamedShort: case ERedOdinBinaryEntryType::UnnamedShort:
	case ERedOdinBinaryEntryType::NamedInt: case ERedOdinBinaryEntryType::UnnamedInt:
	case ERedOdinBinaryEntryType::NamedLong: case ERedOdinBinaryEntryType::UnnamedLong:
		OutValue = Value->SignedValue; return true;
	case ERedOdinBinaryEntryType::NamedByte: case ERedOdinBinaryEntryType::UnnamedByte:
	case ERedOdinBinaryEntryType::NamedUShort: case ERedOdinBinaryEntryType::UnnamedUShort:
	case ERedOdinBinaryEntryType::NamedUInt: case ERedOdinBinaryEntryType::UnnamedUInt:
	case ERedOdinBinaryEntryType::NamedULong: case ERedOdinBinaryEntryType::UnnamedULong:
		if (Value->UnsignedValue > MAX_int64) return false;
		OutValue = static_cast<int64>(Value->UnsignedValue); return true;
	default:
		for (const FRedOdinBinaryValue& Child : Value->Children)
			if (ReadInteger(Child, OutValue)) return true;
		return false;
	}
}

bool FRedUdonOdinProgramDecoder::ReadNumber(const FRedOdinBinaryValue& InValue, double& OutValue) const
{
	const FRedOdinBinaryValue* Value = Resolve(&InValue);
	if (!Value) return false;
	switch (Value->EntryType)
	{
	case ERedOdinBinaryEntryType::NamedFloat: case ERedOdinBinaryEntryType::UnnamedFloat:
	case ERedOdinBinaryEntryType::NamedDouble: case ERedOdinBinaryEntryType::UnnamedDouble:
		OutValue = Value->FloatingValue; return true;
	default:
		int64 Integer = 0;
		if (ReadInteger(*Value, Integer)) { OutValue = static_cast<double>(Integer); return true; }
		return false;
	}
}

bool FRedUdonOdinProgramDecoder::ReadString(const FRedOdinBinaryValue& InValue, FString& OutValue) const
{
	const FRedOdinBinaryValue* Value = Resolve(&InValue);
	if (!Value) return false;
	if (Value->EntryType == ERedOdinBinaryEntryType::NamedString || Value->EntryType == ERedOdinBinaryEntryType::UnnamedString ||
		Value->EntryType == ERedOdinBinaryEntryType::NamedExternalReferenceByString || Value->EntryType == ERedOdinBinaryEntryType::UnnamedExternalReferenceByString)
	{
		OutValue = Value->StringValue;
		return true;
	}
	for (const FRedOdinBinaryValue& Child : Value->Children)
		if (ReadString(Child, OutValue)) return true;
	return false;
}

bool FRedUdonOdinProgramDecoder::ReadFloatMember(const FRedOdinBinaryValue& Value, const TCHAR* Name, float& OutValue) const
{
	const FRedOdinBinaryValue* Member = Value.FindChild(Name);
	if (!Member) Member = FindNamed(Value, Name);
	if (!Member) return false;
	Member = Resolve(Member);
	if (!Member) return false;
	OutValue = static_cast<float>(Member->FloatingValue);
	return Member->EntryType == ERedOdinBinaryEntryType::NamedFloat || Member->EntryType == ERedOdinBinaryEntryType::UnnamedFloat ||
		Member->EntryType == ERedOdinBinaryEntryType::NamedDouble || Member->EntryType == ERedOdinBinaryEntryType::UnnamedDouble;
}

void FRedUdonOdinProgramDecoder::CollectMetadata(
	const FRedOdinBinaryValue& InValue,
	FString& OutMetadata,
	TSet<const FRedOdinBinaryValue*>& Visited) const
{
	const FRedOdinBinaryValue* Value = Resolve(&InValue);
	if (!Value || Visited.Contains(Value)) return;
	Visited.Add(Value);
	if (!Value->TypeName.IsEmpty()) OutMetadata += TEXT("\n") + Value->TypeName;
	if (!Value->StringValue.IsEmpty() && !Value->Name.Equals(TEXT("Value"), ESearchCase::CaseSensitive))
		OutMetadata += TEXT("\n") + Value->StringValue;
	for (const FRedOdinBinaryValue& Child : Value->Children)
	{
		CollectMetadata(Child, OutMetadata, Visited);
	}
}

void FRedUdonOdinProgramDecoder::CollectPairs(
	const FRedOdinBinaryValue& Value,
	TArray<const FRedOdinBinaryValue*>& OutPairs) const
{
	if (Value.FindChild(TEXT("Item1")) && Value.FindChild(TEXT("Item2")))
	{
		OutPairs.Add(&Value);
		return;
	}
	for (const FRedOdinBinaryValue& Child : Value.Children) CollectPairs(Child, OutPairs);
}

int32 FRedUdonOdinProgramDecoder::FindExternalObjectIndex(
	const FRedOdinBinaryValue& InValue,
	TSet<const FRedOdinBinaryValue*>& Visited) const
{
	const FRedOdinBinaryValue* Value = Resolve(&InValue);
	if (!Value || Visited.Contains(Value)) return INDEX_NONE;
	Visited.Add(Value);
	if (Value->EntryType == ERedOdinBinaryEntryType::NamedExternalReferenceByIndex || Value->EntryType == ERedOdinBinaryEntryType::UnnamedExternalReferenceByIndex)
		return Value->ReferenceId;
	for (const FRedOdinBinaryValue& Child : Value->Children)
	{
		const int32 Index = FindExternalObjectIndex(Child, Visited);
		if (Index != INDEX_NONE) return Index;
	}
	return INDEX_NONE;
}
