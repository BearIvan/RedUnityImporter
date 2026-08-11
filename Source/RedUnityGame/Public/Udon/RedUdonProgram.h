#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Udon/RedUdonObject.h"
#include "RedUdonProgram.generated.h"

class URedUdonBoxedValue;

UENUM()
enum class ERedUdonValueType : uint8
{
	None,
	Boolean,
	Int32,
	UInt32,
	Int64,
	UInt64,
	Float,
	Double,
	String,
	Vector2,
	Vector3,
	Vector4,
	Vector2Int,
	Quaternion,
	Color,
	Matrix4x4,
	Rect,
	Bounds,
	Object,
	BooleanArray,
	Int32Array,
	UInt32Array,
	Int64Array,
	UInt64Array,
	FloatArray,
	DoubleArray,
	StringArray,
	Vector2Array,
	Vector3Array,
	Vector4Array,
	Vector2IntArray,
	QuaternionArray,
	ColorArray,
	Matrix4x4Array,
	ObjectArray
};

UENUM()
enum class ERedUdonOpcode : uint8
{
	Nop			 = 0,
	Push		 = 1,
	Pop			 = 2,
	JumpIfFalse	 = 4,
	Jump		 = 5,
	Extern		 = 6,
	Annotation	 = 7,
	JumpIndirect = 8,
	Copy		 = 9
};

UENUM()
enum class ERedUdonHeapReferenceType : uint8
{
	None,
	GameObject,
	Transform,
	UdonBehaviour
};

UENUM()
enum class ERedUdonObjectStorage : uint8
{
	ObjectReference,
	InlineObject,
	ComponentReference
};

/** Editor-selectable component reference used by Udon public variables. */
USTRUCT()
struct FRedUdonComponentReference
{
	GENERATED_BODY()

	UPROPERTY()
	FComponentReference Reference;
};

USTRUCT()
struct FRedUdonInstruction
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	int32 Address = 0;

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	ERedUdonOpcode Opcode = ERedUdonOpcode::Nop;

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	bool bHasOperand = false;

	UPROPERTY(VisibleAnywhere, Category = "Udon", meta = (DisplayName = "Operand (Hex)"))
	FString OperandHex;
};

USTRUCT()
struct FRedUdonValue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Udon")
	ERedUdonValueType Type = ERedUdonValueType::None;

	// Udon arrays are reference types. This transient box is allocated lazily
	// when bytecode COPY aliases an array so every heap slot observes mutations
	// of the same array instance.
	UPROPERTY(Transient)
	TObjectPtr<URedUdonBoxedValue> SharedArray;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Boolean", EditConditionHides))
	bool Boolean = false;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Int32", EditConditionHides))
	int32 Int32 = 0;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::UInt32", EditConditionHides))
	uint32 UInt32 = 0;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Int64", EditConditionHides))
	int64 Int64 = 0;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::UInt64", EditConditionHides))
	uint64 UInt64 = 0;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Float", EditConditionHides))
	float Float = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Double", EditConditionHides))
	double Double = 0.0;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::String", EditConditionHides))
	FString String;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Vector2", EditConditionHides))
	FVector2D Vector2 = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Vector3", EditConditionHides))
	FVector Vector3 = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Vector4", EditConditionHides))
	FVector4 Vector4 = FVector4(0.0, 0.0, 0.0, 0.0);

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Vector2Int", EditConditionHides))
	FIntPoint Vector2Int = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Quaternion", EditConditionHides))
	FQuat Quaternion = FQuat::Identity;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Color", EditConditionHides))
	FLinearColor Color = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Matrix4x4", EditConditionHides))
	FMatrix Matrix4x4 = FMatrix::Identity;

	/** Unity Rect encoded as X, Y, Width, Height. */
	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Rect", EditConditionHides))
	FVector4 Rect = FVector4(0.0, 0.0, 0.0, 0.0);

	/** Unity Bounds represented by its center/extents-derived UE box. */
	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Bounds", EditConditionHides))
	FBox Bounds = FBox(EForceInit::ForceInit);

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Object", EditConditionHides))
	ERedUdonObjectStorage ObjectStorage = ERedUdonObjectStorage::ObjectReference;

	/** Asset, actor, or another non-component UObject reference. */
	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Object && ObjectStorage == ERedUdonObjectStorage::ObjectReference", EditConditionHides))
	TObjectPtr<UObject> Object;

	/** UObject value owned by this Udon behaviour, such as VRCUrl or DataList. */
	UPROPERTY(EditAnywhere, Instanced, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Object && ObjectStorage == ERedUdonObjectStorage::InlineObject", EditConditionHides))
	TObjectPtr<URedUdonObject> InlineObject;

	/** Stable editor reference to an actor component in this or another actor. */
	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Object && ObjectStorage == ERedUdonObjectStorage::ComponentReference", EditConditionHides))
	FRedUdonComponentReference ComponentReference;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::BooleanArray", EditConditionHides))
	TArray<bool> Booleans;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Int32Array", EditConditionHides))
	TArray<int32> Int32s;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::UInt32Array", EditConditionHides))
	TArray<uint32> UInt32s;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Int64Array", EditConditionHides))
	TArray<int64> Int64s;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::UInt64Array", EditConditionHides))
	TArray<uint64> UInt64s;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::FloatArray", EditConditionHides))
	TArray<float> Floats;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::DoubleArray", EditConditionHides))
	TArray<double> Doubles;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::StringArray", EditConditionHides))
	TArray<FString> Strings;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Vector2Array", EditConditionHides))
	TArray<FVector2D> Vector2s;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Vector3Array", EditConditionHides))
	TArray<FVector> Vector3s;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Vector4Array", EditConditionHides))
	TArray<FVector4> Vector4s;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Vector2IntArray", EditConditionHides))
	TArray<FIntPoint> Vector2Ints;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::QuaternionArray", EditConditionHides))
	TArray<FQuat> Quaternions;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::ColorArray", EditConditionHides))
	TArray<FLinearColor> Colors;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::Matrix4x4Array", EditConditionHides))
	TArray<FMatrix> Matrices;

	UPROPERTY(EditAnywhere, Category = "Udon", meta = (EditCondition = "Type == ERedUdonValueType::ObjectArray", EditConditionHides))
	TArray<TObjectPtr<UObject>> Objects;

	// System.Object[] may contain arrays and primitive values. UObject references
	// stay in Objects; non-UObject values are retained in parallel boxed slots.
	UPROPERTY(Transient)
	TArray<TObjectPtr<URedUdonBoxedValue>> BoxedValues;
};

UCLASS(Transient)
class REDUNITYGAME_API URedUdonBoxedValue : public URedUdonObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Transient)
	FRedUdonValue Value;
};

/** Runtime representation of System.Type for VM intrinsic calls. */
UCLASS(Transient)
class REDUNITYGAME_API URedUdonSystemType : public URedUdonObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Transient)
	ERedUdonValueType ValueType = ERedUdonValueType::None;

	UPROPERTY(Transient)
	TObjectPtr<UClass> ObjectClass;

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	FString TypeName;
};

/** Lossless named-field representation for Udon value structs without a native UE counterpart. */
UCLASS(Transient)
class REDUNITYGAME_API URedUdonStructuredValue : public URedUdonObject
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, Category = "Udon")
	FString TypeName;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<URedUdonBoxedValue>> Fields;
};

USTRUCT()
struct FRedUdonHeapVariable
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	int32 Address = INDEX_NONE;

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	FName Symbol;

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	FName UdonType;

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	FRedUdonValue InitialValue;

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	FString ValueText;

	/** Type and wrapper names retained from the Odin heap record for diagnostics. */
	UPROPERTY(VisibleAnywhere, Category = "Udon")
	FString SerializedTypeMetadata;

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	bool bExported = false;

	UPROPERTY(VisibleAnywhere, Category = "Udon")
	ERedUdonHeapReferenceType HeapReferenceType = ERedUdonHeapReferenceType::None;
};

UCLASS(BlueprintType)
class REDUNITYGAME_API URedUdonProgram : public UObject
{
	GENERATED_BODY()

public:
			bool							DecodeSerializedProgram			();

			bool							HasEvent						(FName EventName) const { return ExportedEvents.Contains(EventName); }

			void							SetDebugBreakpoints				(const TSet<int32>& InBreakpoints);
			void							SetMCPDebugBreakpoints			(const TSet<int32>& InBreakpoints);
			const TSet<int32>&				GetDebugBreakpoints				() const;
			const TSet<int32>&				GetEditorDebugBreakpoints		() const;
			const TSet<int32>&				GetMCPDebugBreakpoints			() const;
			bool							IsDebugBreakpointEnabled		(int32 Address) const;
			void							SetDebugBreakpointEnabled		(int32 Address, bool bEnabled);
	static	void							ClearAllEditorDebugBreakpoints	();
	static	void							ClearAllMCPDebugBreakpoints		();
			uint64							GetDebugIdentity				() const;
			bool							HasSameDebugIdentity			(const URedUdonProgram* Other) const;
			bool							HasValidByteCode				() const { return ValidateByteCode(ByteCode.GetData(), ByteCode.Num()); }
	
	
	UPROPERTY(VisibleAnywhere, Category = "Udon|Information", meta = (MultiLine = true))
	FString Information;

	UPROPERTY(VisibleAnywhere, Category = "Udon|Program")
	FString InstructionSetIdentifier = TEXT("UDON");

	UPROPERTY(VisibleAnywhere, Category = "Udon|Program")
	uint32 InstructionSetVersion = 1;

	// Odin-serialized IUdonProgram payload from Unity's
	// SerializedUdonProgramAsset. This is not raw Udon bytecode yet.
	UPROPERTY(VisibleAnywhere, Category = "Udon|Serialized Program")
	TArray<uint8> SerializedProgramData;

	UPROPERTY(Transient, VisibleAnywhere, Category = "Udon|Serialized Program")
	TArray<TObjectPtr<UObject>> SerializedUnityObjects;

	UPROPERTY(VisibleAnywhere, Category = "Udon|Program")
	TArray<uint8> ByteCode;

	UPROPERTY(VisibleAnywhere, Category = "Udon|Program")
	TArray<FRedUdonInstruction> Instructions;

	UPROPERTY(VisibleAnywhere, Category = "Udon|Program")
	TArray<FRedUdonHeapVariable> InitialHeap;

	UPROPERTY(VisibleAnywhere, Category = "Udon|Program")
	TMap<FName, int32> Symbols;

	UPROPERTY(VisibleAnywhere, Category = "Udon|Program")
	TMap<FName, int32> ExportedEvents;

	UPROPERTY(VisibleAnywhere, Category = "Udon|Program")
	TArray<FName> ExternNames;

private:
	struct FDebugBreakpointState
	{
		TSet<int32> Editor;
		TSet<int32> MCP;
		TSet<int32> Disabled;
		TSet<int32> Active;
	};

	static	void								RebuildActiveBreakpoints		(FDebugBreakpointState& State);
	static	bool								OpcodeHasOperand				(uint8 Opcode);
	static	bool								IsKnownOpcode					(uint8 Opcode);
	static	uint32								ReadBigEndianUInt32				(const uint8* Data);
	static	bool								ValidateByteCode				(const uint8* Data, int32 Size);

	static	TMap<uint64, FDebugBreakpointState>	DebugBreakpointStates;
	static	const TSet<int32>					EmptyDebugBreakpoints;
};
