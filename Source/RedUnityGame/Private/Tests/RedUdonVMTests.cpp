#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "Udon/RedUdonBehaviourComponent.h"
#include "Udon/RedUdonDataTypes.h"
#include "Udon/RedUdonExternLibrary.h"
#include "Udon/RedUdonExternRegistry.h"
#include "Udon/RedOdinBinaryReader.h"
#include "Udon/RedUdonOdinProgramDecoder.h"
#include "Udon/RedUdonProgram.h"
#include "Udon/RedUdonRuntimeTypes.h"
#include "Udon/RedUdonVideoPlayer.h"

namespace
{
class FRedUdonVMTestPrivate final
{
public:
	static void AppendBigEndianUInt32(TArray<uint8>& Bytes, uint32 Value)
	{
		Bytes.Add(static_cast<uint8>(Value >> 24));
		Bytes.Add(static_cast<uint8>(Value >> 16));
		Bytes.Add(static_cast<uint8>(Value >> 8));
		Bytes.Add(static_cast<uint8>(Value));
	}

	static void AppendInstruction(TArray<uint8>& Bytes, ERedUdonOpcode Opcode, TOptional<uint32> Operand = {})
	{
		AppendBigEndianUInt32(Bytes, static_cast<uint32>(Opcode));
		if (Operand.IsSet())
		{
			AppendBigEndianUInt32(Bytes, Operand.GetValue());
		}
	}

	static void AppendLittleEndianInt32(TArray<uint8>& Bytes, int32 Value)
	{
		Bytes.Add(static_cast<uint8>(Value));
		Bytes.Add(static_cast<uint8>(Value >> 8));
		Bytes.Add(static_cast<uint8>(Value >> 16));
		Bytes.Add(static_cast<uint8>(Value >> 24));
	}

	static void AppendLittleEndianInt64(TArray<uint8>& Bytes, int64 Value)
	{
		for (int32 Index = 0; Index < 8; ++Index)
		{
			Bytes.Add(static_cast<uint8>(Value >> (Index * 8)));
		}
	}

	template <typename T>
	static void AppendPod(TArray<uint8>& Bytes, const T& Value)
	{
		Bytes.Append(reinterpret_cast<const uint8*>(&Value), sizeof(T));
	}

	static void AppendUtf16(TArray<uint8>& Bytes, const TCHAR* Text)
	{
		for (const TCHAR* Character = Text; *Character; ++Character)
		{
			Bytes.Add(static_cast<uint8>(*Character));
			Bytes.Add(static_cast<uint8>(*Character >> 8));
		}
	}

	static void AppendOdinString(TArray<uint8>& Bytes, const TCHAR* Text)
	{
		Bytes.Add(1); // UTF-16 string.
		AppendLittleEndianInt32(Bytes, FCString::Strlen(Text));
		AppendUtf16(Bytes, Text);
	}

	static void AppendOdinNamedEntry(TArray<uint8>& Bytes, uint8 EntryType, const TCHAR* Name)
	{
		Bytes.Add(EntryType);
		AppendOdinString(Bytes, Name);
	}

	static void AppendOdinTypeName(TArray<uint8>& Bytes, int32 TypeId, const TCHAR* TypeName)
	{
		Bytes.Add(static_cast<uint8>(ERedOdinBinaryEntryType::TypeName));
		AppendLittleEndianInt32(Bytes, TypeId);
		AppendOdinString(Bytes, TypeName);
	}

	static void AppendOdinTypeId(TArray<uint8>& Bytes, int32 TypeId)
	{
		Bytes.Add(static_cast<uint8>(ERedOdinBinaryEntryType::TypeId));
		AppendLittleEndianInt32(Bytes, TypeId);
	}

	static ERedUdonStepResult RunIntrinsic(const TCHAR* Signature, const TArray<FRedUdonValue>& Inputs, FRedUdonValue& OutResult, FString& OutStatus)
	{
		URedUdonProgram* Program = NewObject<URedUdonProgram>();
		for (int32 Index = 0; Index < Inputs.Num(); ++Index)
		{
			FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
			Variable.Address = Index;
			Variable.InitialValue = Inputs[Index];
			AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, Index);
		}
		const int32 ResultAddress = Inputs.Num();
		FRedUdonHeapVariable& Result = Program->InitialHeap.AddDefaulted_GetRef();
		Result.Address = ResultAddress;
		AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, ResultAddress);
		FRedUdonHeapVariable& Extern = Program->InitialHeap.AddDefaulted_GetRef();
		Extern.Address = ResultAddress + 1;
		Extern.InitialValue.Type = ERedUdonValueType::String;
		Extern.InitialValue.String = Signature;
		AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, ResultAddress + 1);
		AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFFu);
		Program->ExportedEvents.Add(TEXT("_test"), 0);
		FRedUdonVM VM;
		if (!VM.InitializeDebug(Program) || !VM.StartEvent(TEXT("_test")))
			return ERedUdonStepResult::Error;
		static const TSet<int32> NoBreakpoints;
		const ERedUdonStepResult StepResult = VM.Continue(NoBreakpoints);
		OutResult = VM.GetHeap()[ResultAddress];
		OutStatus = VM.GetStatus();
		return StepResult;
	}
};

struct FRedUdonSDKSystemExternTestEntry
{
	const TCHAR* Signature;
	int32 Arity;
};

static const FRedUdonSDKSystemExternTestEntry GRedUdonSDKSystemExterns[] = {
#define RED_UDON_SDK_SYSTEM_EXTERN(Signature, Arity) {Signature, Arity},
#include "Udon/Generated/RedUdonSDKSystemExternManifest.inl"
#undef RED_UDON_SDK_SYSTEM_EXTERN
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedOdinBinaryReaderTest,
	"RedUnityGame.Udon.Odin.BinaryReader",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedOdinBinaryReaderTest::RunTest(const FString& Parameters)
{
	TArray<uint8> Data;
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::UnnamedStartOfReferenceNode));
	FRedUdonVMTestPrivate::AppendOdinTypeName(Data, 1, TEXT("Tests.Root, Tests"));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 10);

	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedSByte), TEXT("SByte"));
	FRedUdonVMTestPrivate::AppendPod(Data, static_cast<int8>(-8));
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedByte), TEXT("Byte"));
	FRedUdonVMTestPrivate::AppendPod(Data, static_cast<uint8>(8));
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedShort), TEXT("Short"));
	FRedUdonVMTestPrivate::AppendPod(Data, static_cast<int16>(-16));
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedUShort), TEXT("UShort"));
	FRedUdonVMTestPrivate::AppendPod(Data, static_cast<uint16>(16));
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedInt), TEXT("Int"));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, -32);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedUInt), TEXT("UInt"));
	FRedUdonVMTestPrivate::AppendPod(Data, static_cast<uint32>(32));
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedLong), TEXT("Long"));
	FRedUdonVMTestPrivate::AppendLittleEndianInt64(Data, -64);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedULong), TEXT("ULong"));
	FRedUdonVMTestPrivate::AppendPod(Data, static_cast<uint64>(64));
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedFloat), TEXT("Float"));
	FRedUdonVMTestPrivate::AppendPod(Data, 1.25f);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedDouble), TEXT("Double"));
	FRedUdonVMTestPrivate::AppendPod(Data, 2.5);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedDecimal), TEXT("Decimal"));
	for (uint8 Index = 0; Index < 16; ++Index) Data.Add(Index);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedChar), TEXT("Char"));
	FRedUdonVMTestPrivate::AppendPod(Data, static_cast<uint16>('Z'));
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedString), TEXT("String"));
	FRedUdonVMTestPrivate::AppendOdinString(Data, TEXT("Item1 is data, not structure"));
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedGuid), TEXT("Guid"));
	for (uint8 Index = 0; Index < 16; ++Index) Data.Add(15 - Index);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedBoolean), TEXT("Boolean"));
	Data.Add(1);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedNull), TEXT("Null"));

	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedInternalReference), TEXT("Forward"));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 11);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedStartOfReferenceNode), TEXT("Target"));
	FRedUdonVMTestPrivate::AppendOdinTypeId(Data, 1);
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 11);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));

	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedExternalReferenceByIndex), TEXT("ExternalIndex"));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 7);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedExternalReferenceByGuid), TEXT("ExternalGuid"));
	for (uint8 Index = 0; Index < 16; ++Index) Data.Add(Index + 1);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedExternalReferenceByString), TEXT("ExternalString"));
	FRedUdonVMTestPrivate::AppendOdinString(Data, TEXT("asset-id"));

	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::StartOfArray));
	FRedUdonVMTestPrivate::AppendLittleEndianInt64(Data, 3);
	// Odin may encode all logical array elements in one PrimitiveArray entry.
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::PrimitiveArray));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 3);
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, sizeof(int32));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 1);
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 2);
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 3);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfArray));

	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::PrimitiveArray));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 3);
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 1);
	Data.Append({4, 5, 6});
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));

	FRedOdinBinaryReader Reader;
	TArray<FRedOdinBinaryValue> Roots;
	FString Error;
	TestTrue(TEXT("Full Odin stream parses"), Reader.Read(Data, Roots, Error));
	if (!Error.IsEmpty()) AddError(Error);
	TestEqual(TEXT("One root"), Roots.Num(), 1);
	if (Roots.Num() != 1) return false;
	TestEqual(TEXT("All named and container entries retained"), Roots[0].Children.Num(), 23);
	const FRedOdinBinaryValue* Target = Roots[0].FindChild(TEXT("Target"));
	const FRedOdinBinaryValue* String = Roots[0].FindChild(TEXT("String"));
	TestNotNull(TEXT("Target retained"), Target);
	TestNotNull(TEXT("String retained"), String);
	if (Target) TestEqual(TEXT("TypeID resolves"), Target->TypeName, FString(TEXT("Tests.Root, Tests")));
	if (const FRedOdinBinaryValue* Referenced = Reader.GetReferences().FindRef(11))
		TestEqual(TEXT("Forward reference target registered"), Referenced->Name, FString(TEXT("Target")));
	else
		AddError(TEXT("Forward reference target was not registered."));
	if (String) TestEqual(TEXT("User text containing Item1 is not interpreted structurally"), String->StringValue, FString(TEXT("Item1 is data, not structure")));

	TArray<uint8> Truncated = Data;
	Truncated.Pop();
	TestFalse(TEXT("Truncated node is rejected"), Reader.Read(Truncated, Roots, Error));
	TestTrue(TEXT("Error contains exact byte offset"), Error.Contains(TEXT("Offset:")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonOdinHeapMaterializationTest,
	"RedUnityGame.Udon.Odin.HeapMaterialization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonOdinHeapMaterializationTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program = NewObject<URedUdonProgram>();
	TArray<uint8>& Data = Program->SerializedProgramData;
	int32 TypeId = 1;
	int32 ReferenceId = 1;
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::UnnamedStartOfReferenceNode));
	FRedUdonVMTestPrivate::AppendOdinTypeName(Data, TypeId++, TEXT("VRC.Udon.Common.UdonProgram, VRC.Udon.Common"));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, ReferenceId++);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedStartOfReferenceNode), TEXT("HeapDump"));
	FRedUdonVMTestPrivate::AppendOdinTypeName(Data, TypeId++, TEXT("System.Collections.Generic.List`1, mscorlib"));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, ReferenceId++);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::StartOfArray));
	FRedUdonVMTestPrivate::AppendLittleEndianInt64(Data, 8);

	auto StartRecord = [&Data, &TypeId, &ReferenceId](const uint32 Address, const TCHAR* UdonType)
	{
		Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::UnnamedStartOfStructNode));
		FRedUdonVMTestPrivate::AppendOdinTypeName(Data, TypeId++, TEXT("System.ValueTuple`2, mscorlib"));
		FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedUInt), TEXT("Item1"));
		FRedUdonVMTestPrivate::AppendPod(Data, Address);
		FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedStartOfReferenceNode), TEXT("Item2"));
		FRedUdonVMTestPrivate::AppendOdinTypeName(Data, TypeId++, *FString::Printf(TEXT("System.Runtime.CompilerServices.StrongBox`1[[%s]], mscorlib"), UdonType));
		FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, ReferenceId++);
	};
	auto EndRecord = [&Data]()
	{
		Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
		Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	};
	auto StartValueNode = [&Data, &TypeId, &ReferenceId](const TCHAR* UdonType, const bool bStruct)
	{
		FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(bStruct ? ERedOdinBinaryEntryType::NamedStartOfStructNode : ERedOdinBinaryEntryType::NamedStartOfReferenceNode), TEXT("Value"));
		FRedUdonVMTestPrivate::AppendOdinTypeName(Data, TypeId++, UdonType);
		if (!bStruct) FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, ReferenceId++);
	};
	auto AppendFloat = [&Data](const TCHAR* Name, const float Value)
	{
		FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedFloat), Name);
		FRedUdonVMTestPrivate::AppendPod(Data, Value);
	};

	StartRecord(0, TEXT("System.Int32[]"));
	StartValueNode(TEXT("System.Int32[], mscorlib"), false);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::StartOfArray));
	FRedUdonVMTestPrivate::AppendLittleEndianInt64(Data, 3);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::PrimitiveArray));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 3);
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, sizeof(int32));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 10);
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, -20);
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 30);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfArray));
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	EndRecord();

	StartRecord(1, TEXT("UnityEngine.Vector2"));
	StartValueNode(TEXT("UnityEngine.Vector2, UnityEngine.CoreModule"), true);
	AppendFloat(TEXT("x"), 1.5f); AppendFloat(TEXT("y"), -2.5f);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	EndRecord();

	StartRecord(2, TEXT("UnityEngine.Vector4[]"));
	StartValueNode(TEXT("UnityEngine.Vector4[], UnityEngine.CoreModule"), false);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::StartOfArray));
	FRedUdonVMTestPrivate::AppendLittleEndianInt64(Data, 2);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::UnnamedStartOfStructNode));
		FRedUdonVMTestPrivate::AppendOdinTypeName(Data, TypeId++, TEXT("UnityEngine.Vector4, UnityEngine.CoreModule"));
		AppendFloat(TEXT("x"), static_cast<float>(Index + 1)); AppendFloat(TEXT("y"), 2.0f); AppendFloat(TEXT("z"), 3.0f); AppendFloat(TEXT("w"), 4.0f);
		Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	}
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfArray));
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	EndRecord();

	StartRecord(3, TEXT("UnityEngine.Rect"));
	StartValueNode(TEXT("UnityEngine.Rect, UnityEngine.CoreModule"), true);
	AppendFloat(TEXT("m_XMin"), 4.0f); AppendFloat(TEXT("m_YMin"), 5.0f); AppendFloat(TEXT("m_Width"), 6.0f); AppendFloat(TEXT("m_Height"), 7.0f);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	EndRecord();

	StartRecord(4, TEXT("UnityEngine.Matrix4x4"));
	StartValueNode(TEXT("UnityEngine.Matrix4x4, UnityEngine.CoreModule"), true);
	for (int32 Row = 0; Row < 4; ++Row) for (int32 Column = 0; Column < 4; ++Column)
		AppendFloat(*FString::Printf(TEXT("m%d%d"), Row, Column), Row == Column ? 1.0f : 0.0f);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	EndRecord();

	UObject* ExternalObject = NewObject<URedUdonUrl>();
	Program->SerializedUnityObjects.Add(ExternalObject);
	StartRecord(5, TEXT("UnityEngine.Object[]"));
	StartValueNode(TEXT("UnityEngine.Object[], UnityEngine.CoreModule"), false);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::StartOfArray));
	FRedUdonVMTestPrivate::AppendLittleEndianInt64(Data, 2);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::UnnamedExternalReferenceByIndex));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 0);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::UnnamedNull));
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfArray));
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	EndRecord();

	StartRecord(6, TEXT("VRC.Udon.Common.UdonInputEventArgs"));
	StartValueNode(TEXT("VRC.Udon.Common.UdonInputEventArgs, VRC.Udon.Common"), true);
	AppendFloat(TEXT("floatValue"), 0.75f);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	EndRecord();

	StartRecord(7, TEXT("System.Type"));
	StartValueNode(TEXT("System.RuntimeType, mscorlib"), false);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedString), TEXT("assemblyQualifiedName"));
	FRedUdonVMTestPrivate::AppendOdinString(Data, TEXT("UnityEngine.MeshRenderer, UnityEngine.CoreModule"));
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	EndRecord();

	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfArray));
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));

	Program->DecodeSerializedProgram(); // Bytecode is intentionally absent; heap decoding still completes.
	TestEqual(TEXT("All synthetic heap values materialize"), Program->InitialHeap.Num(), 8);
	if (Program->InitialHeap.Num() != 8) return false;
	TestEqual(TEXT("Int32 array values"), Program->InitialHeap[0].InitialValue.Int32s, TArray<int32>({10, -20, 30}));
	TestEqual(TEXT("Vector2 type"), Program->InitialHeap[1].InitialValue.Type, ERedUdonValueType::Vector2);
	TestTrue(TEXT("Vector2 value"), Program->InitialHeap[1].InitialValue.Vector2.Equals(FVector2D(1.5, -2.5)));
	TestEqual(TEXT("Vector4 array count"), Program->InitialHeap[2].InitialValue.Vector4s.Num(), 2);
	TestEqual(TEXT("Second Vector4 X"), Program->InitialHeap[2].InitialValue.Vector4s[1].X, 2.0);
	TestEqual(TEXT("Rect width"), Program->InitialHeap[3].InitialValue.Rect.Z, 6.0);
	TestTrue(TEXT("Matrix value"), Program->InitialHeap[4].InitialValue.Matrix4x4.Equals(FMatrix::Identity));
	TestEqual(TEXT("Object array count"), Program->InitialHeap[5].InitialValue.Objects.Num(), 2);
	TestEqual(TEXT("External object resolves"), Program->InitialHeap[5].InitialValue.Objects[0].Get(), ExternalObject);
	TestNull(TEXT("Null object is retained"), Program->InitialHeap[5].InitialValue.Objects[1].Get());
	const URedUdonStructuredValue* StructuredValue = Cast<URedUdonStructuredValue>(Program->InitialHeap[6].InitialValue.Object);
	TestNotNull(TEXT("Unknown value struct uses structured representation"), StructuredValue);
	if (StructuredValue)
	{
		const TObjectPtr<URedUdonBoxedValue>* FloatValue = StructuredValue->Fields.Find(TEXT("floatValue"));
		TestTrue(TEXT("Structured field is retained"), FloatValue && *FloatValue && FMath::IsNearlyEqual((*FloatValue)->Value.Float, 0.75f));
	}
	const URedUdonSystemType* RuntimeType = Cast<URedUdonSystemType>(Program->InitialHeap[7].InitialValue.Object);
	TestNotNull(TEXT("System.Type materializes"), RuntimeType);
	if (RuntimeType)
	{
		TestEqual(TEXT("Unity class maps to Object array element type"), RuntimeType->ValueType, ERedUdonValueType::Object);
		TestEqual(TEXT("Runtime type name is retained"), RuntimeType->TypeName, FString(TEXT("UnityEngine.MeshRenderer, UnityEngine.CoreModule")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonInternalSelfHeapReferencesTest,
	"RedUnityGame.Udon.Program.InternalSelfReferences",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonInternalSelfHeapReferencesTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program = NewObject<URedUdonProgram>();
	TArray<uint8>&	 Data	 = Program->SerializedProgramData;
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::UnnamedStartOfReferenceNode));
	FRedUdonVMTestPrivate::AppendOdinTypeName(Data, 1, TEXT("VRC.Udon.Common.UdonProgram, VRC.Udon.Common"));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 1);
	FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedStartOfReferenceNode), TEXT("HeapDump"));
	FRedUdonVMTestPrivate::AppendOdinTypeName(Data, 2, TEXT("System.Collections.Generic.List`1, mscorlib"));
	FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 2);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::StartOfArray));
	FRedUdonVMTestPrivate::AppendLittleEndianInt64(Data, 3);

	auto AppendRecord = [&Data](const int32 Address, const int32 ReferenceId, const bool bInternalReference)
	{
		Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::UnnamedStartOfStructNode));
		if (Address == 0)
			FRedUdonVMTestPrivate::AppendOdinTypeName(Data, 3, TEXT("System.ValueTuple`2, mscorlib"));
		else
			FRedUdonVMTestPrivate::AppendOdinTypeId(Data, 3);
		FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedUInt), TEXT("Item1"));
		FRedUdonVMTestPrivate::AppendPod(Data, static_cast<uint32>(Address));
		FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedStartOfReferenceNode), TEXT("Item2"));
		if (Address == 0)
			FRedUdonVMTestPrivate::AppendOdinTypeName(Data, 4, TEXT("System.Runtime.CompilerServices.StrongBox`1[[System.Object]], mscorlib"));
		else
			FRedUdonVMTestPrivate::AppendOdinTypeId(Data, 4);
		FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, 20 + Address);
		if (bInternalReference)
		{
			FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedInternalReference), TEXT("Value"));
			FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, ReferenceId);
		}
		else
		{
			FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedStartOfReferenceNode), TEXT("Value"));
			if (Address == 0)
				FRedUdonVMTestPrivate::AppendOdinTypeName(Data, 5, TEXT("VRC.Udon.Common.UdonGameObjectComponentHeapReference, VRC.Udon.Common"));
			else
				FRedUdonVMTestPrivate::AppendOdinTypeId(Data, 5);
			FRedUdonVMTestPrivate::AppendLittleEndianInt32(Data, ReferenceId);
			FRedUdonVMTestPrivate::AppendOdinNamedEntry(Data, static_cast<uint8>(ERedOdinBinaryEntryType::NamedString), TEXT("type"));
			FRedUdonVMTestPrivate::AppendOdinString(Data, TEXT("VRC.Udon.UdonBehaviour, VRC.Udon"));
			Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
		}
		Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
		Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	};
	AppendRecord(0, 42, false);
	AppendRecord(1, 43, false);
	AppendRecord(2, 43, true);
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfArray));
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	Data.Add(static_cast<uint8>(ERedOdinBinaryEntryType::EndOfNode));
	Program->DecodeSerializedProgram(); // Heap decoding runs before the intentionally omitted bytecode.

	TestEqual(TEXT("All heap records decode"), Program->InitialHeap.Num(), 3);
	if (Program->InitialHeap.Num() != 3)
	{
		return false;
	}
	TestEqual(
		TEXT("Reference node is self UdonBehaviour"),
		Program->InitialHeap[0].HeapReferenceType,
		ERedUdonHeapReferenceType::UdonBehaviour);
	TestEqual(
		TEXT("Internal reference inherits self UdonBehaviour"),
		Program->InitialHeap[2].HeapReferenceType,
		ERedUdonHeapReferenceType::UdonBehaviour);
	TestEqual(
		TEXT("TypeID node inherits self UdonBehaviour"),
		Program->InitialHeap[1].HeapReferenceType,
		ERedUdonHeapReferenceType::UdonBehaviour);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonSelfHeapReferencesTest,
	"RedUnityGame.Udon.VM.SelfHeapReferences",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonSelfHeapReferencesTest::RunTest(const FString& Parameters)
{
	AActor*			 Actor		   = NewObject<AActor>();
	USceneComponent* RootComponent = NewObject<USceneComponent>(Actor);
	Actor->SetRootComponent(RootComponent);
	URedUdonBehaviourComponent* Behaviour = NewObject<URedUdonBehaviourComponent>(Actor);
	URedUdonProgram*			Program	  = NewObject<URedUdonProgram>();

	auto AddReference = [Program](int32 Address, FName Symbol, ERedUdonHeapReferenceType ReferenceType)
	{
		FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
		Variable.Address			   = Address;
		Variable.Symbol				   = Symbol;
		Variable.InitialValue.Type	   = ERedUdonValueType::Object;
		Variable.HeapReferenceType	   = ReferenceType;
	};
	AddReference(0, TEXT("selfGameObject"), ERedUdonHeapReferenceType::GameObject);
	AddReference(1, TEXT("selfTransform"), ERedUdonHeapReferenceType::Transform);
	AddReference(2, TEXT("selfBehaviour"), ERedUdonHeapReferenceType::UdonBehaviour);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_test"), 0);
	Behaviour->Program = Program;
	FRedUdonValue NullReferenceOverride;
	NullReferenceOverride.Type = ERedUdonValueType::Object;
	Behaviour->PublicVariables.Add(TEXT("selfGameObject"), NullReferenceOverride);
	Behaviour->PublicVariables.Add(TEXT("selfTransform"), NullReferenceOverride);
	Behaviour->PublicVariables.Add(TEXT("selfBehaviour"), NullReferenceOverride);

	TestTrue(TEXT("Debug event starts"), Behaviour->BeginDebugEvent(TEXT("_test")));
	const TArray<FRedUdonValue>& Heap = Behaviour->GetVM().GetHeap();
	TestEqual(TEXT("GameObject reference resolves to owner actor"), Heap[0].Object.Get(), static_cast<UObject*>(Actor));
	TestEqual(TEXT("Transform reference resolves to root component"), Heap[1].Object.Get(), static_cast<UObject*>(RootComponent));
	TestEqual(TEXT("UdonBehaviour reference resolves to current component"), Heap[2].Object.Get(), static_cast<UObject*>(Behaviour));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonImplicitThisHeapReferencesTest,
	"RedUnityGame.Udon.VM.ImplicitThisReferences",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonImplicitThisHeapReferencesTest::RunTest(const FString& Parameters)
{
	AActor*			 Actor		   = NewObject<AActor>();
	USceneComponent* RootComponent = NewObject<USceneComponent>(Actor);
	Actor->SetRootComponent(RootComponent);
	URedUdonBehaviourComponent* Behaviour = NewObject<URedUdonBehaviourComponent>(Actor);
	URedUdonProgram*			Program	  = NewObject<URedUdonProgram>();
	Program->Symbols.Add(TEXT("_this_VRCUdonUdonBehaviour_0"), 0);
	Program->Symbols.Add(TEXT("_this_UnityEngineGameObject_0"), 1);
	Program->Symbols.Add(TEXT("_this_UnityEngineTransform_0"), 2);
	// Some previously saved programs keep the representative self name only in
	// InitialHeap, while the complete symbol table contains another alias.
	FRedUdonHeapVariable& RepresentativeSelf = Program->InitialHeap.AddDefaulted_GetRef();
	RepresentativeSelf.Address				 = 3;
	RepresentativeSelf.Symbol				 = TEXT("__this_VRCUdonUdonBehaviour_1");
	RepresentativeSelf.InitialValue.Type	 = ERedUdonValueType::Object;
	Program->Symbols.Add(TEXT("legacyRepresentativeAlias"), 3);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_test"), 0);
	Behaviour->Program = Program;
	// Older imports exposed internal UdonSharp self slots as editable public
	// variables. Their serialized null values must not overwrite VM-owned self.
	FRedUdonValue NullSelfOverride;
	NullSelfOverride.Type = ERedUdonValueType::Object;
	Behaviour->PublicVariables.Add(TEXT("_this_VRCUdonUdonBehaviour_0"), NullSelfOverride);
	Behaviour->PublicVariables.Add(TEXT("_this_UnityEngineGameObject_0"), NullSelfOverride);
	Behaviour->PublicVariables.Add(TEXT("_this_UnityEngineTransform_0"), NullSelfOverride);

	TestTrue(TEXT("Implicit-this event starts"), Behaviour->BeginDebugEvent(TEXT("_test")));
	const TArray<FRedUdonValue>& Heap = Behaviour->GetVM().GetHeap();
	TestEqual(TEXT("Implicit UdonBehaviour self resolves"), Heap[0].Object.Get(), static_cast<UObject*>(Behaviour));
	TestEqual(TEXT("Implicit GameObject self resolves"), Heap[1].Object.Get(), static_cast<UObject*>(Actor));
	TestEqual(TEXT("Implicit Transform self resolves"), Heap[2].Object.Get(), static_cast<UObject*>(RootComponent));
	TestEqual(TEXT("InitialHeap-only implicit self resolves"), Heap[3].Object.Get(), static_cast<UObject*>(Behaviour));

	// Reproduce a contaminated saved component after VM initialization. Starting
	// the next event must repair the VM-owned slot before the first instruction.
	TestTrue(TEXT("Legacy null override can reach heap"), Behaviour->SetProgramVariable(TEXT("_this_VRCUdonUdonBehaviour_0"), NullSelfOverride));
	TestNull(TEXT("Self is temporarily null"), Behaviour->GetVM().GetHeap()[0].Object.Get());
	TestTrue(TEXT("Second implicit-this event starts"), Behaviour->BeginDebugEvent(TEXT("_test")));
	TestEqual(
		TEXT("Event start restores implicit UdonBehaviour self"),
		Behaviour->GetVM().GetHeap()[0].Object.Get(),
		static_cast<UObject*>(Behaviour));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonExternReturnValueTest,
	"RedUnityGame.Udon.VM.ExternReturnValue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonExternReturnValueTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program		= NewObject<URedUdonProgram>();
	USceneComponent* SceneComponent = NewObject<USceneComponent>();
	const FVector	 ExpectedPosition(125.0, -32.0, 900.0);
	SceneComponent->SetWorldLocation(ExpectedPosition);

	FRedUdonHeapVariable& InstanceVariable = Program->InitialHeap.AddDefaulted_GetRef();
	InstanceVariable.Address			   = 0;
	InstanceVariable.Symbol				   = TEXT("instance");
	InstanceVariable.InitialValue.Type	   = ERedUdonValueType::Object;
	InstanceVariable.InitialValue.Object   = SceneComponent;

	FRedUdonHeapVariable& ResultVariable = Program->InitialHeap.AddDefaulted_GetRef();
	ResultVariable.Address				 = 1;
	ResultVariable.Symbol				 = TEXT("result");
	ResultVariable.InitialValue.Type	 = ERedUdonValueType::Vector3;

	FRedUdonHeapVariable& ExternVariable = Program->InitialHeap.AddDefaulted_GetRef();
	ExternVariable.Address				 = 2;
	ExternVariable.Symbol				 = TEXT("extern");
	ExternVariable.InitialValue.Type	 = ERedUdonValueType::String;
	ExternVariable.InitialValue.String	 = TEXT("UnityEngineTransform.__get_position__UnityEngineVector3");

	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 2);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_test"), 0);

	URedUdonBehaviourComponent* Behaviour = NewObject<URedUdonBehaviourComponent>();
	Behaviour->Program					  = Program;
	TestTrue(TEXT("Debug event starts"), Behaviour->BeginDebugEvent(TEXT("_test")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Program returns"), Behaviour->DebugContinue(NoBreakpoints), ERedUdonStepResult::Halted);

	const TArray<FRedUdonValue>& Heap = Behaviour->GetVM().GetHeap();
	TestTrue(TEXT("Result heap address exists"), Heap.IsValidIndex(1));
	if (Heap.IsValidIndex(1))
	{
		TestEqual(TEXT("Result type"), Heap[1].Type, ERedUdonValueType::Vector3);
		TestTrue(TEXT("Return value is copied to heap"), Heap[1].Vector3.Equals(ExpectedPosition));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonIndirectEventReturnTest,
	"RedUnityGame.Udon.VM.IndirectEventReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonIndirectEventReturnTest::RunTest(const FString& Parameters)
{
	URedUdonProgram*	  Program	 = NewObject<URedUdonProgram>();
	FRedUdonHeapVariable& ReturnJump = Program->InitialHeap.AddDefaulted_GetRef();
	ReturnJump.Address				 = 0;
	ReturnJump.Symbol				 = TEXT("__intnl_returnJump_SystemUInt32_0");
	ReturnJump.InitialValue.Type	 = ERedUdonValueType::UInt32;
	ReturnJump.InitialValue.UInt32	 = 0xFFFFFFFFu;
	Program->Symbols.Add(ReturnJump.Symbol, ReturnJump.Address);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::JumpIndirect, 0);
	Program->ExportedEvents.Add(TEXT("_update"), 0);

	URedUdonBehaviourComponent* Behaviour = NewObject<URedUdonBehaviourComponent>();
	Behaviour->Program					  = Program;
	TestTrue(TEXT("Update event starts"), Behaviour->BeginDebugEvent(TEXT("_update")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(
		TEXT("0xFFFFFFFF indirect return halts the event"),
		Behaviour->DebugContinue(NoBreakpoints),
		ERedUdonStepResult::Halted);
	TestEqual(TEXT("Return status"), Behaviour->GetVM().GetStatus(), FString(TEXT("Program returned")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonExternNumericConversionTest,
	"RedUnityGame.Udon.VM.ExternNumericConversion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonExternNumericConversionTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program	 = NewObject<URedUdonProgram>();
	auto			 AddVariable = [Program](int32 Address, FName Symbol, ERedUdonValueType Type) -> FRedUdonValue&
	{
		FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
		Variable.Address			   = Address;
		Variable.Symbol				   = Symbol;
		Variable.InitialValue.Type	   = Type;
		return Variable.InitialValue;
	};
	AddVariable(0, TEXT("a"), ERedUdonValueType::Int32).Int32	= 3;
	AddVariable(1, TEXT("b"), ERedUdonValueType::UInt32).UInt32 = 4;
	AddVariable(2, TEXT("result"), ERedUdonValueType::Float);
	FRedUdonValue& Extern = AddVariable(3, TEXT("extern"), ERedUdonValueType::String);
	Extern.String		  = TEXT("SystemSingle.__op_Multiplication__SystemSingle_SystemSingle__SystemSingle");

	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 2);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 3);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_test"), 0);

	URedUdonBehaviourComponent* Behaviour = NewObject<URedUdonBehaviourComponent>();
	Behaviour->Program					  = Program;
	TestTrue(TEXT("Debug event starts"), Behaviour->BeginDebugEvent(TEXT("_test")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Program returns"), Behaviour->DebugContinue(NoBreakpoints), ERedUdonStepResult::Halted);
	const TArray<FRedUdonValue>& Heap = Behaviour->GetVM().GetHeap();
	TestTrue(TEXT("Result heap address exists"), Heap.IsValidIndex(2));
	if (Heap.IsValidIndex(2))
	{
		TestEqual(TEXT("Mixed integer arguments are converted to float"), Heap[2].Float, 12.0f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonArrayIntrinsicTest,
	"RedUnityGame.Udon.VM.ArrayIntrinsics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonArrayIntrinsicTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program	 = NewObject<URedUdonProgram>();
	auto			 AddVariable = [Program](int32 Address, ERedUdonValueType Type) -> FRedUdonValue&
	{
		FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
		Variable.Address			   = Address;
		Variable.Symbol				   = FName(*FString::Printf(TEXT("value_%d"), Address));
		Variable.InitialValue.Type	   = Type;
		return Variable.InitialValue;
	};
	FRedUdonValue& Array						   = AddVariable(0, ERedUdonValueType::FloatArray);
	Array.Floats								   = {1.0f, 2.0f};
	AddVariable(1, ERedUdonValueType::Int32).Int32 = 1;
	AddVariable(2, ERedUdonValueType::Float).Float = 5.0f;
	AddVariable(3, ERedUdonValueType::Float);
	AddVariable(4, ERedUdonValueType::Int32);
	AddVariable(5, ERedUdonValueType::String).String = TEXT("SystemSingleArray.__Set__SystemInt32_SystemSingle__SystemVoid");
	AddVariable(6, ERedUdonValueType::String).String = TEXT("SystemSingleArray.__Get__SystemInt32__SystemSingle");
	AddVariable(7, ERedUdonValueType::String).String = TEXT("SystemArray.__get_Length__SystemInt32");

	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 2);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 5);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 3);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 6);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 4);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 7);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_test"), 0);

	URedUdonBehaviourComponent* Behaviour = NewObject<URedUdonBehaviourComponent>();
	Behaviour->Program					  = Program;
	TestTrue(TEXT("Debug event starts"), Behaviour->BeginDebugEvent(TEXT("_test")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Program returns"), Behaviour->DebugContinue(NoBreakpoints), ERedUdonStepResult::Halted);
	const TArray<FRedUdonValue>& Heap = Behaviour->GetVM().GetHeap();
	TestEqual(TEXT("SET updates the array"), Heap[0].Floats[1], 5.0f);
	TestEqual(TEXT("GET copies the element"), Heap[3].Float, 5.0f);
	TestEqual(TEXT("Length returns the element count"), Heap[4].Int32, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonUtilitiesIsValidIntrinsicTest,
	"RedUnityGame.Udon.VM.UtilitiesIsValidIntrinsic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonUtilitiesIsValidIntrinsicTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program	 = NewObject<URedUdonProgram>();
	auto			 AddVariable = [Program](int32 Address, ERedUdonValueType Type) -> FRedUdonValue&
	{
		FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
		Variable.Address			   = Address;
		Variable.Symbol				   = FName(*FString::Printf(TEXT("value_%d"), Address));
		Variable.InitialValue.Type	   = Type;
		return Variable.InitialValue;
	};
	AddVariable(0, ERedUdonValueType::String).String = TEXT("_OnVideoReady");
	AddVariable(1, ERedUdonValueType::StringArray);
	AddVariable(2, ERedUdonValueType::Int32).Int32 = 0;
	AddVariable(3, ERedUdonValueType::None);
	AddVariable(4, ERedUdonValueType::Object).Object = nullptr;
	for (int32 Address = 5; Address <= 9; ++Address)
	{
		AddVariable(Address, ERedUdonValueType::Boolean);
	}
	AddVariable(10, ERedUdonValueType::String).String =
		TEXT("VRCSDKBaseUtilities.__IsValid__SystemObject__SystemBoolean");

	for (uint32 InputAddress = 0; InputAddress <= 4; ++InputAddress)
	{
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, InputAddress);
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, InputAddress + 5);
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 10);
	}
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_test"), 0);

	URedUdonBehaviourComponent* Behaviour = NewObject<URedUdonBehaviourComponent>();
	Behaviour->Program					  = Program;
	TestTrue(TEXT("Utilities.IsValid program starts"), Behaviour->BeginDebugEvent(TEXT("_test")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Utilities.IsValid program returns"),
			  Behaviour->DebugContinue(NoBreakpoints),
			  ERedUdonStepResult::Halted);
	const TArray<FRedUdonValue>& Heap = Behaviour->GetVM().GetHeap();
	TestTrue(TEXT("A non-empty string is valid"), Heap[5].Boolean);
	TestTrue(TEXT("An allocated empty array is valid"), Heap[6].Boolean);
	TestTrue(TEXT("A boxed value type is valid"), Heap[7].Boolean);
	TestFalse(TEXT("An untyped null value is invalid"), Heap[8].Boolean);
	TestFalse(TEXT("A null UObject is invalid"), Heap[9].Boolean);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonNestedObjectArrayTest,
	"RedUnityGame.Udon.VM.NestedObjectArray",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonNestedObjectArrayTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program	 = NewObject<URedUdonProgram>();
	auto			 AddVariable = [Program](int32 Address, ERedUdonValueType Type) -> FRedUdonValue&
	{
		FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
		Variable.Address			   = Address;
		Variable.Symbol				   = FName(*FString::Printf(TEXT("value_%d"), Address));
		Variable.InitialValue.Type	   = Type;
		return Variable.InitialValue;
	};
	AddVariable(0, ERedUdonValueType::Int32).Int32 = 1;
	AddVariable(1, ERedUdonValueType::None);
	AddVariable(2, ERedUdonValueType::Int32).Int32 = 0;
	AddVariable(3, ERedUdonValueType::None);
	AddVariable(4, ERedUdonValueType::Int32).Int32 = 0;
	AddVariable(5, ERedUdonValueType::None);
	AddVariable(6, ERedUdonValueType::String).String = TEXT("SystemObjectArray.__ctor__SystemInt32__SystemObjectArray");
	AddVariable(7, ERedUdonValueType::String).String = TEXT("UnityEngineComponentArray.__ctor__SystemInt32__UnityEngineComponentArray");
	AddVariable(8, ERedUdonValueType::String).String = TEXT("SystemObjectArray.__Set__SystemInt32_SystemObject__SystemVoid");
	AddVariable(9, ERedUdonValueType::String).String = TEXT("SystemObjectArray.__Get__SystemInt32__SystemObject");

	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 6);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 2);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 3);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 7);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 4);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 3);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 8);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 4);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 5);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 9);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_test"), 0);

	URedUdonBehaviourComponent* Behaviour = NewObject<URedUdonBehaviourComponent>();
	Behaviour->Program					  = Program;
	TestTrue(TEXT("Debug event starts"), Behaviour->BeginDebugEvent(TEXT("_test")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Nested array program returns"), Behaviour->DebugContinue(NoBreakpoints), ERedUdonStepResult::Halted);
	const TArray<FRedUdonValue>& Heap = Behaviour->GetVM().GetHeap();
	TestEqual(TEXT("Object array preserves nested Component array type"), Heap[5].Type, ERedUdonValueType::ObjectArray);
	TestEqual(TEXT("Nested Component array length"), Heap[5].Objects.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonCrossBehaviourProgramVariableTest,
	"RedUnityGame.Udon.VM.CrossBehaviourProgramVariable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonCrossBehaviourProgramVariableTest::RunTest(const FString& Parameters)
{
	URedUdonBehaviourComponent* LocalPlayer		   = NewObject<URedUdonBehaviourComponent>();
	URedUdonProgram*			LocalPlayerProgram = NewObject<URedUdonProgram>();
	// A null method parameter may be present only in Symbols and absent from the
	// serialized HeapDump. The VM must still allocate its address.
	LocalPlayerProgram->Symbols.Add(TEXT("_0_manager__param"), 0);
	FRedUdonVMTestPrivate::AppendInstruction(LocalPlayerProgram->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	const int32 InitializeAddress = LocalPlayerProgram->ByteCode.Num();
	FRedUdonVMTestPrivate::AppendInstruction(LocalPlayerProgram->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	LocalPlayerProgram->ExportedEvents.Add(TEXT("_0_SetVideoManager"), 0);
	LocalPlayerProgram->ExportedEvents.Add(TEXT("_initialize"), InitializeAddress);
	LocalPlayerProgram->SetDebugBreakpoints({0});
	LocalPlayer->Program = LocalPlayerProgram;

	TestTrue(TEXT("Local Player initializes"), LocalPlayer->BeginDebugEvent(TEXT("_initialize")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Local Player initialization returns"),
			  LocalPlayer->DebugContinue(NoBreakpoints),
			  ERedUdonStepResult::Halted);

	URedUdonBehaviourComponent* VideoManager		= NewObject<URedUdonBehaviourComponent>();
	URedUdonProgram*			VideoManagerProgram = NewObject<URedUdonProgram>();
	auto						AddVariable			= [VideoManagerProgram](int32 Address, FName Symbol, ERedUdonValueType Type) -> FRedUdonValue&
	{
		FRedUdonHeapVariable& Variable = VideoManagerProgram->InitialHeap.AddDefaulted_GetRef();
		Variable.Address			   = Address;
		Variable.Symbol				   = Symbol;
		Variable.InitialValue.Type	   = Type;
		VideoManagerProgram->Symbols.Add(Symbol, Address);
		return Variable.InitialValue;
	};
	AddVariable(0, TEXT("videoPlayer"), ERedUdonValueType::Object).Object = LocalPlayer;
	// UdonSharp external calls expose generated members with one additional
	// leading underscore compared with their serialized heap/event symbols.
	AddVariable(1, TEXT("managerParameterName"), ERedUdonValueType::String).String = TEXT("__0_manager__param");
	FRedUdonValue& Self															   = AddVariable(2, TEXT("selfBehaviour"), ERedUdonValueType::Object);
	Self.Object																	   = VideoManager;
	AddVariable(3, TEXT("setProgramVariableExtern"), ERedUdonValueType::String).String =
		TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__SetProgramVariable__SystemString_SystemObject__SystemVoid");
	AddVariable(4, TEXT("setVideoManagerEvent"), ERedUdonValueType::String).String = TEXT("__0_SetVideoManager");
	AddVariable(5, TEXT("sendCustomEventExtern"), ERedUdonValueType::String).String =
		TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__SendCustomEvent__SystemString__SystemVoid");

	FRedUdonVMTestPrivate::AppendInstruction(VideoManagerProgram->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(VideoManagerProgram->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(VideoManagerProgram->ByteCode, ERedUdonOpcode::Push, 2);
	FRedUdonVMTestPrivate::AppendInstruction(VideoManagerProgram->ByteCode, ERedUdonOpcode::Extern, 3);
	FRedUdonVMTestPrivate::AppendInstruction(VideoManagerProgram->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(VideoManagerProgram->ByteCode, ERedUdonOpcode::Push, 4);
	FRedUdonVMTestPrivate::AppendInstruction(VideoManagerProgram->ByteCode, ERedUdonOpcode::Extern, 5);
	FRedUdonVMTestPrivate::AppendInstruction(VideoManagerProgram->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	VideoManagerProgram->ExportedEvents.Add(TEXT("_start"), 0);
	VideoManager->Program = VideoManagerProgram;

	TestTrue(TEXT("Video Manager starts"), VideoManager->BeginDebugEvent(TEXT("_start")));
	TestEqual(TEXT("Video Manager dispatch returns"),
			  VideoManager->DebugContinue(NoBreakpoints),
			  ERedUdonStepResult::Halted);
	TestEqual(TEXT("Local Player pauses at _0_SetVideoManager entry"),
			  LocalPlayer->GetVM().GetInstructionPointer(),
			  0);

	FRedUdonValue ReceivedManager;
	TestTrue(TEXT("Local Player received the UdonSharp parameter alias"),
			 LocalPlayer->GetProgramVariable(TEXT("__0_manager__param"), ReceivedManager));
	TestEqual(TEXT("_0_manager__param contains Video Manager"),
			  ReceivedManager.Object.Get(),
			  static_cast<UObject*>(VideoManager));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonDataDictionaryTest,
	"RedUnityGame.Udon.Externs.DataDictionary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonDataDictionaryTest::RunTest(const FString& Parameters)
{
	URedUdonDataDictionary* Dictionary = URedUdonExternLibrary::DataDictionaryConstruct();
	URedUdonDataToken*		Key		   = URedUdonExternLibrary::DataTokenFromString(TEXT("firework"));
	URedUdonDataToken*		Value	   = URedUdonExternLibrary::DataTokenFromFloat(12.5f);
	URedUdonExternLibrary::DataDictionaryAdd(Dictionary, Key, Value);

	TestEqual(TEXT("Dictionary count"), URedUdonExternLibrary::DataDictionaryGetCount(Dictionary), 1);
	TestEqual(TEXT("Stored float"),
			  URedUdonExternLibrary::DataTokenGetFloat(URedUdonExternLibrary::DataDictionaryGetItem(Dictionary, Key)),
			  12.5f);
	URedUdonDataList* Keys = URedUdonExternLibrary::DataDictionaryGetKeys(Dictionary);
	TestEqual(TEXT("Key list count"), URedUdonExternLibrary::DataListGetCount(Keys), 1);
	TestEqual(TEXT("Key list value"),
			  URedUdonExternLibrary::DataTokenGetString(URedUdonExternLibrary::DataListGetItem(Keys, 0)),
			  FString(TEXT("firework")));

	URedUdonExternLibrary::DataDictionaryClear(Dictionary);
	TestEqual(TEXT("Dictionary clears"), URedUdonExternLibrary::DataDictionaryGetCount(Dictionary), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonVideoPlayerExternTest,
	"RedUnityGame.Udon.Externs.VideoPlayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonVideoPlayerExternTest::RunTest(const FString& Parameters)
{
	URedUdonVideoPlayer* VideoPlayer = NewObject<URedUdonVideoPlayer>();
	URedUdonUrl*		 Url		 = NewObject<URedUdonUrl>();
	Url->Url						 = TEXT("https://example.invalid/video.mp4");
	TestEqual(TEXT("VRCUrl.Get"), URedUdonExternLibrary::UrlGet(Url), Url->Url);

	URedUdonExternLibrary::VideoPlayerSetEnableAutomaticResync(VideoPlayer, false);
	TestFalse(TEXT("Automatic resync state"),
			  URedUdonExternLibrary::VideoPlayerGetEnableAutomaticResync(VideoPlayer));
	URedUdonExternLibrary::VideoPlayerSetLoop(VideoPlayer, true);
	TestTrue(TEXT("Loop state"), URedUdonExternLibrary::VideoPlayerGetLoop(VideoPlayer));
	TestFalse(TEXT("Player starts stopped"), URedUdonExternLibrary::VideoPlayerGetIsPlaying(VideoPlayer));
	TestEqual(TEXT("Player starts at zero"), URedUdonExternLibrary::VideoPlayerGetTime(VideoPlayer), 0.0f);
	URedUdonExternLibrary::VideoPlayerStop(VideoPlayer);

	const FRedUdonExternFunction* GetComponentByName = FRedUdonExternRegistry::Get().Find(
		TEXT("UnityEngineGameObject.__GetComponent__SystemString__UnityEngineComponent"));
	TestNotNull(TEXT("GameObject.GetComponent(string) is registered"), GetComponentByName);

	UFunction* GenericGetComponent = URedUdonExternLibrary::StaticClass()->FindFunctionByName(
		GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetComponentGeneric));
	TestNotNull(TEXT("Generic GetComponent bridge exists"), GenericGetComponent);
	if (GenericGetComponent)
	{
		int32 ParameterCount = 0;
		for (TFieldIterator<FProperty> It(GenericGetComponent); It; ++It)
		{
			ParameterCount += It->HasAnyPropertyFlags(CPF_Parm) ? 1 : 0;
		}
		TestEqual(TEXT("Generic GetComponent consumes instance, hidden type and return"), ParameterCount, 3);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonFrequentWorldExternsTest,
	"RedUnityGame.Udon.Externs.FrequentWorldFunctions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonFrequentWorldExternsTest::RunTest(const FString& Parameters)
{
	const TCHAR* Signatures[] = {
		TEXT("VRCInstantiate.__Instantiate__UnityEngineGameObject__UnityEngineGameObject"),
		TEXT("UnityEngineTransform.__get_worldToLocalMatrix__UnityEngineMatrix4x4"),
		TEXT("UnityEngineTransform.__SetPositionAndRotation__UnityEngineVector3_UnityEngineQuaternion__SystemVoid"),
		TEXT("UnityEngineMatrix4x4.__set_Item__SystemInt32_SystemSingle__SystemVoid"),
		TEXT("VRCSDKBaseVRCPlayerApi.__GetTrackingData__VRCSDKBaseVRCPlayerApiTrackingDataType__VRCSDKBaseVRCPlayerApiTrackingData"),
		TEXT("VRCSDKBaseVRCPlayerApiTrackingData.__get_position__UnityEngineVector3"),
		TEXT("VRCSDKBaseVRCPlayerApiTrackingData.__get_rotation__UnityEngineQuaternion"),
		TEXT("VRCSDKBaseVRCShader.__SetGlobalMatrixArray__SystemInt32_UnityEngineMatrix4x4Array__SystemVoid"),
		TEXT("VRCSDK3RenderingVRCAsyncGPUReadback.__Request__UnityEngineTexture_SystemInt32_UnityEngineTextureFormat_VRCUdonCommonInterfacesIUdonEventReceiver__VRCSDK3RenderingVRCAsyncGPUReadbackRequest"),
		TEXT("VRCSDK3RenderingVRCAsyncGPUReadbackRequest.__get_hasError__SystemBoolean"),
		TEXT("VRCSDK3RenderingVRCAsyncGPUReadbackRequest.__TryGetData__UnityEngineColorArray_SystemInt32__SystemBoolean")};
	for (const TCHAR* Signature : Signatures)
	{
		TestNotNull(Signature, FRedUdonExternRegistry::Get().Find(Signature));
	}

	USceneComponent* Transform = NewObject<USceneComponent>();
	Transform->SetRelativeLocation(FVector(100.0, 200.0, 300.0));
	const FVector LocalOrigin = URedUdonExternLibrary::TransformGetWorldToLocalMatrix(Transform)
									.TransformPosition(Transform->GetComponentLocation());
	TestTrue(TEXT("worldToLocalMatrix maps component origin to zero"), LocalOrigin.IsNearlyZero());
	const FVector NewPosition(400.0, -250.0, 75.0);
	const FQuat	  NewRotation = FRotator(10.0, 20.0, 30.0).Quaternion();
	URedUdonExternLibrary::TransformSetPositionAndRotation(Transform, NewPosition, NewRotation);
	TestEqual(TEXT("SetPositionAndRotation updates position"), Transform->GetComponentLocation(), NewPosition);
	TestTrue(TEXT("SetPositionAndRotation updates rotation"),
			 Transform->GetComponentQuat().Equals(NewRotation));

	FMatrix Matrix = FMatrix::Identity;
	URedUdonExternLibrary::Matrix4x4SetItem(Matrix, 6, 42.0f);
	TestEqual(TEXT("Matrix index uses Unity column-major index mapping"), Matrix.M[2][1], 42.0);
	URedUdonExternLibrary::Matrix4x4SetItem(Matrix, 16, 99.0f);
	TestEqual(TEXT("Invalid matrix index is ignored"), Matrix.M[2][1], 42.0);

	URedUdonTrackingData* Tracking = URedUdonExternLibrary::PlayerGetTrackingData(nullptr, 0);
	TestNotNull(TEXT("GetTrackingData returns a value for an unavailable player"), Tracking);
	TestEqual(TEXT("Unavailable tracking position is zero"),
			  URedUdonExternLibrary::TrackingDataGetPosition(Tracking),
			  FVector::ZeroVector);

	URedUdonAsyncGPUReadbackRequest* Readback =
		URedUdonExternLibrary::AsyncGPUReadbackRequest(nullptr, 0, 0, nullptr);
	TestTrue(TEXT("Null GPU readback source reports an error"),
			 URedUdonExternLibrary::AsyncGPUReadbackGetHasError(Readback));
	TArray<FLinearColor> Pixels;
	TestFalse(TEXT("Failed GPU readback cannot copy pixels"),
			  URedUdonExternLibrary::AsyncGPUReadbackTryGetData(Readback, Pixels, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonBehaviourEnabledExternTest,
	"RedUnityGame.Udon.Externs.BehaviourEnabled",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonBehaviourEnabledExternTest::RunTest(const FString& Parameters)
{
	const FName SetterSignature = TEXT(
		"VRCUdonCommonInterfacesIUdonEventReceiver.__set_enabled__SystemBoolean__SystemVoid");
	const FName GetterSignature = TEXT(
		"VRCUdonCommonInterfacesIUdonEventReceiver.__get_enabled__SystemBoolean");
	TestNotNull(TEXT("IUdonEventReceiver.enabled setter is registered"),
				FRedUdonExternRegistry::Get().Find(SetterSignature));
	TestNotNull(TEXT("IUdonEventReceiver.enabled getter is registered"),
				FRedUdonExternRegistry::Get().Find(GetterSignature));

	URedUdonBehaviourComponent* Component = NewObject<URedUdonBehaviourComponent>();
	URedUdonExternLibrary::UdonBehaviourSetEnabled(Component, true);
	TestTrue(TEXT("enabled=true activates the Udon behaviour"),
			 URedUdonExternLibrary::UdonBehaviourGetEnabled(Component));
	URedUdonExternLibrary::UdonBehaviourSetEnabled(Component, false);
	TestFalse(TEXT("enabled=false deactivates the Udon behaviour"),
			  URedUdonExternLibrary::UdonBehaviourGetEnabled(Component));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonParticleSystemExternTest,
	"RedUnityGame.Udon.Externs.ParticleSystem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonParticleSystemExternTest::RunTest(const FString& Parameters)
{
	const FName					  Signature = TEXT("UnityEngineParticleSystem.__get_isPlaying__SystemBoolean");
	const FRedUdonExternFunction* Function	= FRedUdonExternRegistry::Get().Find(Signature);
	TestNotNull(TEXT("ParticleSystem.isPlaying is registered"), Function);

	USceneComponent* Component = NewObject<USceneComponent>();
	Component->Deactivate();
	TestFalse(TEXT("Particle system starts inactive"),
			  URedUdonExternLibrary::ParticleSystemGetIsPlaying(Component));
	Component->Activate(true);
	TestTrue(TEXT("Active particle component is playing"),
			 URedUdonExternLibrary::ParticleSystemGetIsPlaying(Component));
	TestFalse(TEXT("Null particle system is not playing"),
			  URedUdonExternLibrary::ParticleSystemGetIsPlaying(nullptr));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonExportedEventReturnTest,
	"RedUnityGame.Udon.VM.ExportedEventOwnReturnAddress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonExportedEventReturnTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program = NewObject<URedUdonProgram>();
	FRedUdonHeapVariable& ReturnConstant = Program->InitialHeap.AddDefaulted_GetRef();
	ReturnConstant.Address = 0;
	ReturnConstant.Symbol = TEXT("__const_SystemUInt32_0");
	ReturnConstant.InitialValue.Type = ERedUdonValueType::UInt32;
	ReturnConstant.InitialValue.UInt32 = 0xFFFFFFFFu;
	FRedUdonHeapVariable& ReturnSlot = Program->InitialHeap.AddDefaulted_GetRef();
	ReturnSlot.Address = 1;
	ReturnSlot.Symbol = TEXT("__intnl_returnJump_SystemUInt32_0");
	ReturnSlot.InitialValue.Type = ERedUdonValueType::UInt32;
	Program->ExportedEvents.Add(TEXT("CheckTime"), 0);

	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Copy);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::JumpIndirect, 1);

	FRedUdonVM VM;
	TestTrue(TEXT("VM initializes"), VM.InitializeDebug(Program));
	TestTrue(TEXT("Exported method starts"), VM.StartEvent(TEXT("CheckTime")));
	TestEqual(TEXT("Host does not add a synthetic return address"), VM.GetStack().Num(), 0);
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Generated UdonSharp return epilogue completes"), VM.Continue(NoBreakpoints), ERedUdonStepResult::Halted);
	TestEqual(TEXT("Generated prologue supplies its own termination target"), VM.GetHeap()[1].UInt32, 0xFFFFFFFFu);
	TestEqual(TEXT("Balanced exported event leaves the shared stack empty"), VM.GetStack().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonVideoPlayerCallbackTest,
	"RedUnityGame.Udon.Externs.VideoPlayerCallbacks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonVideoPlayerCallbackTest::RunTest(const FString& Parameters)
{
	URedUdonProgram*	  Program	 = NewObject<URedUdonProgram>();
	FRedUdonHeapVariable& TrueValue	 = Program->InitialHeap.AddDefaulted_GetRef();
	TrueValue.Address				 = 0;
	TrueValue.Symbol				 = TEXT("trueValue");
	TrueValue.InitialValue.Type		 = ERedUdonValueType::Boolean;
	TrueValue.InitialValue.Boolean	 = true;
	FRedUdonHeapVariable& ReadyValue = Program->InitialHeap.AddDefaulted_GetRef();
	ReadyValue.Address				 = 1;
	ReadyValue.Symbol				 = TEXT("readyCalled");
	ReadyValue.InitialValue.Type	 = ERedUdonValueType::Boolean;
	Program->Symbols.Add(TEXT("trueValue"), 0);
	Program->Symbols.Add(TEXT("readyCalled"), 1);

	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	const int32 ReadyAddress = Program->ByteCode.Num();
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Copy);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_initialize"), 0);
	Program->ExportedEvents.Add(TEXT("_onVideoReady"), ReadyAddress);

	URedUdonBehaviourComponent* Receiver = NewObject<URedUdonBehaviourComponent>();
	Receiver->Program					 = Program;
	TestTrue(TEXT("Callback receiver initializes"), Receiver->BeginDebugEvent(TEXT("_initialize")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Initialization event returns"), Receiver->DebugContinue(NoBreakpoints), ERedUdonStepResult::Halted);

	URedUdonVideoPlayer* Player				 = Receiver->GetOrCreateVideoPlayer(Receiver);
	UFunction*			 MediaOpenedFunction = Player->FindFunction(TEXT("HandleMediaOpened"));
	TestNotNull(TEXT("Media opened callback is bound"), MediaOpenedFunction);
	if (MediaOpenedFunction)
	{
		struct FMediaOpenedParameters
		{
			FString OpenedUrl;
		} CallbackParameters{TEXT("test://fireworks/video.mp4")};
		Player->ProcessEvent(MediaOpenedFunction, &CallbackParameters);
	}

	FRedUdonValue CallbackValue;
	TestTrue(TEXT("Ready callback updated VM heap"), Receiver->GetProgramVariable(TEXT("readyCalled"), CallbackValue));
	TestTrue(TEXT("_onVideoReady was dispatched"), CallbackValue.Boolean);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonLocalVideoPlayerUrlFlowTest,
	"RedUnityGame.Udon.Fireworks.LocalVideoPlayerUrlFlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonLocalVideoPlayerUrlFlowTest::RunTest(const FString& Parameters)
{
	const FString ExpectedUrl = TEXT("test://fireworks/video.mp4");
	URedUdonUrl*  StaticUrl	  = NewObject<URedUdonUrl>();
	StaticUrl->Url			  = ExpectedUrl;

	URedUdonBehaviourComponent* UrlSource		  = NewObject<URedUdonBehaviourComponent>();
	FRedUdonValue&				StaticUrlVariable = UrlSource->PublicVariables.Add(TEXT("staticUrl"));
	StaticUrlVariable.Type						  = ERedUdonValueType::Object;
	StaticUrlVariable.Object					  = StaticUrl;

	URedUdonBehaviourComponent* LocalVideoPlayer = NewObject<URedUdonBehaviourComponent>();
	URedUdonBehaviourComponent* VideoManager	 = NewObject<URedUdonBehaviourComponent>();
	URedUdonProgram*			Program			 = NewObject<URedUdonProgram>();
	auto						AddVariable		 = [Program](int32 Address, FName Symbol, ERedUdonValueType Type) -> FRedUdonValue&
	{
		FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
		Variable.Address			   = Address;
		Variable.Symbol				   = Symbol;
		Variable.InitialValue.Type	   = Type;
		return Variable.InitialValue;
	};
	AddVariable(0, TEXT("urlSource"), ERedUdonValueType::Object).Object		  = UrlSource;
	AddVariable(1, TEXT("urlVariableName"), ERedUdonValueType::String).String = TEXT("staticUrl");
	AddVariable(2, TEXT("resolvedUrl"), ERedUdonValueType::Object);
	AddVariable(3, TEXT("getProgramVariableExtern"), ERedUdonValueType::String).String =
		TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__GetProgramVariable__SystemString__SystemObject");
	AddVariable(4, TEXT("videoPlayer"), ERedUdonValueType::Object).Object = LocalVideoPlayer;
	AddVariable(5, TEXT("loadUrlExtern"), ERedUdonValueType::String).String =
		TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__LoadURL__VRCSDKBaseVRCUrl__SystemVoid");

	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 2);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 3);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 4);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 2);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 5);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_start"), 0);
	VideoManager->Program = Program;

	AddExpectedError(TEXT("Cannot play test://fireworks/video.mp4"), EAutomationExpectedErrorFlags::Contains, 1);
	TestTrue(TEXT("Video Manager starts"), VideoManager->BeginDebugEvent(TEXT("_start")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Video Manager returns"), VideoManager->DebugContinue(NoBreakpoints), ERedUdonStepResult::Halted);
	URedUdonVideoPlayer* RuntimePlayer = LocalVideoPlayer->GetOrCreateVideoPlayer(LocalVideoPlayer);
	TestEqual(TEXT("URL Source value reaches Local Video Player"), RuntimePlayer->LastLoadedUrl, ExpectedUrl);
	TestNotNull(TEXT("Local Video Player owns the media player"), RuntimePlayer->GetMediaPlayer());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonPIEBreakpointTest,
	"RedUnityGame.Udon.VM.RuntimeBreakpoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonPIEBreakpointTest::RunTest(const FString& Parameters)
{
	URedUdonProgram*	  Program  = NewObject<URedUdonProgram>();
	FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
	Variable.Address			   = 0;
	Variable.Symbol				   = TEXT("value");
	Variable.InitialValue.Type	   = ERedUdonValueType::Int32;
	Variable.InitialValue.Int32	   = 42;
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_start"), 0);
	Program->SetDebugBreakpoints({0});
	URedUdonProgram* PIEOuter	= NewObject<URedUdonProgram>();
	URedUdonProgram* PIEProgram = DuplicateObject<URedUdonProgram>(Program, PIEOuter, TEXT("PIEProgramCopy"));
	TestNotNull(TEXT("PIE program duplicate"), PIEProgram);
	TestTrue(TEXT("PIE duplicate shares debug identity"), Program->HasSameDebugIdentity(PIEProgram));
	TestTrue(TEXT("PIE duplicate receives entry breakpoint"), PIEProgram && PIEProgram->GetDebugBreakpoints().Contains(0));

	URedUdonBehaviourComponent* Behaviour = NewObject<URedUdonBehaviourComponent>();
	TestTrue(TEXT("Udon behaviour auto activates by default"), Behaviour->bAutoActivate);
	Behaviour->Program = PIEProgram;
	TestTrue(TEXT("VM initializes"), Behaviour->BeginDebugEvent(TEXT("_start")));
	TestEqual(TEXT("Simulation entry breakpoint is immediate"), Behaviour->GetVM().GetInstructionPointer(), 0);
	TestTrue(TEXT("Simulation reports entry breakpoint"), Behaviour->GetVM().GetStatus().StartsWith(TEXT("Breakpoint")));
	TestEqual(
		TEXT("Simulation resume skips the already reported entry breakpoint"),
		Behaviour->DebugContinue(PIEProgram->GetDebugBreakpoints()),
		ERedUdonStepResult::Halted);
	Behaviour->StopDebugging();

	URedUdonBehaviourComponent* HitComponent = nullptr;
	int32						HitAddress	 = INDEX_NONE;
	const FDelegateHandle		Handle		 = URedUdonBehaviourComponent::OnBreakpointHit().AddLambda(
		[&HitComponent, &HitAddress](URedUdonBehaviourComponent* Component, int32 Address)
		{
			HitComponent = Component;
			HitAddress	 = Address;
		});

	TestTrue(TEXT("Runtime event starts"), Behaviour->RunEvent(TEXT("_start")));
	TestTrue(TEXT("Runtime VM remains paused"), Behaviour->IsDebugging());
	TestEqual(TEXT("Breakpoint component"), HitComponent, Behaviour);
	TestEqual(TEXT("Breakpoint address"), HitAddress, 0);
	TestEqual(TEXT("Paused before first opcode"), Behaviour->GetVM().GetInstructionPointer(), 0);
	TestEqual(TEXT("Host does not modify the stack before the first opcode"), Behaviour->GetVM().GetStack().Num(), 0);

	TestEqual(
		TEXT("Continue returns from event"),
		Behaviour->DebugContinue(PIEProgram->GetDebugBreakpoints()),
		ERedUdonStepResult::Halted);
	TestFalse(TEXT("Runtime VM leaves debug state"), Behaviour->IsDebugging());
	URedUdonBehaviourComponent::OnBreakpointHit().Remove(Handle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonBreakpointNestedEventTest,
	"RedUnityGame.Udon.VM.BreakpointNestedEvent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonBreakpointNestedEventTest::RunTest(const FString& Parameters)
{
	URedUdonBehaviourComponent* Behaviour	= NewObject<URedUdonBehaviourComponent>();
	URedUdonProgram*			Program		= NewObject<URedUdonProgram>();
	auto						AddVariable = [Program](const int32 Address, const FName Symbol, const ERedUdonValueType Type) -> FRedUdonValue&
	{
		FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
		Variable.Address			   = Address;
		Variable.Symbol				   = Symbol;
		Variable.InitialValue.Type	   = Type;
		Program->Symbols.Add(Symbol, Address);
		return Variable.InitialValue;
	};
	AddVariable(0, TEXT("self"), ERedUdonValueType::Object).Object		= Behaviour;
	AddVariable(1, TEXT("eventName"), ERedUdonValueType::String).String = TEXT("_nested");
	AddVariable(2, TEXT("sendCustomEvent"), ERedUdonValueType::String).String =
		TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__SendCustomEvent__SystemString__SystemVoid");
	AddVariable(3, TEXT("nestedWasCalled"), ERedUdonValueType::Boolean).Boolean = false;
	AddVariable(4, TEXT("trueValue"), ERedUdonValueType::Boolean).Boolean		= true;

	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 2);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	const int32 NestedAddress = Program->ByteCode.Num();
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 4);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 3);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Copy);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_start"), 0);
	Program->ExportedEvents.Add(TEXT("_nested"), NestedAddress);
	Program->SetDebugBreakpoints({0});
	Behaviour->Program = Program;

	TestTrue(TEXT("Runtime start event reaches its entry breakpoint"), Behaviour->BeginDebugEvent(TEXT("_start")));
	TestTrue(TEXT("Behaviour is paused at the breakpoint"), Behaviour->IsDebugging());
	TestEqual(TEXT("Continue completes the interrupted synchronous event"),
			  Behaviour->DebugContinue(Program->GetDebugBreakpoints()),
			  ERedUdonStepResult::Halted);
	FRedUdonValue NestedWasCalled;
	TestTrue(TEXT("Nested event result is readable"), Behaviour->GetProgramVariable(TEXT("nestedWasCalled"), NestedWasCalled));
	TestTrue(TEXT("SendCustomEvent still executes while continuing from a breakpoint"), NestedWasCalled.Boolean);
	TestEqual(TEXT("Nested event preserves shared-stack balance"), Behaviour->GetVM().GetStack().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonEventHistoryTest,
	"RedUnityGame.Udon.VM.EventHistory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonEventHistoryTest::RunTest(const FString& Parameters)
{
	URedUdonBehaviourComponent* Behaviour	  = NewObject<URedUdonBehaviourComponent>();
	URedUdonProgram*			Program		  = NewObject<URedUdonProgram>();
	const int32					UpdateAddress = Program->ByteCode.Num();
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	const int32 DelayedAddress = Program->ByteCode.Num();
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	const int32 QueuedAddress = Program->ByteCode.Num();
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFCu);
	Program->ExportedEvents.Add(TEXT("_update"), UpdateAddress);
	Program->ExportedEvents.Add(TEXT("_delayed"), DelayedAddress);
	Program->ExportedEvents.Add(TEXT("_queued"), QueuedAddress);
	Behaviour->Program = Program;

	TestTrue(TEXT("VM initializes for history test"), Behaviour->BeginDebugEvent(TEXT("_update")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Initialization event completes"), Behaviour->DebugContinue(NoBreakpoints), ERedUdonStepResult::Halted);
	Behaviour->ClearEventHistory();

	Behaviour->TickForAutomation(1.0f / 60.0f);
	Behaviour->TickForAutomation(1.0f / 60.0f);
	Behaviour->TickForAutomation(1.0f / 60.0f);
	TArray<FRedUdonEventTraceEntry> History;
	Behaviour->GetEventHistorySnapshot(History);
	const FRedUdonEventTraceEntry* TickEntry = History.FindByPredicate([](const FRedUdonEventTraceEntry& Entry)
																	   { return Entry.EventName == TEXT("_update") && Entry.Source == ERedUdonEventDispatchSource::Tick; });
	TestNotNull(TEXT("Tick event is recorded"), TickEntry);
	if (TickEntry)
	{
		TestEqual(TEXT("Successful tick calls are aggregated"), TickEntry->InvocationCount, 3);
		TestEqual(TEXT("Aggregated tick is completed"), TickEntry->State, ERedUdonEventTraceState::Completed);
	}

	Behaviour->SendCustomEventDelayedFrames(TEXT("_delayed"), 2);
	Behaviour->TickForAutomation(1.0f / 60.0f);
	Behaviour->GetEventHistorySnapshot(History);
	const FRedUdonEventTraceEntry* DelayedEntry = History.FindByPredicate([](const FRedUdonEventTraceEntry& Entry)
																		  { return Entry.EventName == TEXT("_delayed"); });
	TestNotNull(TEXT("Delayed event is visible while pending"), DelayedEntry);
	if (DelayedEntry)
	{
		TestEqual(TEXT("Delayed event remains delayed after one frame"), DelayedEntry->State, ERedUdonEventTraceState::Delayed);
		TestEqual(TEXT("Delayed frame countdown is visible"), DelayedEntry->RemainingFrames, 1);
	}
	Behaviour->TickForAutomation(1.0f / 60.0f);
	Behaviour->GetEventHistorySnapshot(History);
	DelayedEntry = History.FindByPredicate([](const FRedUdonEventTraceEntry& Entry)
										   { return Entry.EventName == TEXT("_delayed"); });
	TestTrue(TEXT("Delayed event completes when countdown reaches zero"),
			 DelayedEntry && DelayedEntry->State == ERedUdonEventTraceState::Completed);

	Program->SetDebugBreakpoints({UpdateAddress});
	TestTrue(TEXT("Update pauses at its entry breakpoint"), Behaviour->RunEvent(TEXT("_update")));
	TestTrue(TEXT("Behaviour is debugging"), Behaviour->IsDebugging());
	TestTrue(TEXT("Event sent while paused is accepted into the queue"), Behaviour->SendCustomEvent(TEXT("_queued")));
	Behaviour->GetEventHistorySnapshot(History);
	const FRedUdonEventTraceEntry* QueuedEntry = History.FindByPredicate([](const FRedUdonEventTraceEntry& Entry)
																		 { return Entry.EventName == TEXT("_queued"); });
	TestTrue(TEXT("Queued event is visible while VM is paused"),
			 QueuedEntry && QueuedEntry->State == ERedUdonEventTraceState::Queued);
	TestEqual(TEXT("Continue completes the paused event and drains its queue"),
			  Behaviour->DebugContinue(Program->GetDebugBreakpoints()),
			  ERedUdonStepResult::Halted);
	Behaviour->GetEventHistorySnapshot(History);
	QueuedEntry = History.FindByPredicate([](const FRedUdonEventTraceEntry& Entry)
										  { return Entry.EventName == TEXT("_queued"); });
	TestTrue(TEXT("Queued event completes after Continue"),
			 QueuedEntry && QueuedEntry->State == ERedUdonEventTraceState::Completed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonBreakpointSourcesTest,
	"RedUnityGame.Udon.VM.BreakpointSources",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonBreakpointSourcesTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program = NewObject<URedUdonProgram>();
	Program->ByteCode		 = {0x52, 0x55, 0x44, 0x4F, 0x4E, 0x42, 0x50};
	Program->SetDebugBreakpoints({8, 16});
	Program->SetMCPDebugBreakpoints({16, 24});

	TestTrue(TEXT("Editor breakpoint is active"), Program->GetDebugBreakpoints().Contains(8));
	TestTrue(TEXT("Shared Editor and MCP breakpoint is active"), Program->GetDebugBreakpoints().Contains(16));
	TestTrue(TEXT("MCP breakpoint is active"), Program->GetDebugBreakpoints().Contains(24));
	TestEqual(TEXT("Sources are merged without duplicates"), Program->GetDebugBreakpoints().Num(), 3);

	Program->SetDebugBreakpointEnabled(16, false);
	TestFalse(TEXT("Disabled breakpoint is excluded from VM set"), Program->GetDebugBreakpoints().Contains(16));
	TestTrue(TEXT("Disabled breakpoint remains in Editor source"), Program->GetEditorDebugBreakpoints().Contains(16));
	TestTrue(TEXT("Disabled breakpoint remains in MCP source"), Program->GetMCPDebugBreakpoints().Contains(16));

	Program->SetMCPDebugBreakpoints({});
	TestTrue(TEXT("Reset MCP preserves Editor breakpoint"), Program->GetDebugBreakpoints().Contains(8));
	TestFalse(TEXT("Reset MCP removes MCP-only breakpoint"), Program->GetDebugBreakpoints().Contains(24));
	TestFalse(TEXT("Shared disabled breakpoint stays disabled while Editor owns it"), Program->GetDebugBreakpoints().Contains(16));

	Program->SetDebugBreakpointEnabled(16, true);
	TestTrue(TEXT("Breakpoint can be re-enabled"), Program->GetDebugBreakpoints().Contains(16));

	URedUdonProgram* OtherProgram = NewObject<URedUdonProgram>();
	OtherProgram->ByteCode		  = {0x52, 0x55, 0x44, 0x4F, 0x4E, 0x42, 0x50, 0x32};
	OtherProgram->SetDebugBreakpoints({32});
	OtherProgram->SetMCPDebugBreakpoints({40});
	Program->SetMCPDebugBreakpoints({24});
	URedUdonProgram::ClearAllMCPDebugBreakpoints();
	TestTrue(TEXT("Global MCP reset preserves Editor breakpoints"), OtherProgram->GetDebugBreakpoints().Contains(32));
	TestFalse(TEXT("Global MCP reset clears every MCP breakpoint"), OtherProgram->GetDebugBreakpoints().Contains(40));
	TestFalse(TEXT("Global MCP reset also clears first program"), Program->GetDebugBreakpoints().Contains(24));
	URedUdonProgram::ClearAllEditorDebugBreakpoints();
	TestTrue(TEXT("Global Editor reset clears every Editor breakpoint"), OtherProgram->GetDebugBreakpoints().IsEmpty());
	TestTrue(TEXT("Global Editor reset also clears first program"), Program->GetDebugBreakpoints().IsEmpty());

	Program->SetDebugBreakpoints({});
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonInstructionLimitTest,
	"RedUnityGame.Udon.VM.InstructionLimitIsNotBreakpoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonInstructionLimitTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program = NewObject<URedUdonProgram>();
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0);
	Program->ExportedEvents.Add(TEXT("_start"), 0);
	FRedUdonVM VM;
	TestTrue(TEXT("Infinite-loop test VM initializes"), VM.InitializeDebug(Program));
	TestTrue(TEXT("Infinite-loop event starts"), VM.StartEvent(TEXT("_start")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(
		TEXT("Instruction budget has its own result"),
		VM.Continue(NoBreakpoints, 4),
		ERedUdonStepResult::InstructionLimit);
	TestTrue(TEXT("Instruction limit does not masquerade as breakpoint"), !VM.GetStatus().StartsWith(TEXT("Breakpoint")));

	FRedUdonVM WatchdogVM;
	TestTrue(TEXT("Watchdog VM initializes"), WatchdogVM.InitializeDebug(Program));
	TestTrue(TEXT("Watchdog event starts"), WatchdogVM.StartEvent(TEXT("_start")));
	WatchdogVM.SetExecutionStartTimeForAutomation(FPlatformTime::Seconds() - 11.0);
	if (!FPlatformMisc::IsDebuggerPresent())
	{
		TestEqual(TEXT("Wall-time watchdog halts a long-running branch"), WatchdogVM.Step(), ERedUdonStepResult::Error);
		TestTrue(TEXT("Wall-time watchdog reports the ten-second limit"), WatchdogVM.GetStatus().Contains(TEXT("10.0 seconds")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonValueStackGrowthTest,
	"RedUnityGame.Udon.VM.ValueStackGrowsDynamically",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonValueStackGrowthTest::RunTest(const FString& Parameters)
{
	URedUdonProgram*	  Program = NewObject<URedUdonProgram>();
	FRedUdonHeapVariable& Value	  = Program->InitialHeap.AddDefaulted_GetRef();
	Value.Address				  = 0;
	Value.Symbol				  = TEXT("returnAddress");
	Value.InitialValue.Type		  = ERedUdonValueType::UInt32;
	Value.InitialValue.UInt32	  = 0xFFFFFFFFu;
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0);
	Program->ExportedEvents.Add(TEXT("_start"), 0);

	FRedUdonVM VM;
	TestTrue(TEXT("Stack-overflow test VM initializes"), VM.InitializeDebug(Program));
	TestTrue(TEXT("Stack-overflow event starts"), VM.StartEvent(TEXT("_start")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Instruction budget stops the unbalanced loop"), VM.Continue(NoBreakpoints, 10000), ERedUdonStepResult::InstructionLimit);
	TestEqual(TEXT("Value stack grows beyond the former fixed limit"), VM.GetStack().Num(), 5000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonStrictOperandValidationTest,
	"RedUnityGame.Udon.VM.StrictOperandValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonStrictOperandValidationTest::RunTest(const FString& Parameters)
{
	static const TSet<int32> NoBreakpoints;
	auto RunInvalidProgram = [](URedUdonProgram* Program) -> FRedUdonVM
	{
		Program->ExportedEvents.Add(TEXT("_test"), 0);
		FRedUdonVM VM;
		VM.InitializeDebug(Program);
		VM.StartEvent(TEXT("_test"));
		VM.Continue(NoBreakpoints);
		return VM;
	};

	URedUdonProgram* WrongCondition = NewObject<URedUdonProgram>();
	FRedUdonHeapVariable& Condition = WrongCondition->InitialHeap.AddDefaulted_GetRef();
	Condition.Address = 0;
	Condition.InitialValue.Type = ERedUdonValueType::Int32;
	FRedUdonVMTestPrivate::AppendInstruction(WrongCondition->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(WrongCondition->ByteCode, ERedUdonOpcode::JumpIfFalse, 0);
	FRedUdonVM ConditionVM = RunInvalidProgram(WrongCondition);
	TestTrue(TEXT("JUMP_IF_FALSE rejects a non-Boolean heap variable"), ConditionVM.IsHalted());
	TestTrue(TEXT("JUMP_IF_FALSE reports the expected type"), ConditionVM.GetStatus().Contains(TEXT("System.Boolean")));

	URedUdonProgram* WrongIndirect = NewObject<URedUdonProgram>();
	FRedUdonHeapVariable& Indirect = WrongIndirect->InitialHeap.AddDefaulted_GetRef();
	Indirect.Address = 0;
	Indirect.InitialValue.Type = ERedUdonValueType::Int32;
	FRedUdonVMTestPrivate::AppendInstruction(WrongIndirect->ByteCode, ERedUdonOpcode::JumpIndirect, 0);
	FRedUdonVM IndirectVM = RunInvalidProgram(WrongIndirect);
	TestTrue(TEXT("JUMP_INDIRECT rejects a non-UInt32 heap variable"), IndirectVM.GetStatus().Contains(TEXT("System.UInt32")));

	URedUdonProgram* WrongExtern = NewObject<URedUdonProgram>();
	FRedUdonHeapVariable& Extern = WrongExtern->InitialHeap.AddDefaulted_GetRef();
	Extern.Address = 0;
	Extern.InitialValue.Type = ERedUdonValueType::Int32;
	FRedUdonVMTestPrivate::AppendInstruction(WrongExtern->ByteCode, ERedUdonOpcode::Extern, 0);
	FRedUdonVM ExternVM = RunInvalidProgram(WrongExtern);
	TestTrue(TEXT("EXTERN rejects a non-String heap variable"), ExternVM.GetStatus().Contains(TEXT("System.String")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonJumpAndCopyValidationTest,
	"RedUnityGame.Udon.VM.JumpAndCopyValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonJumpAndCopyValidationTest::RunTest(const FString& Parameters)
{
	static const TSet<int32> NoBreakpoints;
	URedUdonProgram* Misaligned = NewObject<URedUdonProgram>();
	FRedUdonVMTestPrivate::AppendInstruction(Misaligned->ByteCode, ERedUdonOpcode::Jump, 2);
	Misaligned->ExportedEvents.Add(TEXT("_test"), 0);
	FRedUdonVM JumpVM;
	TestTrue(TEXT("Misaligned-jump VM initializes"), JumpVM.InitializeDebug(Misaligned));
	TestTrue(TEXT("Misaligned-jump event starts"), JumpVM.StartEvent(TEXT("_test")));
	TestEqual(TEXT("Misaligned jump is a VM error"), JumpVM.Continue(NoBreakpoints), ERedUdonStepResult::Error);
	TestTrue(TEXT("Misaligned jump is diagnosed"), JumpVM.GetStatus().Contains(TEXT("Unaligned jump address")));

	URedUdonProgram* UninitializedCopy = NewObject<URedUdonProgram>();
	UninitializedCopy->Symbols.Add(TEXT("source"), 0);
	UninitializedCopy->Symbols.Add(TEXT("destination"), 1);
	FRedUdonVMTestPrivate::AppendInstruction(UninitializedCopy->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(UninitializedCopy->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(UninitializedCopy->ByteCode, ERedUdonOpcode::Copy);
	UninitializedCopy->ExportedEvents.Add(TEXT("_test"), 0);
	FRedUdonVM CopyVM;
	TestTrue(TEXT("Uninitialized-copy VM initializes"), CopyVM.InitializeDebug(UninitializedCopy));
	TestTrue(TEXT("Uninitialized-copy event starts"), CopyVM.StartEvent(TEXT("_test")));
	TestEqual(TEXT("Uninitialized COPY is a VM error"), CopyVM.Continue(NoBreakpoints), ERedUdonStepResult::Error);
	TestTrue(TEXT("Uninitialized COPY is diagnosed"), CopyVM.GetStatus().Contains(TEXT("uninitialized")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonProgramFormatValidationTest,
	"RedUnityGame.Udon.VM.ProgramFormatValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonProgramFormatValidationTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* IdentifierProgram = NewObject<URedUdonProgram>();
	IdentifierProgram->InstructionSetIdentifier = TEXT("OTHER");
	FRedUdonVM IdentifierVM;
	TestFalse(TEXT("Unknown instruction-set identifier is rejected"), IdentifierVM.InitializeDebug(IdentifierProgram));
	TestTrue(TEXT("Identifier failure is persistent"), IdentifierVM.IsHalted());

	URedUdonProgram* VersionProgram = NewObject<URedUdonProgram>();
	VersionProgram->InstructionSetVersion = 2;
	FRedUdonVM VersionVM;
	TestFalse(TEXT("Future instruction-set version is rejected"), VersionVM.InitializeDebug(VersionProgram));
	TestTrue(TEXT("Version failure is diagnosed"), VersionVM.GetStatus().Contains(TEXT("version 2")));

	URedUdonProgram* OpcodeProgram = NewObject<URedUdonProgram>();
	FRedUdonVMTestPrivate::AppendBigEndianUInt32(OpcodeProgram->ByteCode, 3);
	FRedUdonVM OpcodeVM;
	TestFalse(TEXT("Unknown opcode is rejected while loading the program"), OpcodeVM.InitializeDebug(OpcodeProgram));
	TestTrue(TEXT("Invalid bytecode failure is diagnosed"), OpcodeVM.GetStatus().Contains(TEXT("invalid or truncated bytecode")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonDateTimeStackTest,
	"RedUnityGame.Udon.VM.DateTimeUtcNowStackBalance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonDateTimeStackTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program = NewObject<URedUdonProgram>();
	auto AddValue = [Program](int32 Address, ERedUdonValueType Type) -> FRedUdonValue&
	{
		FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
		Variable.Address = Address;
		Variable.InitialValue.Type = Type;
		return Variable.InitialValue;
	};
	AddValue(0, ERedUdonValueType::Int64);
	AddValue(1, ERedUdonValueType::Int64);
	AddValue(2, ERedUdonValueType::String).String = TEXT("SystemDateTime.__get_UtcNow__SystemDateTime");
	AddValue(3, ERedUdonValueType::String).String = TEXT("SystemDateTime.__get_Ticks__SystemInt64");
	AddValue(4, ERedUdonValueType::UInt32).UInt32 = 0xFFFFFFFFu;
	AddValue(5, ERedUdonValueType::UInt32);
	AddValue(6, ERedUdonValueType::Double).Double = 1.5;
	AddValue(7, ERedUdonValueType::Double);
	AddValue(8, ERedUdonValueType::Double);
	AddValue(9, ERedUdonValueType::String).String = TEXT("SystemTimeSpan.__FromHours__SystemDouble__SystemTimeSpan");
	AddValue(10, ERedUdonValueType::String).String = TEXT("SystemTimeSpan.__get_TotalMilliseconds__SystemDouble");

	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 4);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 5);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Copy);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 2);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 3);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 6);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 7);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 9);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 7);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 8);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 10);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::JumpIndirect, 5);
	Program->ExportedEvents.Add(TEXT("_test"), 0);

	FRedUdonVM VM;
	TestTrue(TEXT("DateTime VM initializes"), VM.InitializeDebug(Program));
	TestTrue(TEXT("DateTime event starts"), VM.StartEvent(TEXT("_test")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("DateTime event returns"), VM.Continue(NoBreakpoints), ERedUdonStepResult::Halted);
	TestTrue(TEXT("UtcNow produces ticks"), VM.GetHeap()[0].Int64 > 0);
	TestEqual(TEXT("get_Ticks preserves the DateTime ticks"), VM.GetHeap()[1].Int64, VM.GetHeap()[0].Int64);
	TestEqual(TEXT("TimeSpan.FromHours preserves total milliseconds"), VM.GetHeap()[8].Double, 5400000.0);
	TestEqual(TEXT("DateTime calls preserve stack balance"), VM.GetStack().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonFireworksConvertIntrinsicTest,
	"RedUnityGame.Udon.VM.FireworksConvertIntrinsics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonFireworksConvertIntrinsicTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program = NewObject<URedUdonProgram>();
	auto AddValue = [Program](int32 Address, const FRedUdonValue& Value)
	{
		FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
		Variable.Address = Address;
		Variable.InitialValue = Value;
	};
	FRedUdonValue FloatInput;
	FloatInput.Type = ERedUdonValueType::Float;
	FloatInput.Float = 1.25f;
	AddValue(0, FloatInput);
	FRedUdonValue DoubleResult;
	DoubleResult.Type = ERedUdonValueType::Double;
	AddValue(1, DoubleResult);
	FRedUdonValue ToDouble;
	ToDouble.Type = ERedUdonValueType::String;
	ToDouble.String = TEXT("SystemConvert.__ToDouble__SystemSingle__SystemDouble");
	AddValue(2, ToDouble);
	FRedUdonValue DoubleInput;
	DoubleInput.Type = ERedUdonValueType::Double;
	DoubleInput.Double = 2.5;
	AddValue(3, DoubleInput);
	FRedUdonValue IntResult;
	IntResult.Type = ERedUdonValueType::Int32;
	AddValue(4, IntResult);
	FRedUdonValue ToInt32;
	ToInt32.Type = ERedUdonValueType::String;
	ToInt32.String = TEXT("SystemConvert.__ToInt32__SystemDouble__SystemInt32");
	AddValue(5, ToInt32);
	URedUdonBoxedValue* Boxed = NewObject<URedUdonBoxedValue>(Program);
	Boxed->Value.Type = ERedUdonValueType::Int32;
	Boxed->Value.Int32 = 42;
	FRedUdonValue ObjectInput;
	ObjectInput.Type = ERedUdonValueType::Object;
	ObjectInput.Object = Boxed;
	AddValue(6, ObjectInput);
	FRedUdonValue Int64Result;
	Int64Result.Type = ERedUdonValueType::Int64;
	AddValue(7, Int64Result);
	FRedUdonValue ToInt64;
	ToInt64.Type = ERedUdonValueType::String;
	ToInt64.String = TEXT("SystemConvert.__ToInt64__SystemObject__SystemInt64");
	AddValue(8, ToInt64);
	FRedUdonValue DoubleInt64Result;
	DoubleInt64Result.Type = ERedUdonValueType::Int64;
	AddValue(9, DoubleInt64Result);
	FRedUdonValue DoubleToInt64;
	DoubleToInt64.Type = ERedUdonValueType::String;
	DoubleToInt64.String = TEXT("SystemConvert.__ToInt64__SystemDouble__SystemInt64");
	AddValue(10, DoubleToInt64);

	for (const TTuple<uint32, uint32, uint32>& Call : {
		TTuple<uint32, uint32, uint32>(0, 1, 2),
		TTuple<uint32, uint32, uint32>(3, 4, 5),
		TTuple<uint32, uint32, uint32>(6, 7, 8),
		TTuple<uint32, uint32, uint32>(3, 9, 10)})
	{
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, Call.Get<0>());
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, Call.Get<1>());
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, Call.Get<2>());
	}
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFFu);
	Program->ExportedEvents.Add(TEXT("_test"), 0);
	FRedUdonVM VM;
	TestTrue(TEXT("Fireworks Convert VM initializes"), VM.InitializeDebug(Program));
	TestTrue(TEXT("Fireworks Convert event starts"), VM.StartEvent(TEXT("_test")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Fireworks Convert event returns"), VM.Continue(NoBreakpoints), ERedUdonStepResult::Halted);
	TestEqual(TEXT("ToDouble keeps a Double result"), VM.GetHeap()[1].Type, ERedUdonValueType::Double);
	TestEqual(TEXT("ToDouble converts Single"), VM.GetHeap()[1].Double, 1.25);
	TestEqual(TEXT("ToInt32 uses midpoint-to-even rounding"), VM.GetHeap()[4].Int32, 2);
	TestEqual(TEXT("Object conversion unwraps a boxed numeric value"), VM.GetHeap()[7].Int64, static_cast<int64>(42));
	TestEqual(TEXT("ToInt64 from Double uses midpoint-to-even rounding"), VM.GetHeap()[9].Int64, static_cast<int64>(2));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonFireworksNumericIntrinsicTest,
	"RedUnityGame.Udon.VM.FireworksNumericIntrinsics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonFireworksNumericIntrinsicTest::RunTest(const FString& Parameters)
{
	static const TSet<int32> NoBreakpoints;
	auto RunBinary = [this](const TCHAR* Signature, const FRedUdonValue& A, const FRedUdonValue& B) -> FRedUdonValue
	{
		URedUdonProgram* Program = NewObject<URedUdonProgram>();
		auto AddValue = [Program](int32 Address, const FRedUdonValue& Value)
		{
			FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
			Variable.Address = Address;
			Variable.InitialValue = Value;
		};
		AddValue(0, A);
		AddValue(1, B);
		FRedUdonValue Result;
		AddValue(2, Result);
		FRedUdonValue Extern;
		Extern.Type = ERedUdonValueType::String;
		Extern.String = Signature;
		AddValue(3, Extern);
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 2);
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 3);
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFFu);
		Program->ExportedEvents.Add(TEXT("_test"), 0);
		FRedUdonVM VM;
		TestTrue(FString::Printf(TEXT("%s initializes"), Signature), VM.InitializeDebug(Program));
		TestTrue(FString::Printf(TEXT("%s starts"), Signature), VM.StartEvent(TEXT("_test")));
		TestEqual(FString::Printf(TEXT("%s returns"), Signature), VM.Continue(NoBreakpoints), ERedUdonStepResult::Halted);
		return VM.GetHeap()[2];
	};

	FRedUdonValue IntA;
	IntA.Type = ERedUdonValueType::Int32;
	IntA.Int32 = 7;
	FRedUdonValue IntB = IntA;
	IntB.Int32 = 2;
	TestEqual(TEXT("Fireworks Int32 division truncates"), RunBinary(TEXT("SystemInt32.__op_Division__SystemInt32_SystemInt32__SystemInt32"), IntA, IntB).Int32, 3);
	TestEqual(TEXT("Fireworks Int32 left shift works"), RunBinary(TEXT("SystemInt32.__op_LeftShift__SystemInt32_SystemInt32__SystemInt32"), IntA, IntB).Int32, 28);
	TestTrue(TEXT("Int32 inequality works"), RunBinary(TEXT("SystemInt32.__op_Inequality__SystemInt32_SystemInt32__SystemBoolean"), IntA, IntB).Boolean);

	FRedUdonValue Int64A;
	Int64A.Type = ERedUdonValueType::Int64;
	Int64A.Int64 = 9;
	FRedUdonValue Int64B = Int64A;
	Int64B.Int64 = 2;
	TestEqual(TEXT("Fireworks Int64 division truncates"), RunBinary(TEXT("SystemInt64.__op_Division__SystemInt64_SystemInt64__SystemInt64"), Int64A, Int64B).Int64, static_cast<int64>(4));
	TestTrue(TEXT("Int64 inequality works"), RunBinary(TEXT("SystemInt64.__op_Inequality__SystemInt64_SystemInt64__SystemBoolean"), Int64A, Int64B).Boolean);
	Int64A.Int64 = 9007199254740993LL;
	Int64B.Int64 = 3;
	TestEqual(TEXT("Int64 multiplication preserves values above 2^53"), RunBinary(TEXT("SystemInt64.__op_Multiplication__SystemInt64_SystemInt64__SystemInt64"), Int64A, Int64B).Int64, 27021597764222979LL);

	FRedUdonValue FloatA;
	FloatA.Type = ERedUdonValueType::Float;
	FloatA.Float = 7.5f;
	FRedUdonValue FloatB = FloatA;
	FloatB.Float = 2.5f;
	TestEqual(TEXT("Fireworks Single division works"), RunBinary(TEXT("SystemSingle.__op_Division__SystemSingle_SystemSingle__SystemSingle"), FloatA, FloatB).Float, 3.0f);

	FRedUdonValue BoolTrue;
	BoolTrue.Type = ERedUdonValueType::Boolean;
	BoolTrue.Boolean = true;
	FRedUdonValue BoolFalse = BoolTrue;
	BoolFalse.Boolean = false;
	TestTrue(TEXT("Boolean inequality works"), RunBinary(TEXT("SystemBoolean.__op_Inequality__SystemBoolean_SystemBoolean__SystemBoolean"), BoolTrue, BoolFalse).Boolean);
	TestTrue(TEXT("Boolean logical OR works"), RunBinary(TEXT("SystemBoolean.__op_LogicalOr__SystemBoolean_SystemBoolean__SystemBoolean"), BoolTrue, BoolFalse).Boolean);
	TestTrue(TEXT("Boolean conditional XOR works"), RunBinary(TEXT("SystemBoolean.__op_ConditionalXor__SystemBoolean_SystemBoolean__SystemBoolean"), BoolTrue, BoolFalse).Boolean);
	TestFalse(TEXT("Boolean logical AND works"), RunBinary(TEXT("SystemBoolean.__op_LogicalAnd__SystemBoolean_SystemBoolean__SystemBoolean"), BoolTrue, BoolFalse).Boolean);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonIntrinsicManifestAndMathTest,
	"RedUnityGame.Udon.VM.IntrinsicManifestAndMath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonIntrinsicManifestAndMathTest::RunTest(const FString& Parameters)
{
	int32 SupportedSDKSignatureCount = 0;
	int32 ArityMismatchCount = 0;
	for (const FRedUdonSDKSystemExternTestEntry& Entry : GRedUdonSDKSystemExterns)
	{
		const FName Signature(Entry.Signature);
		if (FRedUdonVM::IsIntrinsicExtern(Signature))
		{
			++SupportedSDKSignatureCount;
			ArityMismatchCount += FRedUdonVM::GetIntrinsicExternParameterCount(Signature) == Entry.Arity ? 0 : 1;
		}
	}
	TestEqual(TEXT("Generated SDK 3.10.3 System manifest size"), static_cast<int32>(UE_ARRAY_COUNT(GRedUdonSDKSystemExterns)), 3141);
	TestTrue(TEXT("Generated SDK manifest contains the supported runtime subset"), SupportedSDKSignatureCount > 0);
	TestEqual(TEXT("Every supported SDK intrinsic has its original wrapper arity"), ArityMismatchCount, 0);

	TestEqual(
		TEXT("SDK manifest exposes exact Convert.ToInt64(Double) arity"),
		FRedUdonVM::GetSDKSystemExternParameterCount(TEXT("SystemConvert.__ToInt64__SystemDouble__SystemInt64")),
		2);
	TestEqual(
		TEXT("SDK manifest contains unsupported functions without marking them intrinsic"),
		FRedUdonVM::GetSDKSystemExternParameterCount(TEXT("SystemMath.__Acos__SystemDouble__SystemDouble")),
		2);
	TestFalse(
		TEXT("SDK-known unsupported functions are not runtime intrinsics"),
		FRedUdonVM::IsIntrinsicExtern(TEXT("SystemMath.__Acos__SystemDouble__SystemDouble")));
	TestEqual(
		TEXT("SDK manifest exposes exact Math.Pow arity"),
		FRedUdonVM::GetIntrinsicExternParameterCount(TEXT("SystemMath.__Pow__SystemDouble_SystemDouble__SystemDouble")),
		3);
	TestFalse(
		TEXT("Unknown SystemMath functions are not reported as intrinsic"),
		FRedUdonVM::IsIntrinsicExtern(TEXT("SystemMath.__DefinitelyNotAnSDKFunction__SystemDouble")));

	static const TSet<int32> NoBreakpoints;
	auto RunMath = [this](const TCHAR* Signature, const TArray<FRedUdonValue>& Inputs) -> FRedUdonValue
	{
		URedUdonProgram* Program = NewObject<URedUdonProgram>();
		auto AddValue = [Program](int32 Address, const FRedUdonValue& Value)
		{
			FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
			Variable.Address = Address;
			Variable.InitialValue = Value;
		};
		for (int32 Index = 0; Index < Inputs.Num(); ++Index)
		{
			AddValue(Index, Inputs[Index]);
			FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, Index);
		}
		const int32 ResultAddress = Inputs.Num();
		AddValue(ResultAddress, FRedUdonValue());
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, ResultAddress);
		FRedUdonValue Extern;
		Extern.Type = ERedUdonValueType::String;
		Extern.String = Signature;
		AddValue(ResultAddress + 1, Extern);
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, ResultAddress + 1);
		FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFFu);
		Program->ExportedEvents.Add(TEXT("_test"), 0);

		FRedUdonVM VM;
		TestTrue(FString::Printf(TEXT("%s initializes"), Signature), VM.InitializeDebug(Program));
		TestTrue(FString::Printf(TEXT("%s starts"), Signature), VM.StartEvent(TEXT("_test")));
		TestEqual(FString::Printf(TEXT("%s returns"), Signature), VM.Continue(NoBreakpoints), ERedUdonStepResult::Halted);
		return VM.GetHeap()[ResultAddress];
	};

	FRedUdonValue IntA;
	IntA.Type = ERedUdonValueType::Int32;
	IntA.Int32 = 7;
	FRedUdonValue IntB = IntA;
	IntB.Int32 = 2;
	TestEqual(
		TEXT("Math.Min(Int32)"),
		RunMath(TEXT("SystemMath.__Min__SystemInt32_SystemInt32__SystemInt32"), {IntA, IntB}).Int32,
		2);
	TestEqual(
		TEXT("Math.Max(Int32)"),
		RunMath(TEXT("SystemMath.__Max__SystemInt32_SystemInt32__SystemInt32"), {IntA, IntB}).Int32,
		7);

	FRedUdonValue DoubleA;
	DoubleA.Type = ERedUdonValueType::Double;
	DoubleA.Double = 2.5;
	FRedUdonValue DoubleB = DoubleA;
	DoubleB.Double = 3.0;
	TestEqual(
		TEXT("Math.Round uses midpoint-to-even"),
		RunMath(TEXT("SystemMath.__Round__SystemDouble__SystemDouble"), {DoubleA}).Double,
		2.0);
	TestEqual(
		TEXT("Math.Pow(Double)"),
		RunMath(TEXT("SystemMath.__Pow__SystemDouble_SystemDouble__SystemDouble"), {DoubleA, DoubleB}).Double,
		15.625);

	URedUdonProgram* UnknownProgram = NewObject<URedUdonProgram>();
	FRedUdonHeapVariable& UnknownExtern = UnknownProgram->InitialHeap.AddDefaulted_GetRef();
	UnknownExtern.Address = 0;
	UnknownExtern.InitialValue.Type = ERedUdonValueType::String;
	UnknownExtern.InitialValue.String = TEXT("SystemMath.__DefinitelyNotAnSDKFunction__SystemDouble");
	FRedUdonVMTestPrivate::AppendInstruction(UnknownProgram->ByteCode, ERedUdonOpcode::Extern, 0);
	UnknownProgram->ExportedEvents.Add(TEXT("_test"), 0);
	FRedUdonVM UnknownVM;
	TestTrue(TEXT("Unknown intrinsic program initializes"), UnknownVM.InitializeDebug(UnknownProgram));
	TestTrue(TEXT("Unknown intrinsic event starts"), UnknownVM.StartEvent(TEXT("_test")));
	TestEqual(TEXT("Unknown intrinsic fails instead of using a fallback"), UnknownVM.Continue(NoBreakpoints), ERedUdonStepResult::Error);
	TestTrue(TEXT("Unknown intrinsic reports Unknown EXTERN"), UnknownVM.GetStatus().Contains(TEXT("Unknown EXTERN")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonIntrinsicSemanticsTest,
	"RedUnityGame.Udon.VM.IntrinsicSemantics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonIntrinsicSemanticsTest::RunTest(const FString& Parameters)
{
	FRedUdonValue IntMax;
	IntMax.Type = ERedUdonValueType::Int32;
	IntMax.Int32 = MAX_int32;
	FRedUdonValue One = IntMax;
	One.Int32 = 1;
	FRedUdonValue Result;
	FString Status;
	TestEqual(
		TEXT("Int32 unchecked addition completes"),
		FRedUdonVMTestPrivate::RunIntrinsic(TEXT("SystemInt32.__op_Addition__SystemInt32_SystemInt32__SystemInt32"), {IntMax, One}, Result, Status),
		ERedUdonStepResult::Halted);
	TestEqual(TEXT("Int32 unchecked addition wraps"), Result.Int32, MIN_int32);

	FRedUdonValue NullString;
	FRedUdonValue EmptyString;
	EmptyString.Type = ERedUdonValueType::String;
	TestEqual(
		TEXT("String null equality completes"),
		FRedUdonVMTestPrivate::RunIntrinsic(TEXT("SystemString.__op_Equality__SystemString_SystemString__SystemBoolean"), {NullString, EmptyString}, Result, Status),
		ERedUdonStepResult::Halted);
	TestFalse(TEXT("Null string differs from empty string"), Result.Boolean);
	FRedUdonValue Text = EmptyString;
	Text.String = TEXT("value");
	TestEqual(
		TEXT("String null concatenation completes"),
		FRedUdonVMTestPrivate::RunIntrinsic(TEXT("SystemString.__op_Addition__SystemString_SystemString__SystemString"), {NullString, Text}, Result, Status),
		ERedUdonStepResult::Halted);
	TestEqual(TEXT("String concatenation treats null as empty"), Result.String, FString(TEXT("value")));
	FRedUdonValue Format = Text;
	Format.String = TEXT("{{{0,5:D3}}}");
	FRedUdonValue Seven = One;
	Seven.Int32 = 7;
	TestEqual(
		TEXT("Composite string formatting completes"),
		FRedUdonVMTestPrivate::RunIntrinsic(TEXT("SystemString.__Format__SystemString_SystemObject__SystemString"), {Format, Seven}, Result, Status),
		ERedUdonStepResult::Halted);
	TestEqual(TEXT("Composite string formatting handles escapes, alignment and numeric specifiers"), Result.String, FString(TEXT("{  007}")));

	FRedUdonValue ByteInput;
	ByteInput.Type = ERedUdonValueType::Double;
	ByteInput.Double = 254.5;
	TestEqual(
		TEXT("Convert.ToByte midpoint conversion completes"),
		FRedUdonVMTestPrivate::RunIntrinsic(TEXT("SystemConvert.__ToByte__SystemDouble__SystemByte"), {ByteInput}, Result, Status),
		ERedUdonStepResult::Halted);
	TestEqual(TEXT("Convert.ToByte uses midpoint-to-even"), Result.UInt32, static_cast<uint32>(254));
	ByteInput.Double = 255.5;
	TestEqual(
		TEXT("Convert.ToByte reports overflow"),
		FRedUdonVMTestPrivate::RunIntrinsic(TEXT("SystemConvert.__ToByte__SystemDouble__SystemByte"), {ByteInput}, Result, Status),
		ERedUdonStepResult::Error);

	URedUdonProgram* Program = NewObject<URedUdonProgram>();
	auto AddValue = [Program](int32 Address, const FRedUdonValue& Value)
	{
		FRedUdonHeapVariable& Variable = Program->InitialHeap.AddDefaulted_GetRef();
		Variable.Address = Address;
		Variable.InitialValue = Value;
	};
	FRedUdonValue IntValue = One;
	AddValue(0, IntValue);
	AddValue(1, FRedUdonValue());
	FRedUdonValue GetTypeExtern;
	GetTypeExtern.Type = ERedUdonValueType::String;
	GetTypeExtern.String = TEXT("SystemObject.__GetType__SystemType");
	AddValue(2, GetTypeExtern);
	FRedUdonValue Length = One;
	Length.Int32 = 3;
	AddValue(3, Length);
	AddValue(4, FRedUdonValue());
	FRedUdonValue CreateExtern = GetTypeExtern;
	CreateExtern.String = TEXT("SystemArray.__CreateInstance__SystemType_SystemInt32__SystemArray");
	AddValue(5, CreateExtern);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 0);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 2);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 1);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 3);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Push, 4);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Extern, 5);
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 0xFFFFFFFFu);
	Program->ExportedEvents.Add(TEXT("_test"), 0);
	FRedUdonVM VM;
	TestTrue(TEXT("CreateInstance type program initializes"), VM.InitializeDebug(Program));
	TestTrue(TEXT("CreateInstance type event starts"), VM.StartEvent(TEXT("_test")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("CreateInstance type event completes"), VM.Continue(NoBreakpoints), ERedUdonStepResult::Halted);
	TestEqual(TEXT("CreateInstance preserves Int32 element type"), VM.GetHeap()[4].Type, ERedUdonValueType::Int32Array);
	TestEqual(TEXT("CreateInstance preserves requested length"), VM.GetHeap()[4].Int32s.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUdonPersistentRuntimeErrorTest,
	"RedUnityGame.Udon.VM.PersistentRuntimeError",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUdonPersistentRuntimeErrorTest::RunTest(const FString& Parameters)
{
	URedUdonProgram* Program = NewObject<URedUdonProgram>();
	FRedUdonVMTestPrivate::AppendInstruction(Program->ByteCode, ERedUdonOpcode::Jump, 2);
	Program->ExportedEvents.Add(TEXT("_test"), 0);
	URedUdonBehaviourComponent* Behaviour = NewObject<URedUdonBehaviourComponent>();
	Behaviour->Program = Program;
	TestTrue(TEXT("Failing debug event starts"), Behaviour->BeginDebugEvent(TEXT("_test")));
	static const TSet<int32> NoBreakpoints;
	TestEqual(TEXT("Failing event reports an error"), Behaviour->DebugContinue(NoBreakpoints), ERedUdonStepResult::Error);
	TestTrue(TEXT("Behaviour records a persistent runtime error"), Behaviour->HasRuntimeError());
	TestTrue(TEXT("VM remains halted after the error"), Behaviour->GetVM().IsHalted());
	TestFalse(TEXT("Subsequent events are rejected"), Behaviour->BeginDebugEvent(TEXT("_test")));
	return true;
}

#endif
