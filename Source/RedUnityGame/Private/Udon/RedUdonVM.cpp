#include "Udon/RedUdonVM.h"

#include "Udon/RedUdonBehaviourComponent.h"
#include "Udon/RedUdonExternRegistry.h"
#include "UObject/StructOnScope.h"
#include "UObject/GCObject.h"
#include "UObject/UnrealType.h"

struct FRedUdonVM::FScopedExecutionContext
{
	explicit FScopedExecutionContext(URedUdonBehaviourComponent* InBehaviour)
		: Previous(ExecutingBehaviourStorage())
	{
		ExecutingBehaviourStorage() = InBehaviour;
	}

	~FScopedExecutionContext()
	{
		ExecutingBehaviourStorage() = Previous;
	}

	URedUdonBehaviourComponent* Previous;
};

URedUdonBehaviourComponent*& FRedUdonVM::ExecutingBehaviourStorage()
{
	static thread_local URedUdonBehaviourComponent* ExecutingBehaviour = nullptr;
	return ExecutingBehaviour;
}

uint32 FRedUdonVM::ReadBigEndianUInt32(const uint8* Data)
{
	return static_cast<uint32>(Data[0]) << 24 | static_cast<uint32>(Data[1]) << 16 | static_cast<uint32>(Data[2]) << 8 | static_cast<uint32>(Data[3]);
}

bool FRedUdonVM::IsReturnAddress(uint32 Address)
{
	// UdonSharp uses uint.MaxValue as the return address of an externally
	// invoked event. 0xFFFFFFFC is Udon's direct program-termination target.
	return Address == 0xFFFFFFFFu || Address == 0xFFFFFFFCu;
}

bool FRedUdonVM::TryGetNumericValue(const FRedUdonValue& Value, long double& OutValue)
{
	switch (Value.Type)
	{
	case ERedUdonValueType::Boolean:
		OutValue = Value.Boolean ? 1.0L : 0.0L;
		return true;
	case ERedUdonValueType::Int32:
		OutValue = Value.Int32;
		return true;
	case ERedUdonValueType::UInt32:
		OutValue = Value.UInt32;
		return true;
	case ERedUdonValueType::Int64:
		OutValue = static_cast<long double>(Value.Int64);
		return true;
	case ERedUdonValueType::UInt64:
		OutValue = static_cast<long double>(Value.UInt64);
		return true;
	case ERedUdonValueType::Float:
		OutValue = Value.Float;
		return true;
	case ERedUdonValueType::Double:
		OutValue = Value.Double;
		return true;
	case ERedUdonValueType::Object:
		if (const URedUdonBoxedValue* BoxedValue = Cast<URedUdonBoxedValue>(Value.Object))
		{
			return TryGetNumericValue(BoxedValue->Value, OutValue);
		}
		return false;
	default:
		return false;
	}
}

bool FRedUdonVM::IsArray(const FRedUdonValue& Value)
{
	return Value.Type >= ERedUdonValueType::BooleanArray;
}

const FRedUdonValue& FRedUdonVM::ResolveArray(const FRedUdonValue& Value)
{
	return IsArray(Value) && Value.SharedArray ? Value.SharedArray->Value : Value;
}

FRedUdonValue& FRedUdonVM::ResolveArray(FRedUdonValue& Value)
{
	return IsArray(Value) && Value.SharedArray ? Value.SharedArray->Value : Value;
}

FString FRedUdonVM::ValueToString(const FRedUdonValue& Value)
{
	switch (Value.Type)
	{
	case ERedUdonValueType::None:
		return TEXT("null");
	case ERedUdonValueType::Boolean:
		return Value.Boolean ? TEXT("True") : TEXT("False");
	case ERedUdonValueType::Int32:
		return FString::FromInt(Value.Int32);
	case ERedUdonValueType::UInt32:
		return FString::Printf(TEXT("%u"), Value.UInt32);
	case ERedUdonValueType::Int64:
		return FString::Printf(TEXT("%lld"), Value.Int64);
	case ERedUdonValueType::UInt64:
		return FString::Printf(TEXT("%llu"), Value.UInt64);
	case ERedUdonValueType::Float:
		return FString::SanitizeFloat(Value.Float);
	case ERedUdonValueType::Double:
		return FString::SanitizeFloat(Value.Double);
	case ERedUdonValueType::String:
		return Value.String;
	case ERedUdonValueType::Vector2:
		return Value.Vector2.ToString();
	case ERedUdonValueType::Vector3:
		return Value.Vector3.ToString();
	case ERedUdonValueType::Vector4:
		return Value.Vector4.ToString();
	case ERedUdonValueType::Vector2Int:
		return Value.Vector2Int.ToString();
	case ERedUdonValueType::Quaternion:
		return Value.Quaternion.ToString();
	case ERedUdonValueType::Color:
		return Value.Color.ToString();
	case ERedUdonValueType::Matrix4x4:
		return Value.Matrix4x4.ToString();
	case ERedUdonValueType::Rect:
		return FString::Printf(TEXT("Rect(%g,%g,%g,%g)"), Value.Rect.X, Value.Rect.Y, Value.Rect.Z, Value.Rect.W);
	case ERedUdonValueType::Bounds:
		return Value.Bounds.ToString();
	case ERedUdonValueType::Object:
		return GetNameSafe(Value.Object);
	case ERedUdonValueType::BooleanArray:
		return FString::Printf(TEXT("Boolean[%d]"), Value.Booleans.Num());
	case ERedUdonValueType::Int32Array:
		return FString::Printf(TEXT("Int32[%d]"), Value.Int32s.Num());
	case ERedUdonValueType::UInt32Array:
		return FString::Printf(TEXT("UInt32[%d]"), Value.UInt32s.Num());
	case ERedUdonValueType::Int64Array:
		return FString::Printf(TEXT("Int64[%d]"), Value.Int64s.Num());
	case ERedUdonValueType::UInt64Array:
		return FString::Printf(TEXT("UInt64[%d]"), Value.UInt64s.Num());
	case ERedUdonValueType::FloatArray:
		return FString::Printf(TEXT("Single[%d]"), Value.Floats.Num());
	case ERedUdonValueType::DoubleArray:
		return FString::Printf(TEXT("Double[%d]"), Value.Doubles.Num());
	case ERedUdonValueType::StringArray:
		return FString::Printf(TEXT("String[%d]"), Value.Strings.Num());
	case ERedUdonValueType::Vector2Array:
		return FString::Printf(TEXT("Vector2[%d]"), Value.Vector2s.Num());
	case ERedUdonValueType::Vector3Array:
		return FString::Printf(TEXT("Vector3[%d]"), Value.Vector3s.Num());
	case ERedUdonValueType::Vector4Array:
		return FString::Printf(TEXT("Vector4[%d]"), Value.Vector4s.Num());
	case ERedUdonValueType::Vector2IntArray:
		return FString::Printf(TEXT("Vector2Int[%d]"), Value.Vector2Ints.Num());
	case ERedUdonValueType::QuaternionArray:
		return FString::Printf(TEXT("Quaternion[%d]"), Value.Quaternions.Num());
	case ERedUdonValueType::ColorArray:
		return FString::Printf(TEXT("Color[%d]"), Value.Colors.Num());
	case ERedUdonValueType::Matrix4x4Array:
		return FString::Printf(TEXT("Matrix4x4[%d]"), Value.Matrices.Num());
	case ERedUdonValueType::ObjectArray:
		return FString::Printf(TEXT("Object[%d]"), Value.Objects.Num());
	default:
		return FString();
	}
}

int32 FRedUdonVM::GetArrayLength(const FRedUdonValue& Value)
{
	const FRedUdonValue& Array = ResolveArray(Value);
	switch (Array.Type)
	{
	case ERedUdonValueType::BooleanArray:
		return Array.Booleans.Num();
	case ERedUdonValueType::Int32Array:
		return Array.Int32s.Num();
	case ERedUdonValueType::UInt32Array:
		return Array.UInt32s.Num();
	case ERedUdonValueType::Int64Array:
		return Array.Int64s.Num();
	case ERedUdonValueType::UInt64Array:
		return Array.UInt64s.Num();
	case ERedUdonValueType::FloatArray:
		return Array.Floats.Num();
	case ERedUdonValueType::DoubleArray:
		return Array.Doubles.Num();
	case ERedUdonValueType::StringArray:
		return Array.Strings.Num();
	case ERedUdonValueType::Vector2Array:
		return Array.Vector2s.Num();
	case ERedUdonValueType::Vector3Array:
		return Array.Vector3s.Num();
	case ERedUdonValueType::Vector4Array:
		return Array.Vector4s.Num();
	case ERedUdonValueType::Vector2IntArray:
		return Array.Vector2Ints.Num();
	case ERedUdonValueType::QuaternionArray:
		return Array.Quaternions.Num();
	case ERedUdonValueType::ColorArray:
		return Array.Colors.Num();
	case ERedUdonValueType::Matrix4x4Array:
		return Array.Matrices.Num();
	case ERedUdonValueType::ObjectArray:
		return Array.Objects.Num();
	default:
		return INDEX_NONE;
	}
}

bool FRedUdonVM::GetArrayElement(const FRedUdonValue& Array, int32 Index, FRedUdonValue& OutValue)
{
	const FRedUdonValue& ResolvedArray = ResolveArray(Array);
	if (Index < 0 || Index >= GetArrayLength(ResolvedArray))
		return false;
	switch (ResolvedArray.Type)
	{
	case ERedUdonValueType::BooleanArray:
		OutValue.Type	 = ERedUdonValueType::Boolean;
		OutValue.Boolean = ResolvedArray.Booleans[Index];
		return true;
	case ERedUdonValueType::Int32Array:
		OutValue.Type  = ERedUdonValueType::Int32;
		OutValue.Int32 = ResolvedArray.Int32s[Index];
		return true;
	case ERedUdonValueType::UInt32Array:
		OutValue.Type	= ERedUdonValueType::UInt32;
		OutValue.UInt32 = ResolvedArray.UInt32s[Index];
		return true;
	case ERedUdonValueType::Int64Array:
		OutValue.Type  = ERedUdonValueType::Int64;
		OutValue.Int64 = ResolvedArray.Int64s[Index];
		return true;
	case ERedUdonValueType::UInt64Array:
		OutValue.Type	= ERedUdonValueType::UInt64;
		OutValue.UInt64 = ResolvedArray.UInt64s[Index];
		return true;
	case ERedUdonValueType::FloatArray:
		OutValue.Type  = ERedUdonValueType::Float;
		OutValue.Float = ResolvedArray.Floats[Index];
		return true;
	case ERedUdonValueType::DoubleArray:
		OutValue.Type	= ERedUdonValueType::Double;
		OutValue.Double = ResolvedArray.Doubles[Index];
		return true;
	case ERedUdonValueType::StringArray:
		OutValue.Type	= ERedUdonValueType::String;
		OutValue.String = ResolvedArray.Strings[Index];
		return true;
	case ERedUdonValueType::Vector2Array:
		OutValue.Type = ERedUdonValueType::Vector2;
		OutValue.Vector2 = ResolvedArray.Vector2s[Index];
		return true;
	case ERedUdonValueType::Vector3Array:
		OutValue.Type	 = ERedUdonValueType::Vector3;
		OutValue.Vector3 = ResolvedArray.Vector3s[Index];
		return true;
	case ERedUdonValueType::Vector4Array:
		OutValue.Type = ERedUdonValueType::Vector4;
		OutValue.Vector4 = ResolvedArray.Vector4s[Index];
		return true;
	case ERedUdonValueType::Vector2IntArray:
		OutValue.Type = ERedUdonValueType::Vector2Int;
		OutValue.Vector2Int = ResolvedArray.Vector2Ints[Index];
		return true;
	case ERedUdonValueType::QuaternionArray:
		OutValue.Type		= ERedUdonValueType::Quaternion;
		OutValue.Quaternion = ResolvedArray.Quaternions[Index];
		return true;
	case ERedUdonValueType::ColorArray:
		OutValue.Type  = ERedUdonValueType::Color;
		OutValue.Color = ResolvedArray.Colors[Index];
		return true;
	case ERedUdonValueType::Matrix4x4Array:
		OutValue.Type	   = ERedUdonValueType::Matrix4x4;
		OutValue.Matrix4x4 = ResolvedArray.Matrices[Index];
		return true;
	case ERedUdonValueType::ObjectArray:
		if (ResolvedArray.BoxedValues.IsValidIndex(Index) && ResolvedArray.BoxedValues[Index])
		{
			OutValue = ResolvedArray.BoxedValues[Index]->Value;
			if (IsArray(OutValue))
				OutValue.SharedArray = ResolvedArray.BoxedValues[Index];
		}
		else
		{
			OutValue.Type	= ERedUdonValueType::Object;
			OutValue.Object = ResolvedArray.Objects[Index];
		}
		return true;
	default:
		return false;
	}
}

bool FRedUdonVM::SetArrayElement(FRedUdonValue& Array, int32 Index, const FRedUdonValue& InValue)
{
	FRedUdonValue& ResolvedArray = ResolveArray(Array);
	if (Index < 0 || Index >= GetArrayLength(ResolvedArray))
		return false;
	long double Numeric = 0.0L;
	switch (ResolvedArray.Type)
	{
	case ERedUdonValueType::BooleanArray:
		if (!TryGetNumericValue(InValue, Numeric))
			return false;
		ResolvedArray.Booleans[Index] = Numeric != 0.0L;
		return true;
	case ERedUdonValueType::Int32Array:
		if (!TryGetNumericValue(InValue, Numeric))
			return false;
		ResolvedArray.Int32s[Index] = static_cast<int32>(Numeric);
		return true;
	case ERedUdonValueType::UInt32Array:
		if (!TryGetNumericValue(InValue, Numeric))
			return false;
		ResolvedArray.UInt32s[Index] = static_cast<uint32>(Numeric);
		return true;
	case ERedUdonValueType::Int64Array:
		if (!TryGetNumericValue(InValue, Numeric))
			return false;
		ResolvedArray.Int64s[Index] = static_cast<int64>(Numeric);
		return true;
	case ERedUdonValueType::UInt64Array:
		if (!TryGetNumericValue(InValue, Numeric))
			return false;
		ResolvedArray.UInt64s[Index] = static_cast<uint64>(Numeric);
		return true;
	case ERedUdonValueType::FloatArray:
		if (!TryGetNumericValue(InValue, Numeric))
			return false;
		ResolvedArray.Floats[Index] = static_cast<float>(Numeric);
		return true;
	case ERedUdonValueType::DoubleArray:
		if (!TryGetNumericValue(InValue, Numeric))
			return false;
		ResolvedArray.Doubles[Index] = static_cast<double>(Numeric);
		return true;
	case ERedUdonValueType::StringArray:
		ResolvedArray.Strings[Index] = ValueToString(InValue);
		return true;
	case ERedUdonValueType::Vector2Array:
		if (InValue.Type != ERedUdonValueType::Vector2)
			return false;
		ResolvedArray.Vector2s[Index] = InValue.Vector2;
		return true;
	case ERedUdonValueType::Vector3Array:
		if (InValue.Type != ERedUdonValueType::Vector3)
			return false;
		ResolvedArray.Vector3s[Index] = InValue.Vector3;
		return true;
	case ERedUdonValueType::Vector4Array:
		if (InValue.Type != ERedUdonValueType::Vector4)
			return false;
		ResolvedArray.Vector4s[Index] = InValue.Vector4;
		return true;
	case ERedUdonValueType::Vector2IntArray:
		if (InValue.Type != ERedUdonValueType::Vector2Int)
			return false;
		ResolvedArray.Vector2Ints[Index] = InValue.Vector2Int;
		return true;
	case ERedUdonValueType::QuaternionArray:
		if (InValue.Type != ERedUdonValueType::Quaternion)
			return false;
		ResolvedArray.Quaternions[Index] = InValue.Quaternion;
		return true;
	case ERedUdonValueType::ColorArray:
		if (InValue.Type != ERedUdonValueType::Color)
			return false;
		ResolvedArray.Colors[Index] = InValue.Color;
		return true;
	case ERedUdonValueType::Matrix4x4Array:
		if (InValue.Type != ERedUdonValueType::Matrix4x4)
			return false;
		ResolvedArray.Matrices[Index] = InValue.Matrix4x4;
		return true;
	case ERedUdonValueType::ObjectArray:
		if (ResolvedArray.BoxedValues.Num() != ResolvedArray.Objects.Num())
		{
			ResolvedArray.BoxedValues.SetNum(ResolvedArray.Objects.Num());
		}
		if (InValue.Type == ERedUdonValueType::Object || InValue.Type == ERedUdonValueType::None)
		{
			ResolvedArray.Objects[Index]	 = InValue.Object;
			ResolvedArray.BoxedValues[Index] = nullptr;
		}
		else
		{
			ResolvedArray.Objects[Index]	 = nullptr;
			URedUdonBoxedValue* Box			 = NewObject<URedUdonBoxedValue>(GetTransientPackage());
			Box->Value						 = ResolveArray(InValue);
			Box->Value.SharedArray			 = nullptr;
			ResolvedArray.BoxedValues[Index] = Box;
		}
		return true;
	default:
		return false;
	}
}

bool FRedUdonVM::AreValuesEqual(const FRedUdonValue& A, const FRedUdonValue& B)
{
	long double NumericA = 0.0L;
	long double NumericB = 0.0L;
	if (TryGetNumericValue(A, NumericA) && TryGetNumericValue(B, NumericB))
		return NumericA == NumericB;
	if (A.Type == ERedUdonValueType::String || B.Type == ERedUdonValueType::String)
		return ValueToString(A) == ValueToString(B);
	if ((A.Type == ERedUdonValueType::Object || A.Type == ERedUdonValueType::None) && (B.Type == ERedUdonValueType::Object || B.Type == ERedUdonValueType::None))
		return A.Object == B.Object;
	if (A.Type == ERedUdonValueType::Vector2 && B.Type == ERedUdonValueType::Vector2)
		return A.Vector2 == B.Vector2;
	if (A.Type == ERedUdonValueType::Vector3 && B.Type == ERedUdonValueType::Vector3)
		return A.Vector3 == B.Vector3;
	if (A.Type == ERedUdonValueType::Vector4 && B.Type == ERedUdonValueType::Vector4)
		return A.Vector4 == B.Vector4;
	if (A.Type == ERedUdonValueType::Vector2Int && B.Type == ERedUdonValueType::Vector2Int)
		return A.Vector2Int == B.Vector2Int;
	if (A.Type == ERedUdonValueType::Quaternion && B.Type == ERedUdonValueType::Quaternion)
		return A.Quaternion == B.Quaternion;
	if (A.Type == ERedUdonValueType::Color && B.Type == ERedUdonValueType::Color)
		return A.Color == B.Color;
	if (A.Type == ERedUdonValueType::Matrix4x4 && B.Type == ERedUdonValueType::Matrix4x4)
		return A.Matrix4x4.Equals(B.Matrix4x4);
	if (A.Type == ERedUdonValueType::Rect && B.Type == ERedUdonValueType::Rect)
		return A.Rect == B.Rect;
	if (A.Type == ERedUdonValueType::Bounds && B.Type == ERedUdonValueType::Bounds)
		return A.Bounds == B.Bounds;
	return false;
}

bool FRedUdonVM::CopyValueToProperty(const FRedUdonValue& Value, FProperty* Property, void* ValuePtr)
{
	long double NumericValue = 0.0L;
	if (FBoolProperty* BoolProperty = CastField<FBoolProperty>(Property))
	{
		if (!TryGetNumericValue(Value, NumericValue))
			return false;
		BoolProperty->SetPropertyValue(ValuePtr, NumericValue != 0.0L);
		return true;
	}
	if (FIntProperty* IntProperty = CastField<FIntProperty>(Property))
	{
		if (!TryGetNumericValue(Value, NumericValue))
			return false;
		IntProperty->SetPropertyValue(ValuePtr, static_cast<int32>(NumericValue));
		return true;
	}
	if (FUInt32Property* UIntProperty = CastField<FUInt32Property>(Property))
	{
		if (!TryGetNumericValue(Value, NumericValue))
			return false;
		UIntProperty->SetPropertyValue(ValuePtr, static_cast<uint32>(NumericValue));
		return true;
	}
	if (FInt64Property* IntProperty = CastField<FInt64Property>(Property))
	{
		if (!TryGetNumericValue(Value, NumericValue))
			return false;
		IntProperty->SetPropertyValue(ValuePtr, static_cast<int64>(NumericValue));
		return true;
	}
	if (FUInt64Property* UIntProperty = CastField<FUInt64Property>(Property))
	{
		if (!TryGetNumericValue(Value, NumericValue))
			return false;
		UIntProperty->SetPropertyValue(ValuePtr, static_cast<uint64>(NumericValue));
		return true;
	}
	if (FFloatProperty* FloatProperty = CastField<FFloatProperty>(Property))
	{
		if (!TryGetNumericValue(Value, NumericValue))
			return false;
		FloatProperty->SetPropertyValue(ValuePtr, static_cast<float>(NumericValue));
		return true;
	}
	if (FDoubleProperty* DoubleProperty = CastField<FDoubleProperty>(Property))
	{
		if (!TryGetNumericValue(Value, NumericValue))
			return false;
		DoubleProperty->SetPropertyValue(ValuePtr, static_cast<double>(NumericValue));
		return true;
	}
	if (FByteProperty* ByteProperty = CastField<FByteProperty>(Property))
	{
		if (!TryGetNumericValue(Value, NumericValue))
			return false;
		ByteProperty->SetPropertyValue(ValuePtr, static_cast<uint8>(NumericValue));
		return true;
	}
	if (FEnumProperty* EnumProperty = CastField<FEnumProperty>(Property))
	{
		if (!TryGetNumericValue(Value, NumericValue))
			return false;
		EnumProperty->GetUnderlyingProperty()->SetIntPropertyValue(ValuePtr, static_cast<int64>(NumericValue));
		return true;
	}
	if (FStrProperty* StringProperty = CastField<FStrProperty>(Property))
	{
		StringProperty->SetPropertyValue(ValuePtr, ValueToString(Value));
		return true;
	}
	if (FNameProperty* NameProperty = CastField<FNameProperty>(Property))
	{
		NameProperty->SetPropertyValue(ValuePtr, FName(ValueToString(Value)));
		return true;
	}
	if (FTextProperty* TextProperty = CastField<FTextProperty>(Property))
	{
		TextProperty->SetPropertyValue(ValuePtr, FText::FromString(ValueToString(Value)));
		return true;
	}
	if (FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property))
	{
		if (Value.Object && !Value.Object->IsA(ObjectProperty->PropertyClass))
		{
			return false;
		}
		ObjectProperty->SetObjectPropertyValue(ValuePtr, Value.Object);
		return true;
	}
	if (FStructProperty* StructProperty = CastField<FStructProperty>(Property))
	{
		if (StructProperty->Struct == TBaseStructure<FVector2D>::Get())
		{
			*static_cast<FVector2D*>(ValuePtr) = Value.Vector2;
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FVector>::Get())
		{
			*static_cast<FVector*>(ValuePtr) = Value.Vector3;
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FVector4>::Get())
		{
			*static_cast<FVector4*>(ValuePtr) = Value.Vector4;
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FIntPoint>::Get())
		{
			*static_cast<FIntPoint*>(ValuePtr) = Value.Vector2Int;
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FQuat>::Get())
		{
			*static_cast<FQuat*>(ValuePtr) = Value.Quaternion;
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FLinearColor>::Get())
		{
			*static_cast<FLinearColor*>(ValuePtr) = Value.Color;
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FMatrix>::Get())
		{
			*static_cast<FMatrix*>(ValuePtr) = Value.Matrix4x4;
			return true;
		}
	}
	if (FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
	{
		FScriptArrayHelper ArrayHelper(ArrayProperty, ValuePtr);
		auto			   Resize = [&ArrayHelper](int32 Num)
		{ ArrayHelper.Resize(Num); };
		if (FBoolProperty* Inner = CastField<FBoolProperty>(ArrayProperty->Inner);
			Inner && Value.Type == ERedUdonValueType::BooleanArray)
		{
			Resize(Value.Booleans.Num());
			for (int32 Index = 0; Index < Value.Booleans.Num(); ++Index)
				Inner->SetPropertyValue(ArrayHelper.GetRawPtr(Index), Value.Booleans[Index]);
			return true;
		}
		if (FIntProperty* Inner = CastField<FIntProperty>(ArrayProperty->Inner);
			Inner && Value.Type == ERedUdonValueType::Int32Array)
		{
			Resize(Value.Int32s.Num());
			for (int32 Index = 0; Index < Value.Int32s.Num(); ++Index)
				Inner->SetPropertyValue(ArrayHelper.GetRawPtr(Index), Value.Int32s[Index]);
			return true;
		}
		if (FUInt32Property* Inner = CastField<FUInt32Property>(ArrayProperty->Inner);
			Inner && Value.Type == ERedUdonValueType::UInt32Array)
		{
			Resize(Value.UInt32s.Num());
			for (int32 Index = 0; Index < Value.UInt32s.Num(); ++Index)
				Inner->SetPropertyValue(ArrayHelper.GetRawPtr(Index), Value.UInt32s[Index]);
			return true;
		}
		if (FInt64Property* Inner = CastField<FInt64Property>(ArrayProperty->Inner);
			Inner && Value.Type == ERedUdonValueType::Int64Array)
		{
			Resize(Value.Int64s.Num());
			for (int32 Index = 0; Index < Value.Int64s.Num(); ++Index)
				Inner->SetPropertyValue(ArrayHelper.GetRawPtr(Index), Value.Int64s[Index]);
			return true;
		}
		if (FUInt64Property* Inner = CastField<FUInt64Property>(ArrayProperty->Inner);
			Inner && Value.Type == ERedUdonValueType::UInt64Array)
		{
			Resize(Value.UInt64s.Num());
			for (int32 Index = 0; Index < Value.UInt64s.Num(); ++Index)
				Inner->SetPropertyValue(ArrayHelper.GetRawPtr(Index), Value.UInt64s[Index]);
			return true;
		}
		if (FFloatProperty* Inner = CastField<FFloatProperty>(ArrayProperty->Inner);
			Inner && Value.Type == ERedUdonValueType::FloatArray)
		{
			Resize(Value.Floats.Num());
			for (int32 Index = 0; Index < Value.Floats.Num(); ++Index)
				Inner->SetPropertyValue(ArrayHelper.GetRawPtr(Index), Value.Floats[Index]);
			return true;
		}
		if (FDoubleProperty* Inner = CastField<FDoubleProperty>(ArrayProperty->Inner);
			Inner && Value.Type == ERedUdonValueType::DoubleArray)
		{
			Resize(Value.Doubles.Num());
			for (int32 Index = 0; Index < Value.Doubles.Num(); ++Index)
				Inner->SetPropertyValue(ArrayHelper.GetRawPtr(Index), Value.Doubles[Index]);
			return true;
		}
		if (FStrProperty* Inner = CastField<FStrProperty>(ArrayProperty->Inner);
			Inner && Value.Type == ERedUdonValueType::StringArray)
		{
			Resize(Value.Strings.Num());
			for (int32 Index = 0; Index < Value.Strings.Num(); ++Index)
				Inner->SetPropertyValue(ArrayHelper.GetRawPtr(Index), Value.Strings[Index]);
			return true;
		}
		if (FStructProperty* Inner = CastField<FStructProperty>(ArrayProperty->Inner))
		{
			if (Inner->Struct == TBaseStructure<FVector2D>::Get() && Value.Type == ERedUdonValueType::Vector2Array)
			{
				Resize(Value.Vector2s.Num());
				for (int32 Index = 0; Index < Value.Vector2s.Num(); ++Index)
					*reinterpret_cast<FVector2D*>(ArrayHelper.GetRawPtr(Index)) = Value.Vector2s[Index];
				return true;
			}
			if (Inner->Struct == TBaseStructure<FVector>::Get() && Value.Type == ERedUdonValueType::Vector3Array)
			{
				Resize(Value.Vector3s.Num());
				for (int32 Index = 0; Index < Value.Vector3s.Num(); ++Index)
					*reinterpret_cast<FVector*>(ArrayHelper.GetRawPtr(Index)) = Value.Vector3s[Index];
				return true;
			}
			if (Inner->Struct == TBaseStructure<FVector4>::Get() && Value.Type == ERedUdonValueType::Vector4Array)
			{
				Resize(Value.Vector4s.Num());
				for (int32 Index = 0; Index < Value.Vector4s.Num(); ++Index)
					*reinterpret_cast<FVector4*>(ArrayHelper.GetRawPtr(Index)) = Value.Vector4s[Index];
				return true;
			}
			if (Inner->Struct == TBaseStructure<FIntPoint>::Get() && Value.Type == ERedUdonValueType::Vector2IntArray)
			{
				Resize(Value.Vector2Ints.Num());
				for (int32 Index = 0; Index < Value.Vector2Ints.Num(); ++Index)
					*reinterpret_cast<FIntPoint*>(ArrayHelper.GetRawPtr(Index)) = Value.Vector2Ints[Index];
				return true;
			}
			if (Inner->Struct == TBaseStructure<FQuat>::Get() && Value.Type == ERedUdonValueType::QuaternionArray)
			{
				Resize(Value.Quaternions.Num());
				for (int32 Index = 0; Index < Value.Quaternions.Num(); ++Index)
					*reinterpret_cast<FQuat*>(ArrayHelper.GetRawPtr(Index)) = Value.Quaternions[Index];
				return true;
			}
			if (Inner->Struct == TBaseStructure<FLinearColor>::Get() && Value.Type == ERedUdonValueType::ColorArray)
			{
				Resize(Value.Colors.Num());
				for (int32 Index = 0; Index < Value.Colors.Num(); ++Index)
					*reinterpret_cast<FLinearColor*>(ArrayHelper.GetRawPtr(Index)) = Value.Colors[Index];
				return true;
			}
			if (Inner->Struct == TBaseStructure<FMatrix>::Get() && Value.Type == ERedUdonValueType::Matrix4x4Array)
			{
				Resize(Value.Matrices.Num());
				for (int32 Index = 0; Index < Value.Matrices.Num(); ++Index)
					*reinterpret_cast<FMatrix*>(ArrayHelper.GetRawPtr(Index)) = Value.Matrices[Index];
				return true;
			}
		}
		FObjectPropertyBase* InnerObjectProperty = CastField<FObjectPropertyBase>(ArrayProperty->Inner);
		if (!InnerObjectProperty || Value.Type != ERedUdonValueType::ObjectArray)
		{
			return false;
		}
		Resize(Value.Objects.Num());
		for (int32 Index = 0; Index < Value.Objects.Num(); ++Index)
		{
			UObject* Object = Value.Objects[Index];
			if (Object && !Object->IsA(InnerObjectProperty->PropertyClass))
			{
				return false;
			}
			InnerObjectProperty->SetObjectPropertyValue(ArrayHelper.GetRawPtr(Index), Object);
		}
		return true;
	}
	return false;
}

bool FRedUdonVM::CopyPropertyToValue(FProperty* Property, const void* ValuePtr, FRedUdonValue& Value)
{
	if (const FBoolProperty* BoolProperty = CastField<FBoolProperty>(Property))
	{
		Value.Type	  = ERedUdonValueType::Boolean;
		Value.Boolean = BoolProperty->GetPropertyValue(ValuePtr);
		return true;
	}
	if (const FIntProperty* IntProperty = CastField<FIntProperty>(Property))
	{
		Value.Type	= ERedUdonValueType::Int32;
		Value.Int32 = IntProperty->GetPropertyValue(ValuePtr);
		return true;
	}
	if (const FUInt32Property* UIntProperty = CastField<FUInt32Property>(Property))
	{
		Value.Type	 = ERedUdonValueType::UInt32;
		Value.UInt32 = UIntProperty->GetPropertyValue(ValuePtr);
		return true;
	}
	if (const FInt64Property* IntProperty = CastField<FInt64Property>(Property))
	{
		Value.Type	= ERedUdonValueType::Int64;
		Value.Int64 = IntProperty->GetPropertyValue(ValuePtr);
		return true;
	}
	if (const FUInt64Property* UIntProperty = CastField<FUInt64Property>(Property))
	{
		Value.Type	 = ERedUdonValueType::UInt64;
		Value.UInt64 = UIntProperty->GetPropertyValue(ValuePtr);
		return true;
	}
	if (const FFloatProperty* FloatProperty = CastField<FFloatProperty>(Property))
	{
		Value.Type	= ERedUdonValueType::Float;
		Value.Float = FloatProperty->GetPropertyValue(ValuePtr);
		return true;
	}
	if (const FDoubleProperty* DoubleProperty = CastField<FDoubleProperty>(Property))
	{
		Value.Type	 = ERedUdonValueType::Double;
		Value.Double = DoubleProperty->GetPropertyValue(ValuePtr);
		return true;
	}
	if (const FByteProperty* ByteProperty = CastField<FByteProperty>(Property))
	{
		Value.Type	 = ERedUdonValueType::UInt32;
		Value.UInt32 = ByteProperty->GetPropertyValue(ValuePtr);
		return true;
	}
	if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(Property))
	{
		Value.Type	= ERedUdonValueType::Int64;
		Value.Int64 = EnumProperty->GetUnderlyingProperty()->GetSignedIntPropertyValue(ValuePtr);
		return true;
	}
	if (const FStrProperty* StringProperty = CastField<FStrProperty>(Property))
	{
		Value.Type	 = ERedUdonValueType::String;
		Value.String = StringProperty->GetPropertyValue(ValuePtr);
		return true;
	}
	if (const FNameProperty* NameProperty = CastField<FNameProperty>(Property))
	{
		Value.Type	 = ERedUdonValueType::String;
		Value.String = NameProperty->GetPropertyValue(ValuePtr).ToString();
		return true;
	}
	if (const FTextProperty* TextProperty = CastField<FTextProperty>(Property))
	{
		Value.Type	 = ERedUdonValueType::String;
		Value.String = TextProperty->GetPropertyValue(ValuePtr).ToString();
		return true;
	}
	if (const FObjectPropertyBase* ObjectProperty = CastField<FObjectPropertyBase>(Property))
	{
		Value.Type	 = ERedUdonValueType::Object;
		Value.Object = ObjectProperty->GetObjectPropertyValue(ValuePtr);
		return true;
	}
	if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
	{
		if (StructProperty->Struct == TBaseStructure<FVector2D>::Get())
		{
			Value.Type = ERedUdonValueType::Vector2;
			Value.Vector2 = *static_cast<const FVector2D*>(ValuePtr);
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FVector>::Get())
		{
			Value.Type	  = ERedUdonValueType::Vector3;
			Value.Vector3 = *static_cast<const FVector*>(ValuePtr);
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FVector4>::Get())
		{
			Value.Type = ERedUdonValueType::Vector4;
			Value.Vector4 = *static_cast<const FVector4*>(ValuePtr);
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FIntPoint>::Get())
		{
			Value.Type = ERedUdonValueType::Vector2Int;
			Value.Vector2Int = *static_cast<const FIntPoint*>(ValuePtr);
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FQuat>::Get())
		{
			Value.Type		 = ERedUdonValueType::Quaternion;
			Value.Quaternion = *static_cast<const FQuat*>(ValuePtr);
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FLinearColor>::Get())
		{
			Value.Type	= ERedUdonValueType::Color;
			Value.Color = *static_cast<const FLinearColor*>(ValuePtr);
			return true;
		}
		if (StructProperty->Struct == TBaseStructure<FMatrix>::Get())
		{
			Value.Type		= ERedUdonValueType::Matrix4x4;
			Value.Matrix4x4 = *static_cast<const FMatrix*>(ValuePtr);
			return true;
		}
	}
	if (const FArrayProperty* ArrayProperty = CastField<FArrayProperty>(Property))
	{
		FScriptArrayHelper ArrayHelper(ArrayProperty, ValuePtr);
		if (const FBoolProperty* Inner = CastField<FBoolProperty>(ArrayProperty->Inner))
		{
			Value.Type = ERedUdonValueType::BooleanArray;
			Value.Booleans.SetNum(ArrayHelper.Num());
			for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
				Value.Booleans[Index] = Inner->GetPropertyValue(ArrayHelper.GetRawPtr(Index));
			return true;
		}
		if (const FIntProperty* Inner = CastField<FIntProperty>(ArrayProperty->Inner))
		{
			Value.Type = ERedUdonValueType::Int32Array;
			Value.Int32s.SetNum(ArrayHelper.Num());
			for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
				Value.Int32s[Index] = Inner->GetPropertyValue(ArrayHelper.GetRawPtr(Index));
			return true;
		}
		if (const FUInt32Property* Inner = CastField<FUInt32Property>(ArrayProperty->Inner))
		{
			Value.Type = ERedUdonValueType::UInt32Array;
			Value.UInt32s.SetNum(ArrayHelper.Num());
			for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
				Value.UInt32s[Index] = Inner->GetPropertyValue(ArrayHelper.GetRawPtr(Index));
			return true;
		}
		if (const FInt64Property* Inner = CastField<FInt64Property>(ArrayProperty->Inner))
		{
			Value.Type = ERedUdonValueType::Int64Array;
			Value.Int64s.SetNum(ArrayHelper.Num());
			for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
				Value.Int64s[Index] = Inner->GetPropertyValue(ArrayHelper.GetRawPtr(Index));
			return true;
		}
		if (const FUInt64Property* Inner = CastField<FUInt64Property>(ArrayProperty->Inner))
		{
			Value.Type = ERedUdonValueType::UInt64Array;
			Value.UInt64s.SetNum(ArrayHelper.Num());
			for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
				Value.UInt64s[Index] = Inner->GetPropertyValue(ArrayHelper.GetRawPtr(Index));
			return true;
		}
		if (const FFloatProperty* Inner = CastField<FFloatProperty>(ArrayProperty->Inner))
		{
			Value.Type = ERedUdonValueType::FloatArray;
			Value.Floats.SetNum(ArrayHelper.Num());
			for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
				Value.Floats[Index] = Inner->GetPropertyValue(ArrayHelper.GetRawPtr(Index));
			return true;
		}
		if (const FDoubleProperty* Inner = CastField<FDoubleProperty>(ArrayProperty->Inner))
		{
			Value.Type = ERedUdonValueType::DoubleArray;
			Value.Doubles.SetNum(ArrayHelper.Num());
			for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
				Value.Doubles[Index] = Inner->GetPropertyValue(ArrayHelper.GetRawPtr(Index));
			return true;
		}
		if (const FStrProperty* Inner = CastField<FStrProperty>(ArrayProperty->Inner))
		{
			Value.Type = ERedUdonValueType::StringArray;
			Value.Strings.SetNum(ArrayHelper.Num());
			for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
				Value.Strings[Index] = Inner->GetPropertyValue(ArrayHelper.GetRawPtr(Index));
			return true;
		}
		if (const FStructProperty* Inner = CastField<FStructProperty>(ArrayProperty->Inner))
		{
			if (Inner->Struct == TBaseStructure<FVector2D>::Get())
			{
				Value.Type = ERedUdonValueType::Vector2Array;
				Value.Vector2s.SetNum(ArrayHelper.Num());
				for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
					Value.Vector2s[Index] = *reinterpret_cast<const FVector2D*>(ArrayHelper.GetRawPtr(Index));
				return true;
			}
			if (Inner->Struct == TBaseStructure<FVector>::Get())
			{
				Value.Type = ERedUdonValueType::Vector3Array;
				Value.Vector3s.SetNum(ArrayHelper.Num());
				for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
					Value.Vector3s[Index] = *reinterpret_cast<const FVector*>(ArrayHelper.GetRawPtr(Index));
				return true;
			}
			if (Inner->Struct == TBaseStructure<FVector4>::Get())
			{
				Value.Type = ERedUdonValueType::Vector4Array;
				Value.Vector4s.SetNum(ArrayHelper.Num());
				for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
					Value.Vector4s[Index] = *reinterpret_cast<const FVector4*>(ArrayHelper.GetRawPtr(Index));
				return true;
			}
			if (Inner->Struct == TBaseStructure<FIntPoint>::Get())
			{
				Value.Type = ERedUdonValueType::Vector2IntArray;
				Value.Vector2Ints.SetNum(ArrayHelper.Num());
				for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
					Value.Vector2Ints[Index] = *reinterpret_cast<const FIntPoint*>(ArrayHelper.GetRawPtr(Index));
				return true;
			}
			if (Inner->Struct == TBaseStructure<FQuat>::Get())
			{
				Value.Type = ERedUdonValueType::QuaternionArray;
				Value.Quaternions.SetNum(ArrayHelper.Num());
				for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
					Value.Quaternions[Index] = *reinterpret_cast<const FQuat*>(ArrayHelper.GetRawPtr(Index));
				return true;
			}
			if (Inner->Struct == TBaseStructure<FLinearColor>::Get())
			{
				Value.Type = ERedUdonValueType::ColorArray;
				Value.Colors.SetNum(ArrayHelper.Num());
				for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
					Value.Colors[Index] = *reinterpret_cast<const FLinearColor*>(ArrayHelper.GetRawPtr(Index));
				return true;
			}
			if (Inner->Struct == TBaseStructure<FMatrix>::Get())
			{
				Value.Type = ERedUdonValueType::Matrix4x4Array;
				Value.Matrices.SetNum(ArrayHelper.Num());
				for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
					Value.Matrices[Index] = *reinterpret_cast<const FMatrix*>(ArrayHelper.GetRawPtr(Index));
				return true;
			}
		}
		const FObjectPropertyBase* InnerObjectProperty = CastField<FObjectPropertyBase>(ArrayProperty->Inner);
		if (!InnerObjectProperty)
		{
			return false;
		}
		Value.Type = ERedUdonValueType::ObjectArray;
		Value.Objects.Reset();
		Value.Objects.Reserve(ArrayHelper.Num());
		for (int32 Index = 0; Index < ArrayHelper.Num(); ++Index)
		{
			Value.Objects.Add(InnerObjectProperty->GetObjectPropertyValue(ArrayHelper.GetRawPtr(Index)));
		}
		return true;
	}
	return false;
}

URedUdonBehaviourComponent* FRedUdonVM::GetExecutingBehaviour()
{
	return ExecutingBehaviourStorage();
}

bool FRedUdonVM::IsIntrinsicExtern(FName ExternName)
{
	return GetIntrinsicExternParameterCount(ExternName) != INDEX_NONE;
}

int32 FRedUdonVM::GetSDKSystemExternParameterCount(FName ExternName)
{
	static const TMap<FName, int32> SDKSystemExterns = {
#define RED_UDON_SDK_SYSTEM_EXTERN(Signature, Arity) {Signature, Arity},
#include "Generated/RedUdonSDKSystemExternManifest.inl"
#undef RED_UDON_SDK_SYSTEM_EXTERN
	};
	if (const int32* Count = SDKSystemExterns.Find(ExternName))
	{
		return *Count;
	}
	return INDEX_NONE;
}

int32 FRedUdonVM::GetIntrinsicExternParameterCount(FName ExternName)
{
	// Exact signatures and parameter counts from the SDK 3.10.3 wrapper tables.
	// Entries exist only for signatures with a real handler in this VM.
	static const TMap<FName, int32> Intrinsics = {
		{TEXT("SystemArray.__Copy__SystemArray_SystemArray_SystemInt32__SystemVoid"), 3},
		{TEXT("SystemArray.__Copy__SystemArray_SystemInt32_SystemArray_SystemInt32_SystemInt32__SystemVoid"), 5},
		{TEXT("SystemArray.__CreateInstance__SystemType_SystemInt32__SystemArray"), 3},
		{TEXT("SystemArray.__GetValue__SystemInt32__SystemObject"), 3},
		{TEXT("SystemArray.__IndexOf__SystemArray_SystemObject__SystemInt32"), 3},
		{TEXT("SystemArray.__Reverse__SystemArray__SystemVoid"), 1},
		{TEXT("SystemArray.__SetValue__SystemObject_SystemInt32__SystemVoid"), 3},
		{TEXT("SystemArray.__get_Length__SystemInt32"), 2},
		{TEXT("SystemInt32Array.__Get__SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32Array.__Set__SystemInt32_SystemInt32__SystemVoid"), 3},
		{TEXT("SystemInt32Array.__ctor__SystemInt32__SystemInt32Array"), 2},
		{TEXT("SystemObjectArray.__Get__SystemInt32__SystemObject"), 3},
		{TEXT("SystemObjectArray.__Set__SystemInt32_SystemObject__SystemVoid"), 3},
		{TEXT("SystemObjectArray.__ctor__SystemInt32__SystemObjectArray"), 2},
		{TEXT("SystemSingleArray.__Get__SystemInt32__SystemSingle"), 3},
		{TEXT("SystemSingleArray.__Set__SystemInt32_SystemSingle__SystemVoid"), 3},
		{TEXT("SystemStringArray.__Get__SystemInt32__SystemString"), 3},
		{TEXT("SystemStringArray.__Set__SystemInt32_SystemString__SystemVoid"), 3},
		{TEXT("SystemStringArray.__ctor__SystemInt32__SystemStringArray"), 2},
		{TEXT("SystemUInt32Array.__Get__SystemInt32__SystemUInt32"), 3},
		{TEXT("SystemBooleanArray.__Get__SystemInt32__SystemBoolean"), 3},
		{TEXT("SystemBooleanArray.__Set__SystemInt32_SystemBoolean__SystemVoid"), 3},
		{TEXT("SystemBooleanArray.__ctor__SystemInt32__SystemBooleanArray"), 2},
		{TEXT("SystemBoolean.__ToString__SystemString"), 2},
		{TEXT("SystemBoolean.__op_ConditionalAnd__SystemBoolean_SystemBoolean__SystemBoolean"), 3},
		{TEXT("SystemBoolean.__op_ConditionalOr__SystemBoolean_SystemBoolean__SystemBoolean"), 3},
		{TEXT("SystemBoolean.__op_ConditionalXor__SystemBoolean_SystemBoolean__SystemBoolean"), 3},
		{TEXT("SystemBoolean.__op_Equality__SystemBoolean_SystemBoolean__SystemBoolean"), 3},
		{TEXT("SystemBoolean.__op_Inequality__SystemBoolean_SystemBoolean__SystemBoolean"), 3},
		{TEXT("SystemBoolean.__op_LogicalAnd__SystemBoolean_SystemBoolean__SystemBoolean"), 3},
		{TEXT("SystemBoolean.__op_LogicalOr__SystemBoolean_SystemBoolean__SystemBoolean"), 3},
		{TEXT("SystemBoolean.__op_LogicalXor__SystemBoolean_SystemBoolean__SystemBoolean"), 3},
		{TEXT("SystemBoolean.__op_UnaryNegation__SystemBoolean__SystemBoolean"), 2},
		{TEXT("SystemByte.__op_Equality__SystemByte_SystemByte__SystemBoolean"), 3},
		{TEXT("SystemByte.__op_Addition__SystemByte_SystemByte__SystemInt32"), 3},
		{TEXT("SystemByteArray.__Get__SystemInt32__SystemByte"), 3},
		{TEXT("SystemByteArray.__Set__SystemInt32_SystemByte__SystemVoid"), 3},
		{TEXT("SystemByteArray.__ctor__SystemInt32__SystemByteArray"), 2},
		{TEXT("SystemInt16.__op_Equality__SystemInt16_SystemInt16__SystemBoolean"), 3},
		{TEXT("SystemInt32.__ToString__SystemString"), 2},
		{TEXT("SystemInt32.__op_Addition__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32.__op_Division__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32.__op_Equality__SystemInt32_SystemInt32__SystemBoolean"), 3},
		{TEXT("SystemInt32.__op_GreaterThanOrEqual__SystemInt32_SystemInt32__SystemBoolean"), 3},
		{TEXT("SystemInt32.__op_GreaterThan__SystemInt32_SystemInt32__SystemBoolean"), 3},
		{TEXT("SystemInt32.__op_Inequality__SystemInt32_SystemInt32__SystemBoolean"), 3},
		{TEXT("SystemInt32.__op_LeftShift__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32.__op_LessThanOrEqual__SystemInt32_SystemInt32__SystemBoolean"), 3},
		{TEXT("SystemInt32.__op_LessThan__SystemInt32_SystemInt32__SystemBoolean"), 3},
		{TEXT("SystemInt32.__op_LogicalAnd__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32.__op_LogicalOr__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32.__op_LogicalXor__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32.__op_Multiplication__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32.__op_Remainder__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32.__op_RightShift__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32.__op_Subtraction__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemInt32.__op_UnaryMinus__SystemInt32__SystemInt32"), 2},
		{TEXT("SystemInt64.__op_Addition__SystemInt64_SystemInt64__SystemInt64"), 3},
		{TEXT("SystemInt64.__op_Division__SystemInt64_SystemInt64__SystemInt64"), 3},
		{TEXT("SystemInt64.__op_Equality__SystemInt64_SystemInt64__SystemBoolean"), 3},
		{TEXT("SystemInt64.__op_GreaterThanOrEqual__SystemInt64_SystemInt64__SystemBoolean"), 3},
		{TEXT("SystemInt64.__op_GreaterThan__SystemInt64_SystemInt64__SystemBoolean"), 3},
		{TEXT("SystemInt64.__op_Inequality__SystemInt64_SystemInt64__SystemBoolean"), 3},
		{TEXT("SystemInt64.__op_LeftShift__SystemInt64_SystemInt32__SystemInt64"), 3},
		{TEXT("SystemInt64.__op_LessThanOrEqual__SystemInt64_SystemInt64__SystemBoolean"), 3},
		{TEXT("SystemInt64.__op_LessThan__SystemInt64_SystemInt64__SystemBoolean"), 3},
		{TEXT("SystemInt64.__op_LogicalAnd__SystemInt64_SystemInt64__SystemInt64"), 3},
		{TEXT("SystemInt64.__op_LogicalOr__SystemInt64_SystemInt64__SystemInt64"), 3},
		{TEXT("SystemInt64.__op_LogicalXor__SystemInt64_SystemInt64__SystemInt64"), 3},
		{TEXT("SystemInt64.__op_Multiplication__SystemInt64_SystemInt64__SystemInt64"), 3},
		{TEXT("SystemInt64.__op_RightShift__SystemInt64_SystemInt32__SystemInt64"), 3},
		{TEXT("SystemInt64.__op_Subtraction__SystemInt64_SystemInt64__SystemInt64"), 3},
		{TEXT("SystemInt64.__op_UnaryMinus__SystemInt64__SystemInt64"), 2},
		{TEXT("SystemSingle.__IsInfinity__SystemSingle__SystemBoolean"), 2},
		{TEXT("SystemSingle.__IsNaN__SystemSingle__SystemBoolean"), 2},
		{TEXT("SystemSingle.__ToString__SystemString"), 2},
		{TEXT("SystemSingle.__op_Addition__SystemSingle_SystemSingle__SystemSingle"), 3},
		{TEXT("SystemSingle.__op_Division__SystemSingle_SystemSingle__SystemSingle"), 3},
		{TEXT("SystemSingle.__op_Equality__SystemSingle_SystemSingle__SystemBoolean"), 3},
		{TEXT("SystemSingle.__op_GreaterThan__SystemSingle_SystemSingle__SystemBoolean"), 3},
		{TEXT("SystemSingle.__op_GreaterThanOrEqual__SystemSingle_SystemSingle__SystemBoolean"), 3},
		{TEXT("SystemSingle.__op_LessThan__SystemSingle_SystemSingle__SystemBoolean"), 3},
		{TEXT("SystemSingle.__op_Multiplication__SystemSingle_SystemSingle__SystemSingle"), 3},
		{TEXT("SystemSingle.__op_Remainder__SystemSingle_SystemSingle__SystemSingle"), 3},
		{TEXT("SystemSingle.__op_Subtraction__SystemSingle_SystemSingle__SystemSingle"), 3},
		{TEXT("SystemSingle.__op_UnaryMinus__SystemSingle__SystemSingle"), 2},
		{TEXT("SystemSingleArray.__ctor__SystemInt32__SystemSingleArray"), 2},

#define RED_UDON_CONVERT_INTRINSIC(Signature, Arity) {Signature, Arity},
#include "Generated/RedUdonConvertIntrinsicManifest.inl"
#undef RED_UDON_CONVERT_INTRINSIC
		{TEXT("SystemString.__Concat__SystemObject_SystemObject__SystemString"), 3},
		{TEXT("SystemString.__Contains__SystemString__SystemBoolean"), 3},
		{TEXT("SystemString.__Format__SystemString_SystemObjectArray__SystemString"), 3},
		{TEXT("SystemString.__Format__SystemString_SystemObject_SystemObject_SystemObject__SystemString"), 5},
		{TEXT("SystemString.__Format__SystemString_SystemObject_SystemObject__SystemString"), 4},
		{TEXT("SystemString.__Format__SystemString_SystemObject__SystemString"), 3},
		{TEXT("SystemString.__IsNullOrEmpty__SystemString__SystemBoolean"), 2},
		{TEXT("SystemString.__StartsWith__SystemString__SystemBoolean"), 3},
		{TEXT("SystemString.__get_Length__SystemInt32"), 2},
		{TEXT("SystemString.__op_Addition__SystemString_SystemString__SystemString"), 3},
		{TEXT("SystemString.__op_Equality__SystemString_SystemString__SystemBoolean"), 3},
		{TEXT("SystemString.__op_Inequality__SystemString_SystemString__SystemBoolean"), 3},
		{TEXT("SystemMath.__Abs__SystemDouble__SystemDouble"), 2},
		{TEXT("SystemMath.__Abs__SystemInt32__SystemInt32"), 2},
		{TEXT("SystemMath.__Abs__SystemSingle__SystemSingle"), 2},
		{TEXT("SystemMath.__Max__SystemDouble_SystemDouble__SystemDouble"), 3},
		{TEXT("SystemMath.__Max__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemMath.__Max__SystemSingle_SystemSingle__SystemSingle"), 3},
		{TEXT("SystemMath.__Min__SystemDouble_SystemDouble__SystemDouble"), 3},
		{TEXT("SystemMath.__Min__SystemInt32_SystemInt32__SystemInt32"), 3},
		{TEXT("SystemMath.__Min__SystemSingle_SystemSingle__SystemSingle"), 3},
		{TEXT("SystemMath.__Pow__SystemDouble_SystemDouble__SystemDouble"), 3},
		{TEXT("SystemMath.__Round__SystemDouble__SystemDouble"), 2},
		{TEXT("SystemMath.__Truncate__SystemDouble__SystemDouble"), 2},
		{TEXT("SystemDateTime.__get_Ticks__SystemInt64"), 2},
		{TEXT("SystemDateTime.__get_UtcNow__SystemDateTime"), 1},
		{TEXT("SystemTimeSpan.__FromHours__SystemDouble__SystemTimeSpan"), 2},
		{TEXT("SystemTimeSpan.__get_TotalMilliseconds__SystemDouble"), 2},
		{TEXT("SystemObject.__Equals__SystemObject__SystemBoolean"), 3},
		{TEXT("SystemObject.__GetType__SystemType"), 2},
		{TEXT("SystemObject.__ToString__SystemString"), 2},
		{TEXT("SystemObject.__op_Equality__SystemObject_SystemObject__SystemBoolean"), 3},
		{TEXT("SystemObject.__op_Inequality__SystemObject_SystemObject__SystemBoolean"), 3},
		{TEXT("SystemType.__op_Equality__SystemType_SystemType__SystemBoolean"), 3},
		{TEXT("UnityEngineComponentArray.__ctor__SystemInt32__UnityEngineComponentArray"), 2},
		{TEXT("VRCSDKBaseUtilities.__IsValid__SystemObject__SystemBoolean"), 2},
		{TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__GetProgramVariable__SystemString__SystemObject"), 3},
		{TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__SetProgramVariable__SystemString_SystemObject__SystemVoid"), 3},
	};
	if (const int32* Count = Intrinsics.Find(ExternName))
	{
		return *Count;
	}
	return INDEX_NONE;
}

bool FRedUdonVM::Initialize(
	URedUdonBehaviourComponent*		  InOwner,
	URedUdonProgram*				  InProgram,
	const TMap<FName, FRedUdonValue>& PublicVariableOverrides)
{
	Reset();

	if (!InOwner || !InProgram)
	{
		return false;
	}

	Owner = InOwner;
	return InitializeHeap(InProgram, PublicVariableOverrides);
}

bool FRedUdonVM::InitializeDebug(URedUdonProgram* InProgram)
{
	Reset();
	static const TMap<FName, FRedUdonValue> NoOverrides;
	return InitializeHeap(InProgram, NoOverrides);
}

bool FRedUdonVM::InitializeHeap(
	URedUdonProgram*				  InProgram,
	const TMap<FName, FRedUdonValue>& PublicVariableOverrides)
{
	if (!InProgram)
	{
		return false;
	}
	if (InProgram->InstructionSetIdentifier != TEXT("UDON"))
	{
		SetError(FString::Printf(TEXT("Unsupported Udon instruction set '%s'"), *InProgram->InstructionSetIdentifier));
		return false;
	}
	if (InProgram->InstructionSetVersion > 1)
	{
		SetError(FString::Printf(TEXT("Unsupported Udon instruction set version %u"), InProgram->InstructionSetVersion));
		return false;
	}
	if (!InProgram->HasValidByteCode())
	{
		SetError(TEXT("Udon program contains invalid or truncated bytecode"));
		return false;
	}

	Program		   = InProgram;
	int32 HeapSize = 0;
	// Null/default temporary parameters can exist in the symbol table without
	// having a serialized HeapDump record. They still need addressable slots for
	// SetProgramVariable, COPY and EXTERN output values.
	for (const TPair<FName, int32>& Symbol : InProgram->Symbols)
	{
		HeapSize = FMath::Max(HeapSize, Symbol.Value + 1);
	}
	for (const FRedUdonHeapVariable& Variable : InProgram->InitialHeap)
	{
		HeapSize = FMath::Max(HeapSize, Variable.Address + 1);
	}
	Heap.SetNum(HeapSize);
	HeapInitialized.Init(false, HeapSize);

	for (const FRedUdonHeapVariable& Variable : InProgram->InitialHeap)
	{
		if (!Heap.IsValidIndex(Variable.Address))
		{
			continue;
		}
		Heap[Variable.Address] = Variable.InitialValue;
		ResolveObjectReference(Heap[Variable.Address]);
		HeapInitialized[Variable.Address] = true;
	}

	// InitialHeap keeps only one representative name per address, while Udon's
	// symbol table may expose several aliases for that same slot. Apply public
	// scene overrides through the complete symbol table after defaults.
	for (const TPair<FName, FRedUdonValue>& Override : PublicVariableOverrides)
	{
		SetHeapValue(Override.Key, Override.Value);
	}

	BindOwnerReferences();

	Status = TEXT("Ready");
	return true;
}

void FRedUdonVM::BindOwnerReferences()
{
	URedUdonProgram*			CurrentProgram = Program.Get();
	URedUdonBehaviourComponent* OwnerComponent = Owner.Get();
	if (!CurrentProgram || !OwnerComponent)
	{
		return;
	}

	UObject* OwnerActor		= OwnerComponent->GetOwner();
	UObject* OwnerTransform = OwnerActor ? OwnerComponent->GetOwner()->GetRootComponent() : nullptr;
	for (const FRedUdonHeapVariable& Variable : CurrentProgram->InitialHeap)
	{
		if (!Heap.IsValidIndex(Variable.Address) || Variable.HeapReferenceType == ERedUdonHeapReferenceType::None)
		{
			continue;
		}
		FRedUdonValue& Value = Heap[Variable.Address];
		Value.Type			 = ERedUdonValueType::Object;
		switch (Variable.HeapReferenceType)
		{
		case ERedUdonHeapReferenceType::GameObject:
			Value.Object = OwnerActor;
			break;
		case ERedUdonHeapReferenceType::Transform:
			Value.Object = OwnerTransform;
			break;
		case ERedUdonHeapReferenceType::UdonBehaviour:
			Value.Object = OwnerComponent;
			break;
		default:
			break;
		}
	}

	// Compatibility for programs saved before heap-reference metadata was
	// decoded. InitialHeap is checked as well as Symbols because old assets may
	// retain only the representative heap name for an address.
	auto BindLegacySymbol = [this, OwnerComponent, OwnerActor, OwnerTransform](FName Symbol, int32 Address)
	{
		if (!Heap.IsValidIndex(Address))
			return;
		const FString Name		 = Symbol.ToString();
		UObject*	  SelfObject = nullptr;
		if (Name.StartsWith(TEXT("_this_VRCUdonUdonBehaviour")) || Name.StartsWith(TEXT("__this_VRCUdonUdonBehaviour")))
			SelfObject = OwnerComponent;
		else if (Name.StartsWith(TEXT("_this_UnityEngineGameObject")) || Name.StartsWith(TEXT("__this_UnityEngineGameObject")))
			SelfObject = OwnerActor;
		else if (Name.StartsWith(TEXT("_this_UnityEngineTransform")) || Name.StartsWith(TEXT("__this_UnityEngineTransform")))
			SelfObject = OwnerTransform;
			if (SelfObject)
			{
				Heap[Address].Type	 = ERedUdonValueType::Object;
				Heap[Address].Object = SelfObject;
				MarkHeapAddressInitialized(static_cast<uint32>(Address));
			}
	};
	for (const FRedUdonHeapVariable& Variable : CurrentProgram->InitialHeap)
	{
		BindLegacySymbol(Variable.Symbol, Variable.Address);
	}
	for (const TPair<FName, int32>& Symbol : CurrentProgram->Symbols)
	{
		BindLegacySymbol(Symbol.Key, Symbol.Value);
	}
}

bool FRedUdonVM::RunEvent(FName EventName)
{
	return StartEvent(EventName);
}

FRedUdonExecutionState FRedUdonVM::CaptureExecutionState() const
{
	FRedUdonExecutionState State;
	State.InstructionPointer	  = InstructionPointer;
	State.BreakpointResumeAddress = BreakpointResumeAddress;
	State.bRunning				  = bRunning;
	State.ExecutionStartTime	  = ExecutionStartTime;
	State.Status				  = Status;
	return State;
}

void FRedUdonVM::RestoreExecutionState(FRedUdonExecutionState&& State)
{
	InstructionPointer		= State.InstructionPointer;
	BreakpointResumeAddress = State.BreakpointResumeAddress;
	bRunning				= State.bRunning;
	ExecutionStartTime		= State.ExecutionStartTime;
	Status					= MoveTemp(State.Status);
}

bool FRedUdonVM::SetHeapValue(FName Symbol, const FRedUdonValue& Value)
{
	const URedUdonProgram* CurrentProgram = Program.Get();
	const int32*		   Address		  = CurrentProgram ? CurrentProgram->Symbols.Find(Symbol) : nullptr;
	FName				   UdonSharpAlias;
	if (!Address && CurrentProgram)
	{
		const FString SymbolString = Symbol.ToString();
		if (SymbolString.StartsWith(TEXT("__")))
		{
			UdonSharpAlias = FName(SymbolString.RightChop(1));
			Address		   = CurrentProgram->Symbols.Find(UdonSharpAlias);
		}
	}
	if (!Address || !Heap.IsValidIndex(*Address))
	{
		return false;
	}
	Heap[*Address] = Value;
	ResolveObjectReference(Heap[*Address]);
	MarkHeapAddressInitialized(static_cast<uint32>(*Address));
	return true;
}

void FRedUdonVM::ResolveObjectReference(FRedUdonValue& Value) const
{
	if (Value.Type != ERedUdonValueType::Object)
	{
		return;
	}

	switch (Value.ObjectStorage)
	{
	case ERedUdonObjectStorage::InlineObject:
		Value.Object = Value.InlineObject;
		break;
	case ERedUdonObjectStorage::ComponentReference:
	{
		AActor* OwnerActor = Owner.IsValid() ? Owner->GetOwner() : nullptr;
		Value.Object = Value.ComponentReference.Reference.GetComponent(OwnerActor);
		break;
	}
	default:
		break;
	}
}

const FRedUdonValue* FRedUdonVM::FindHeapValue(FName Symbol) const
{
	const URedUdonProgram* CurrentProgram = Program.Get();
	const int32*		   Address		  = CurrentProgram ? CurrentProgram->Symbols.Find(Symbol) : nullptr;
	FName				   UdonSharpAlias;
	if (!Address && CurrentProgram)
	{
		const FString SymbolString = Symbol.ToString();
		if (SymbolString.StartsWith(TEXT("__")))
		{
			UdonSharpAlias = FName(SymbolString.RightChop(1));
			Address		   = CurrentProgram->Symbols.Find(UdonSharpAlias);
		}
	}
	return Address && Heap.IsValidIndex(*Address) ? &Heap[*Address] : nullptr;
}

bool FRedUdonVM::StartEvent(FName EventName)
{
	URedUdonProgram* CurrentProgram = Program.Get();
	if (!CurrentProgram || bHalted)
	{
		return false;
	}

	// Scene overrides from older imports may contain serialized null values for
	// VM-owned __this_* slots. Rebind immediately before every event so PIE and
	// nested SendCustomEvent calls always observe the runtime component owner.
	BindOwnerReferences();

	const int32* EventAddress = CurrentProgram->ExportedEvents.Find(EventName);
	FName		 UdonSharpAlias;
	if (!EventAddress)
	{
		const FString EventString = EventName.ToString();
		if (EventString.StartsWith(TEXT("__")))
		{
			UdonSharpAlias = FName(EventString.RightChop(1));
			EventAddress   = CurrentProgram->ExportedEvents.Find(UdonSharpAlias);
		}
	}
	if (!EventAddress)
	{
		return false;
	}
	if (*EventAddress < 0 || *EventAddress + 4 > CurrentProgram->ByteCode.Num() || (*EventAddress % 4) != 0)
	{
		SetError(FString::Printf(TEXT("Invalid event entry point 0x%08X"), *EventAddress));
		return false;
	}

	InstructionPointer		= *EventAddress;
	BreakpointResumeAddress = INDEX_NONE;
	ExecutionStartTime		= FPlatformTime::Seconds();
	bRunning = true;
	Status	 = FString::Printf(TEXT("Running %s"), *EventName.ToString());
	return true;
}

ERedUdonStepResult FRedUdonVM::Step()
{
	URedUdonProgram* CurrentProgram = Program.Get();
	if (!CurrentProgram)
	{
		return ERedUdonStepResult::Halted;
	}
	if (bHalted)
	{
		return ERedUdonStepResult::Error;
	}
	if (!bRunning)
	{
		return ERedUdonStepResult::Halted;
	}
	if (InstructionPointer < 0 || InstructionPointer + 4 > CurrentProgram->ByteCode.Num())
	{
		SetError(FString::Printf(TEXT("Invalid instruction address 0x%08X"), InstructionPointer));
		return ERedUdonStepResult::Error;
	}

	const int32 CurrentAddress	= InstructionPointer;
	ExecutingInstructionAddress = CurrentAddress;
	const ERedUdonOpcode Opcode = static_cast<ERedUdonOpcode>(
		ReadBigEndianUInt32(CurrentProgram->ByteCode.GetData() + InstructionPointer));
	InstructionPointer += 4;

	auto ReadOperand = [this, CurrentProgram](uint32& OutOperand)
	{
		if (InstructionPointer + 4 > CurrentProgram->ByteCode.Num())
		{
			SetError(TEXT("Truncated instruction operand"));
			return false;
		}
		OutOperand = ReadBigEndianUInt32(CurrentProgram->ByteCode.GetData() + InstructionPointer);
		InstructionPointer += 4;
		return true;
	};

	uint32 Operand = 0;
	switch (Opcode)
	{
	case ERedUdonOpcode::Nop:
	case ERedUdonOpcode::Annotation:
		if (Opcode == ERedUdonOpcode::Annotation && !ReadOperand(Operand))
		{
			return ERedUdonStepResult::Error;
		}
		break;
	case ERedUdonOpcode::Push:
		if (!ReadOperand(Operand))
			return ERedUdonStepResult::Error;
		Stack.Add(Operand);
		break;
	case ERedUdonOpcode::Pop:
		if (Stack.IsEmpty())
		{
			SetError(TEXT("POP on an empty stack"));
			return ERedUdonStepResult::Error;
		}
		Stack.Pop(EAllowShrinking::No);
		break;
	case ERedUdonOpcode::Copy:
		if (Stack.Num() < 2)
		{
			SetError(FString::Printf(
				TEXT("COPY requires two heap addresses on the stack at 0x%08X (stack depth %d)"),
				CurrentAddress,
				Stack.Num()));
			return ERedUdonStepResult::Error;
		}
		{
			const uint32 Destination = Stack.Pop(EAllowShrinking::No);
			const uint32 Source		 = Stack.Pop(EAllowShrinking::No);
			if (!IsValidHeapAddress(Source) || !IsValidHeapAddress(Destination))
			{
				SetError(TEXT("COPY references an invalid heap address"));
				return ERedUdonStepResult::Error;
			}
			if (!IsHeapAddressInitialized(Source))
			{
				SetError(FString::Printf(TEXT("COPY source heap address 0x%08X is uninitialized"), Source));
				return ERedUdonStepResult::Error;
			}
			if (IsArray(Heap[Source]))
			{
				if (!Heap[Source].SharedArray)
				{
					URedUdonBoxedValue* SharedArray = NewObject<URedUdonBoxedValue>(GetTransientPackage());
					SharedArray->Value				= Heap[Source];
					SharedArray->Value.SharedArray	= nullptr;
					Heap[Source].SharedArray		= SharedArray;
				}
				Heap[Destination] = Heap[Source];
			}
			else
			{
				Heap[Destination] = Heap[Source];
			}
			MarkHeapAddressInitialized(Destination);
		}
		break;
	case ERedUdonOpcode::Jump:
		if (!ReadOperand(Operand))
			return ERedUdonStepResult::Error;
		if (!CheckExecutionTimeLimit())
			return ERedUdonStepResult::Error;
		return JumpTo(Operand);
	case ERedUdonOpcode::JumpIfFalse:
		if (!ReadOperand(Operand))
			return ERedUdonStepResult::Error;
		if (!CheckExecutionTimeLimit())
			return ERedUdonStepResult::Error;
		if (Stack.IsEmpty())
		{
			SetError(TEXT("JUMP_IF_FALSE requires a heap address on the stack"));
			return ERedUdonStepResult::Error;
		}
		{
			const uint32 ConditionAddress = Stack.Pop(EAllowShrinking::No);
			if (!IsValidHeapAddress(ConditionAddress))
			{
				SetError(TEXT("JUMP_IF_FALSE references an invalid heap address"));
				return ERedUdonStepResult::Error;
			}
			if (!IsHeapAddressInitialized(ConditionAddress) || Heap[ConditionAddress].Type != ERedUdonValueType::Boolean)
			{
				SetError(TEXT("JUMP_IF_FALSE operand must be a System.Boolean heap variable"));
				return ERedUdonStepResult::Error;
			}
			if (!Heap[ConditionAddress].Boolean)
			{
				return JumpTo(Operand);
			}
		}
		break;
	case ERedUdonOpcode::JumpIndirect:
		if (!ReadOperand(Operand))
			return ERedUdonStepResult::Error;
		if (!CheckExecutionTimeLimit())
			return ERedUdonStepResult::Error;
		if (!IsValidHeapAddress(Operand))
		{
			SetError(TEXT("JUMP_INDIRECT references an invalid heap address"));
			return ERedUdonStepResult::Error;
		}
		if (!IsHeapAddressInitialized(Operand) || Heap[Operand].Type != ERedUdonValueType::UInt32)
		{
			SetError(TEXT("JUMP_INDIRECT operand must be a System.UInt32 heap variable"));
			return ERedUdonStepResult::Error;
		}
		{
			const uint32 TargetAddress = Heap[Operand].UInt32;
			return JumpTo(TargetAddress);
		}
	case ERedUdonOpcode::Extern:
		if (!ReadOperand(Operand))
			return ERedUdonStepResult::Error;
		if (!CheckExecutionTimeLimit())
			return ERedUdonStepResult::Error;
		return ExecuteExtern(Operand, CurrentAddress);
	default:
		SetError(FString::Printf(TEXT("Unknown opcode at 0x%08X"), CurrentAddress));
		return ERedUdonStepResult::Error;
	}

	Status = FString::Printf(TEXT("Paused at 0x%08X"), InstructionPointer);
	return ERedUdonStepResult::Executed;
}

ERedUdonStepResult FRedUdonVM::ExecuteExtern(uint32 ExternNameAddress, int32 InstructionAddress)
{
	if (!IsValidHeapAddress(ExternNameAddress))
	{
		SetError(TEXT("EXTERN references an invalid heap address"));
		return ERedUdonStepResult::Error;
	}
	if (!IsHeapAddressInitialized(ExternNameAddress) || Heap[ExternNameAddress].Type != ERedUdonValueType::String)
	{
		SetError(TEXT("EXTERN operand must be a System.String heap variable"));
		return ERedUdonStepResult::Error;
	}

	const FName	  ExternName(*Heap[ExternNameAddress].String);
	const FString ExternString				 = ExternName.ToString();
	const int32   IntrinsicParameterCount = GetIntrinsicExternParameterCount(ExternName);
	const bool	  bKnownIntrinsic		 = IntrinsicParameterCount != INDEX_NONE;
	auto		  ValidateIntrinsicArguments = [this, &ExternString, IntrinsicParameterCount](int32 Count, TArray<uint32>& OutAddresses)
	{
		if (IntrinsicParameterCount != INDEX_NONE && Count != IntrinsicParameterCount)
		{
			SetError(FString::Printf(
				TEXT("EXTERN '%s' handler arity %d does not match SDK manifest arity %d"),
				*ExternString,
				Count,
				IntrinsicParameterCount));
			return false;
		}
		if (Stack.Num() < Count)
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' requires %d stack argument(s)"), *ExternString, Count));
			return false;
		}
		const int32 FirstArgument = Stack.Num() - Count;
		OutAddresses.Append(Stack.GetData() + FirstArgument, Count);
		for (uint32 Address : OutAddresses)
		{
			if (!IsValidHeapAddress(Address))
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' references invalid heap argument 0x%08X"), *ExternString, Address));
				return false;
			}
		}
		Stack.RemoveAt(FirstArgument, Count, EAllowShrinking::No);
		return true;
	};
	auto CompleteIntrinsic = [this, &ExternString]()
	{
		Status = FString::Printf(TEXT("Executed EXTERN %s"), *ExternString);
		return ERedUdonStepResult::Executed;
	};
	if (bKnownIntrinsic && ExternString.StartsWith(TEXT("SystemInt32.__op_")))
	{
		const bool bUnary = ExternString.Contains(TEXT("UnaryMinus"));
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(bUnary ? 2 : 3, Addresses))
			return ERedUdonStepResult::Error;
		if (Heap[Addresses[0]].Type != ERedUdonValueType::Int32 || (!bUnary && Heap[Addresses[1]].Type != ERedUdonValueType::Int32))
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' expected System.Int32 operands"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		const int32 A = Heap[Addresses[0]].Int32;
		const int32 B = bUnary ? 0 : Heap[Addresses[1]].Int32;
		FRedUdonValue& Result = Heap[Addresses.Last()];
		if (ExternString.Contains(TEXT("Equality")) || ExternString.Contains(TEXT("Inequality")) || ExternString.Contains(TEXT("LessThan")) || ExternString.Contains(TEXT("GreaterThan")))
		{
			Result.Type = ERedUdonValueType::Boolean;
			if (ExternString.Contains(TEXT("Inequality"))) Result.Boolean = A != B;
			else if (ExternString.Contains(TEXT("LessThanOrEqual"))) Result.Boolean = A <= B;
			else if (ExternString.Contains(TEXT("GreaterThanOrEqual"))) Result.Boolean = A >= B;
			else if (ExternString.Contains(TEXT("LessThan"))) Result.Boolean = A < B;
			else if (ExternString.Contains(TEXT("GreaterThan"))) Result.Boolean = A > B;
			else Result.Boolean = A == B;
			return CompleteIntrinsic();
		}
		uint32 IntegerResult = 0;
		if (ExternString.Contains(TEXT("Addition"))) IntegerResult = static_cast<uint32>(A) + static_cast<uint32>(B);
		else if (ExternString.Contains(TEXT("Subtraction"))) IntegerResult = static_cast<uint32>(A) - static_cast<uint32>(B);
		else if (ExternString.Contains(TEXT("Multiplication"))) IntegerResult = static_cast<uint32>(A) * static_cast<uint32>(B);
		else if (ExternString.Contains(TEXT("Division")) || ExternString.Contains(TEXT("Remainder")))
		{
			if (B == 0 || (A == MIN_int32 && B == -1))
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' failed because of division overflow"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			IntegerResult = static_cast<uint32>(ExternString.Contains(TEXT("Remainder")) ? A % B : A / B);
		}
		else if (ExternString.Contains(TEXT("LeftShift"))) IntegerResult = static_cast<uint32>(A) << (B & 0x1F);
		else if (ExternString.Contains(TEXT("RightShift")))
		{
			const int32 Shift = B & 0x1F;
			IntegerResult = A >= 0 ? static_cast<uint32>(A) >> Shift : ~(~static_cast<uint32>(A) >> Shift);
		}
		else if (ExternString.Contains(TEXT("LogicalAnd"))) IntegerResult = static_cast<uint32>(A) & static_cast<uint32>(B);
		else if (ExternString.Contains(TEXT("LogicalOr"))) IntegerResult = static_cast<uint32>(A) | static_cast<uint32>(B);
		else if (ExternString.Contains(TEXT("LogicalXor"))) IntegerResult = static_cast<uint32>(A) ^ static_cast<uint32>(B);
		else if (ExternString.Contains(TEXT("UnaryMinus"))) IntegerResult = 0u - static_cast<uint32>(A);
		else
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' has no System.Int32 operation handler"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		Result.Type = ERedUdonValueType::Int32;
		Result.Int32 = static_cast<int32>(IntegerResult);
		return CompleteIntrinsic();
	}
	if (bKnownIntrinsic && ExternString.StartsWith(TEXT("SystemInt64.__op_")))
	{
		const bool bUnary = ExternString.Contains(TEXT("UnaryMinus"));
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(bUnary ? 2 : 3, Addresses))
			return ERedUdonStepResult::Error;
		const FRedUdonValue& AValue = Heap[Addresses[0]];
		if (AValue.Type != ERedUdonValueType::Int64)
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' expected a System.Int64 left operand"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		const int64 A = AValue.Int64;
		int64 B = 0;
		int32 Shift = 0;
		if (!bUnary)
		{
			const FRedUdonValue& BValue = Heap[Addresses[1]];
			if (ExternString.Contains(TEXT("Shift")))
			{
				if (BValue.Type != ERedUdonValueType::Int32)
				{
					SetError(FString::Printf(TEXT("EXTERN '%s' expected a System.Int32 shift operand"), *ExternString));
					return ERedUdonStepResult::Error;
				}
				Shift = BValue.Int32 & 0x3F;
			}
			else if (BValue.Type == ERedUdonValueType::Int64)
				B = BValue.Int64;
			else
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' expected a System.Int64 right operand"), *ExternString));
				return ERedUdonStepResult::Error;
			}
		}

		FRedUdonValue& Result = Heap[Addresses.Last()];
		if (ExternString.Contains(TEXT("Equality")) || ExternString.Contains(TEXT("Inequality")) || ExternString.Contains(TEXT("LessThan")) || ExternString.Contains(TEXT("GreaterThan")))
		{
			Result.Type = ERedUdonValueType::Boolean;
			if (ExternString.Contains(TEXT("Inequality")))
				Result.Boolean = A != B;
			else if (ExternString.Contains(TEXT("LessThanOrEqual")))
				Result.Boolean = A <= B;
			else if (ExternString.Contains(TEXT("GreaterThanOrEqual")))
				Result.Boolean = A >= B;
			else if (ExternString.Contains(TEXT("LessThan")))
				Result.Boolean = A < B;
			else if (ExternString.Contains(TEXT("GreaterThan")))
				Result.Boolean = A > B;
			else
				Result.Boolean = A == B;
			return CompleteIntrinsic();
		}

		uint64 IntegerResult = 0;
		if (ExternString.Contains(TEXT("Addition")))
			IntegerResult = static_cast<uint64>(A) + static_cast<uint64>(B);
		else if (ExternString.Contains(TEXT("Subtraction")))
			IntegerResult = static_cast<uint64>(A) - static_cast<uint64>(B);
		else if (ExternString.Contains(TEXT("Multiplication")))
			IntegerResult = static_cast<uint64>(A) * static_cast<uint64>(B);
		else if (ExternString.Contains(TEXT("Division")))
		{
			if (B == 0 || (A == MIN_int64 && B == -1))
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' failed because of division overflow"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			IntegerResult = static_cast<uint64>(A / B);
		}
		else if (ExternString.Contains(TEXT("LeftShift")))
			IntegerResult = static_cast<uint64>(A) << Shift;
		else if (ExternString.Contains(TEXT("RightShift")))
			IntegerResult = A >= 0 ? static_cast<uint64>(A) >> Shift : ~(~static_cast<uint64>(A) >> Shift);
		else if (ExternString.Contains(TEXT("LogicalAnd")))
			IntegerResult = static_cast<uint64>(A) & static_cast<uint64>(B);
		else if (ExternString.Contains(TEXT("LogicalOr")))
			IntegerResult = static_cast<uint64>(A) | static_cast<uint64>(B);
		else if (ExternString.Contains(TEXT("LogicalXor")))
			IntegerResult = static_cast<uint64>(A) ^ static_cast<uint64>(B);
		else if (ExternString.Contains(TEXT("UnaryMinus")))
			IntegerResult = 0 - static_cast<uint64>(A);
		else
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' has no System.Int64 operation handler"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		Result.Type = ERedUdonValueType::Int64;
		Result.Int64 = static_cast<int64>(IntegerResult);
		return CompleteIntrinsic();
	}
	if (bKnownIntrinsic && (ExternString.StartsWith(TEXT("SystemBoolean.")) || ExternString.StartsWith(TEXT("SystemByte.")) || ExternString.StartsWith(TEXT("SystemInt16.")) || ExternString.StartsWith(TEXT("SystemInt32.")) || ExternString.StartsWith(TEXT("SystemInt64.")) || ExternString.StartsWith(TEXT("SystemSingle."))) && ExternString.Contains(TEXT(".__op_")))
	{
		const bool	   bUnary = ExternString.Contains(TEXT("UnaryNegation")) || ExternString.Contains(TEXT("UnaryMinus"));
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(bUnary ? 2 : 3, Addresses))
			return ERedUdonStepResult::Error;
		long double A = 0.0L, B = 0.0L;
		if (!TryGetNumericValue(Heap[Addresses[0]], A) || (!bUnary && !TryGetNumericValue(Heap[Addresses[1]], B)))
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' received a non-numeric value"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		FRedUdonValue& Result = Heap[Addresses.Last()];
		if (ExternString.Contains(TEXT("Equality")) || ExternString.Contains(TEXT("Inequality")) || ExternString.Contains(TEXT("LessThan")) || ExternString.Contains(TEXT("GreaterThan")) || ExternString.StartsWith(TEXT("SystemBoolean.")))
		{
			Result.Type = ERedUdonValueType::Boolean;
			if (ExternString.StartsWith(TEXT("SystemBoolean.")) && (ExternString.Contains(TEXT("ConditionalAnd")) || ExternString.Contains(TEXT("LogicalAnd"))))
				Result.Boolean = A != 0.0L && B != 0.0L;
			else if (ExternString.StartsWith(TEXT("SystemBoolean.")) && (ExternString.Contains(TEXT("ConditionalOr")) || ExternString.Contains(TEXT("LogicalOr"))))
				Result.Boolean = A != 0.0L || B != 0.0L;
			else if (ExternString.StartsWith(TEXT("SystemBoolean.")) && (ExternString.Contains(TEXT("ConditionalXor")) || ExternString.Contains(TEXT("LogicalXor"))))
				Result.Boolean = (A != 0.0L) != (B != 0.0L);
			else if (ExternString.Contains(TEXT("Inequality")))
				Result.Boolean = A != B;
			else if (ExternString.Contains(TEXT("LessThanOrEqual")))
				Result.Boolean = A <= B;
			else if (ExternString.Contains(TEXT("GreaterThanOrEqual")))
				Result.Boolean = A >= B;
			else if (ExternString.Contains(TEXT("LessThan")))
				Result.Boolean = A < B;
			else if (ExternString.Contains(TEXT("GreaterThan")))
				Result.Boolean = A > B;
			else if (ExternString.Contains(TEXT("UnaryNegation")))
				Result.Boolean = A == 0.0L;
			else
				Result.Boolean = A == B;
			return CompleteIntrinsic();
		}
		long double NumericResult = 0.0L;
		if (ExternString.Contains(TEXT("Addition")))
			NumericResult = A + B;
		else if (ExternString.Contains(TEXT("Subtraction")))
			NumericResult = A - B;
		else if (ExternString.Contains(TEXT("Multiplication")))
			NumericResult = A * B;
		else if (ExternString.Contains(TEXT("Division")))
		{
			if (B == 0.0L && !ExternString.EndsWith(TEXT("__SystemSingle")))
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' attempted integer division by zero"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			NumericResult = A / B;
		}
		else if (ExternString.Contains(TEXT("Remainder")) || ExternString.Contains(TEXT("Modulus")))
		{
			if (B == 0.0L && !ExternString.EndsWith(TEXT("__SystemSingle")))
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' attempted integer remainder by zero"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			NumericResult = FMath::Fmod(static_cast<double>(A), static_cast<double>(B));
		}
		else if (ExternString.Contains(TEXT("LeftShift")))
		{
			const int32 ShiftMask = ExternString.EndsWith(TEXT("__SystemInt64")) ? 0x3F : 0x1F;
			NumericResult = static_cast<int64>(A) << (static_cast<int32>(B) & ShiftMask);
		}
		else if (ExternString.Contains(TEXT("RightShift")))
		{
			const int32 ShiftMask = ExternString.EndsWith(TEXT("__SystemInt64")) ? 0x3F : 0x1F;
			NumericResult = static_cast<int64>(A) >> (static_cast<int32>(B) & ShiftMask);
		}
		else if (ExternString.Contains(TEXT("LogicalAnd")))
			NumericResult = static_cast<int64>(A) & static_cast<int64>(B);
		else if (ExternString.Contains(TEXT("LogicalOr")))
			NumericResult = static_cast<int64>(A) | static_cast<int64>(B);
		else if (ExternString.Contains(TEXT("LogicalXor")))
			NumericResult = static_cast<int64>(A) ^ static_cast<int64>(B);
		else if (ExternString.Contains(TEXT("UnaryMinus")))
			NumericResult = -A;
		else
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' has no numeric operation handler"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		if (ExternString.EndsWith(TEXT("__SystemSingle")))
		{
			Result.Type	 = ERedUdonValueType::Float;
			Result.Float = static_cast<float>(NumericResult);
		}
		else if (ExternString.EndsWith(TEXT("__SystemInt64")))
		{
			Result.Type	 = ERedUdonValueType::Int64;
			Result.Int64 = static_cast<int64>(NumericResult);
		}
		else
		{
			Result.Type	 = ERedUdonValueType::Int32;
			Result.Int32 = static_cast<int32>(NumericResult);
		}
		return CompleteIntrinsic();
	}
	if (bKnownIntrinsic && ExternString.Contains(TEXT(".__ToString__SystemString")))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		Heap[Addresses[1]].Type	  = ERedUdonValueType::String;
		Heap[Addresses[1]].String = ValueToString(Heap[Addresses[0]]);
		return CompleteIntrinsic();
	}
	if (ExternString == TEXT("SystemSingle.__IsNaN__SystemSingle__SystemBoolean") || ExternString == TEXT("SystemSingle.__IsInfinity__SystemSingle__SystemBoolean"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		long double Value = 0.0L;
		TryGetNumericValue(Heap[Addresses[0]], Value);
		Heap[Addresses[1]].Type	   = ERedUdonValueType::Boolean;
		Heap[Addresses[1]].Boolean = ExternString.Contains(TEXT("IsNaN")) ? FMath::IsNaN(static_cast<double>(Value)) : !FMath::IsFinite(static_cast<double>(Value));
		return CompleteIntrinsic();
	}
	if (ExternString == TEXT("VRCSDKBaseUtilities.__IsValid__SystemObject__SystemBoolean"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;

		const FRedUdonValue& Value	  = Heap[Addresses[0]];
		bool				 bIsValid = Value.Type != ERedUdonValueType::None;
		if (Value.Type == ERedUdonValueType::Object)
		{
			bIsValid = IsValid(Value.Object);
		}

		FRedUdonValue& Result = Heap[Addresses[1]];
		Result.Type			  = ERedUdonValueType::Boolean;
		Result.Boolean		  = bIsValid;
		return CompleteIntrinsic();
	}
	if (ExternString == TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__GetProgramVariable__SystemString__SystemObject"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(3, Addresses))
			return ERedUdonStepResult::Error;
		URedUdonBehaviourComponent* Target = Cast<URedUdonBehaviourComponent>(Heap[Addresses[0]].Object);
		if (!Target || !Target->GetProgramVariable(FName(Heap[Addresses[1]].String), Heap[Addresses[2]]))
		{
			Heap[Addresses[2]] = FRedUdonValue();
		}
		Status = FString::Printf(TEXT("Executed EXTERN %s"), *ExternString);
		return ERedUdonStepResult::Executed;
	}
	if (ExternString == TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__SetProgramVariable__SystemString_SystemObject__SystemVoid"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(3, Addresses))
			return ERedUdonStepResult::Error;
		URedUdonBehaviourComponent* Target = Cast<URedUdonBehaviourComponent>(Heap[Addresses[0]].Object);
		if (!Target || !Target->SetProgramVariable(FName(Heap[Addresses[1]].String), Heap[Addresses[2]]))
		{
			FString CandidateSymbols;
			if (Target && Target->Program)
			{
				for (const TPair<FName, int32>& Symbol : Target->Program->Symbols)
				{
					const FString Name = Symbol.Key.ToString();
					if (Name.Contains(TEXT("param"), ESearchCase::IgnoreCase) || Name.Contains(TEXT("player"), ESearchCase::IgnoreCase))
					{
						if (!CandidateSymbols.IsEmpty())
							CandidateSymbols += TEXT(", ");
						CandidateSymbols += Name;
					}
				}
			}
			SetError(FString::Printf(
				TEXT("EXTERN '%s' could not set program variable '%s' on '%s' (candidate symbols: %s)"),
				*ExternString,
				*Heap[Addresses[1]].String,
				Target && Target->GetOwner() ? *Target->GetOwner()->GetPathName() : TEXT("null"),
				*CandidateSymbols));
			return ERedUdonStepResult::Error;
		}
		Status = FString::Printf(TEXT("Executed EXTERN %s"), *ExternString);
		return ERedUdonStepResult::Executed;
	}
	if (bKnownIntrinsic && ExternString.Contains(TEXT("Array.__ctor__SystemInt32__")))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		long double NumericLength = 0.0L;
		if (!TryGetNumericValue(Heap[Addresses[0]], NumericLength) || NumericLength < 0.0L || NumericLength > 1000000.0L)
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' received an invalid array length"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		const int32	   Length = static_cast<int32>(NumericLength);
		FRedUdonValue& Result = Heap[Addresses[1]];
		Result				  = FRedUdonValue();
		if (ExternString.StartsWith(TEXT("SystemBooleanArray")))
		{
			Result.Type = ERedUdonValueType::BooleanArray;
			Result.Booleans.SetNum(Length);
		}
		else if (ExternString.StartsWith(TEXT("SystemInt32Array")))
		{
			Result.Type = ERedUdonValueType::Int32Array;
			Result.Int32s.SetNumZeroed(Length);
		}
		else if (ExternString.StartsWith(TEXT("SystemUInt32Array")))
		{
			Result.Type = ERedUdonValueType::UInt32Array;
			Result.UInt32s.SetNumZeroed(Length);
		}
		else if (ExternString.StartsWith(TEXT("SystemByteArray")))
		{
			Result.Type = ERedUdonValueType::UInt32Array;
			Result.UInt32s.SetNumZeroed(Length);
		}
		else if (ExternString.StartsWith(TEXT("SystemInt64Array")))
		{
			Result.Type = ERedUdonValueType::Int64Array;
			Result.Int64s.SetNumZeroed(Length);
		}
		else if (ExternString.StartsWith(TEXT("SystemUInt64Array")))
		{
			Result.Type = ERedUdonValueType::UInt64Array;
			Result.UInt64s.SetNumZeroed(Length);
		}
		else if (ExternString.StartsWith(TEXT("SystemSingleArray")))
		{
			Result.Type = ERedUdonValueType::FloatArray;
			Result.Floats.SetNumZeroed(Length);
		}
		else if (ExternString.StartsWith(TEXT("SystemDoubleArray")))
		{
			Result.Type = ERedUdonValueType::DoubleArray;
			Result.Doubles.SetNumZeroed(Length);
		}
		else if (ExternString.StartsWith(TEXT("SystemStringArray")))
		{
			Result.Type = ERedUdonValueType::StringArray;
			Result.Strings.SetNum(Length);
		}
		else if (ExternString.StartsWith(TEXT("UnityEngineVector3Array")))
		{
			Result.Type = ERedUdonValueType::Vector3Array;
			Result.Vector3s.SetNum(Length);
		}
		else if (ExternString.StartsWith(TEXT("UnityEngineQuaternionArray")))
		{
			Result.Type = ERedUdonValueType::QuaternionArray;
			Result.Quaternions.SetNum(Length);
		}
		else if (ExternString.StartsWith(TEXT("UnityEngineColorArray")))
		{
			Result.Type = ERedUdonValueType::ColorArray;
			Result.Colors.SetNum(Length);
		}
		else if (ExternString.StartsWith(TEXT("UnityEngineMatrix4x4Array")))
		{
			Result.Type = ERedUdonValueType::Matrix4x4Array;
			Result.Matrices.SetNum(Length);
		}
		else
		{
			Result.Type = ERedUdonValueType::ObjectArray;
			Result.Objects.SetNum(Length);
			Result.BoxedValues.SetNum(Length);
		}
		Status = FString::Printf(TEXT("Executed EXTERN %s"), *ExternString);
		return ERedUdonStepResult::Executed;
	}
	if (ExternString == TEXT("SystemBoolean.__op_UnaryNegation__SystemBoolean__SystemBoolean"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		long double Value = 0.0L;
		if (!TryGetNumericValue(Heap[Addresses[0]], Value))
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' received a non-boolean value"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		Heap[Addresses[1]].Type	   = ERedUdonValueType::Boolean;
		Heap[Addresses[1]].Boolean = Value == 0.0L;
		return ERedUdonStepResult::Executed;
	}
	if (ExternString == TEXT("SystemInt64.__op_Equality__SystemInt64_SystemInt64__SystemBoolean") || ExternString == TEXT("SystemObject.__Equals__SystemObject__SystemBoolean") || ExternString == TEXT("SystemObject.__op_Equality__SystemObject_SystemObject__SystemBoolean") || ExternString == TEXT("SystemObject.__op_Inequality__SystemObject_SystemObject__SystemBoolean"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(3, Addresses))
			return ERedUdonStepResult::Error;
		bool bEqual = AreValuesEqual(Heap[Addresses[0]], Heap[Addresses[1]]);
		if (ExternString.Contains(TEXT("Inequality")))
			bEqual = !bEqual;
		Heap[Addresses[2]].Type	   = ERedUdonValueType::Boolean;
		Heap[Addresses[2]].Boolean = bEqual;
		return ERedUdonStepResult::Executed;
	}
	if (bKnownIntrinsic && ExternString.StartsWith(TEXT("SystemConvert.__To")))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		long double Numeric = 0.0L;
		bool bConverted = TryGetNumericValue(Heap[Addresses[0]], Numeric);
		if (!bConverted && Heap[Addresses[0]].Type == ERedUdonValueType::String)
		{
			if (ExternString.Contains(TEXT("ToBoolean")))
			{
				if (Heap[Addresses[0]].String.Equals(TEXT("True"), ESearchCase::IgnoreCase))
				{
					Numeric = 1.0L;
					bConverted = true;
				}
				else if (Heap[Addresses[0]].String.Equals(TEXT("False"), ESearchCase::IgnoreCase))
				{
					Numeric = 0.0L;
					bConverted = true;
				}
			}
			else
			{
				double Parsed = 0.0;
				bConverted = LexTryParseString(Parsed, *Heap[Addresses[0]].String);
				Numeric = Parsed;
			}
		}
		else if (!bConverted && Heap[Addresses[0]].Type == ERedUdonValueType::Object && !Heap[Addresses[0]].Object)
		{
			bConverted = true;
			Numeric = 0.0L;
		}
		const bool bFloatingDestination = ExternString.Contains(TEXT("ToSingle")) || ExternString.Contains(TEXT("ToDouble"));
		if (!bConverted || (!bFloatingDestination && !FMath::IsFinite(static_cast<double>(Numeric))))
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' could not convert its input value"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		FRedUdonValue& Result = Heap[Addresses[1]];
		if (ExternString.Contains(TEXT("ToBoolean")))
		{
			Result.Type = ERedUdonValueType::Boolean;
			Result.Boolean = Numeric != 0.0L;
		}
		else if (ExternString.Contains(TEXT("ToInt16")) || ExternString.Contains(TEXT("ToInt32")) || ExternString.Contains(TEXT("ToSByte")))
		{
			const long double Rounded = FMath::RoundHalfToEven(static_cast<double>(Numeric));
			const long double Minimum = ExternString.Contains(TEXT("ToSByte")) ? -128.0L
				: ExternString.Contains(TEXT("ToInt16")) ? -32768.0L
				: static_cast<long double>(MIN_int32);
			const long double Maximum = ExternString.Contains(TEXT("ToSByte")) ? 127.0L
				: ExternString.Contains(TEXT("ToInt16")) ? 32767.0L
				: static_cast<long double>(MAX_int32);
			if (Rounded < Minimum || Rounded > Maximum)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' overflowed System.Int32"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			Result.Type	 = ERedUdonValueType::Int32;
			Result.Int32 = static_cast<int32>(Rounded);
		}
		else if (ExternString.Contains(TEXT("ToUInt16")) || ExternString.Contains(TEXT("ToUInt32")) || ExternString.Contains(TEXT("ToByte")))
		{
			const long double Rounded = FMath::RoundHalfToEven(static_cast<double>(Numeric));
			const long double Maximum = ExternString.Contains(TEXT("ToByte")) ? 255.0L
				: ExternString.Contains(TEXT("ToUInt16")) ? 65535.0L
				: static_cast<long double>(MAX_uint32);
			if (Rounded < 0.0L || Rounded > Maximum)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' overflowed its unsigned result type"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			Result.Type	  = ERedUdonValueType::UInt32;
			Result.UInt32 = static_cast<uint32>(Rounded);
		}
		else if (ExternString.Contains(TEXT("ToUInt64")))
		{
			if (Heap[Addresses[0]].Type == ERedUdonValueType::UInt64)
			{
				Result.Type = ERedUdonValueType::UInt64;
				Result.UInt64 = Heap[Addresses[0]].UInt64;
			}
			else
			{
				const long double Rounded = FMath::RoundHalfToEven(static_cast<double>(Numeric));
				if (Rounded < 0.0L || Rounded >= 18446744073709551616.0L)
				{
					SetError(FString::Printf(TEXT("EXTERN '%s' overflowed System.UInt64"), *ExternString));
					return ERedUdonStepResult::Error;
				}
				Result.Type = ERedUdonValueType::UInt64;
				Result.UInt64 = static_cast<uint64>(Rounded);
			}
		}
		else if (ExternString.Contains(TEXT("ToInt64")))
		{
			if (Heap[Addresses[0]].Type == ERedUdonValueType::Int64)
			{
				Result.Type = ERedUdonValueType::Int64;
				Result.Int64 = Heap[Addresses[0]].Int64;
				return ERedUdonStepResult::Executed;
			}
			if (Heap[Addresses[0]].Type == ERedUdonValueType::UInt64)
			{
				if (Heap[Addresses[0]].UInt64 > static_cast<uint64>(MAX_int64))
				{
					SetError(FString::Printf(TEXT("EXTERN '%s' overflowed System.Int64"), *ExternString));
					return ERedUdonStepResult::Error;
				}
				Result.Type = ERedUdonValueType::Int64;
				Result.Int64 = static_cast<int64>(Heap[Addresses[0]].UInt64);
				return ERedUdonStepResult::Executed;
			}
			const long double Rounded = FMath::RoundHalfToEven(static_cast<double>(Numeric));
			if (Rounded < -9223372036854775808.0L || Rounded >= 9223372036854775808.0L)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' overflowed System.Int64"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			Result.Type	 = ERedUdonValueType::Int64;
			Result.Int64 = static_cast<int64>(Rounded);
		}
		else if (ExternString.Contains(TEXT("ToDouble")))
		{
			Result.Type = ERedUdonValueType::Double;
			Result.Double = static_cast<double>(Numeric);
		}
		else
		{
			Result.Type	 = ERedUdonValueType::Float;
			Result.Float = static_cast<float>(Numeric);
		}
		return ERedUdonStepResult::Executed;
	}
	if (bKnownIntrinsic && ExternString.StartsWith(TEXT("SystemString.__Format__")))
	{
		int32 ArgumentCount = 1;
		if (ExternString.Contains(TEXT("_SystemObject_SystemObject_SystemObject__")))
			ArgumentCount = 3;
		else if (ExternString.Contains(TEXT("_SystemObject_SystemObject__")))
			ArgumentCount = 2;
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(ArgumentCount + 2, Addresses))
			return ERedUdonStepResult::Error;
		if (Heap[Addresses[0]].Type != ERedUdonValueType::String)
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' requires a non-null format string"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		TArray<FRedUdonValue> Arguments;
		if (ExternString.Contains(TEXT("SystemObjectArray")))
		{
			const FRedUdonValue& Values = Heap[Addresses[1]];
			const int32 Length = GetArrayLength(Values);
			if (Length == INDEX_NONE)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' requires System.Object[] arguments"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			for (int32 Index = 0; Index < Length; ++Index)
			{
				FRedUdonValue Item;
				GetArrayElement(Values, Index, Item);
				Arguments.Add(MoveTemp(Item));
			}
		}
		else
		{
			for (int32 Index = 0; Index < ArgumentCount; ++Index)
				Arguments.Add(Heap[Addresses[Index + 1]]);
		}
		auto FormatArgument = [](const FRedUdonValue& Value, const FString& Specifier)
		{
			if (Value.Type == ERedUdonValueType::None || (Value.Type == ERedUdonValueType::Object && !Value.Object))
				return FString();
			if (Specifier.IsEmpty())
				return FRedUdonVM::ValueToString(Value);
			const TCHAR Code = FChar::ToUpper(Specifier[0]);
			int32 Precision = 0;
			if (Specifier.Len() > 1 && !LexTryParseString(Precision, *Specifier.Mid(1)))
				return FRedUdonVM::ValueToString(Value);
			if (Code == TEXT('F'))
			{
				long double Numeric = 0.0L;
				if (FRedUdonVM::TryGetNumericValue(Value, Numeric))
					return FString::Printf(TEXT("%.*f"), Specifier.Len() > 1 ? Precision : 2, static_cast<double>(Numeric));
			}
			if (Code == TEXT('D') && (Value.Type == ERedUdonValueType::Int32 || Value.Type == ERedUdonValueType::Int64))
			{
				const int64 Integer = Value.Type == ERedUdonValueType::Int64 ? Value.Int64 : Value.Int32;
				const FString Digits = FString::Printf(TEXT("%lld"), Integer);
				if (Specifier.Len() <= 1)
					return Digits;
				const bool bNegative = Digits.StartsWith(TEXT("-"));
				const FString Magnitude = bNegative ? Digits.Mid(1) : Digits;
				return (bNegative ? TEXT("-") : TEXT("")) + FString::ChrN(FMath::Max(0, Precision - Magnitude.Len()), TEXT('0')) + Magnitude;
			}
			if (Code == TEXT('X') && (Value.Type == ERedUdonValueType::Int32 || Value.Type == ERedUdonValueType::UInt32 || Value.Type == ERedUdonValueType::Int64 || Value.Type == ERedUdonValueType::UInt64))
			{
				const uint64 Integer = Value.Type == ERedUdonValueType::UInt64 ? Value.UInt64
					: Value.Type == ERedUdonValueType::Int64 ? static_cast<uint64>(Value.Int64)
					: Value.Type == ERedUdonValueType::UInt32 ? Value.UInt32
					: static_cast<uint32>(Value.Int32);
				FString Digits = FString::Printf(TEXT("%llX"), Integer);
				Digits = FString::ChrN(FMath::Max(0, Precision - Digits.Len()), TEXT('0')) + Digits;
				return Specifier[0] == TEXT('x') ? Digits.ToLower() : Digits;
			}
			return FRedUdonVM::ValueToString(Value);
		};
		FString Formatted;
		const FString& Format = Heap[Addresses[0]].String;
		for (int32 Offset = 0; Offset < Format.Len(); ++Offset)
		{
			const TCHAR Character = Format[Offset];
			if (Character == TEXT('{') && Offset + 1 < Format.Len() && Format[Offset + 1] == TEXT('{'))
			{
				Formatted.AppendChar(TEXT('{'));
				++Offset;
				continue;
			}
			if (Character == TEXT('}') && Offset + 1 < Format.Len() && Format[Offset + 1] == TEXT('}'))
			{
				Formatted.AppendChar(TEXT('}'));
				++Offset;
				continue;
			}
			if (Character != TEXT('{'))
			{
				if (Character == TEXT('}'))
				{
					SetError(FString::Printf(TEXT("EXTERN '%s' received an invalid composite format"), *ExternString));
					return ERedUdonStepResult::Error;
				}
				Formatted.AppendChar(Character);
				continue;
			}
			const int32 Close = Format.Find(TEXT("}"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Offset + 1);
			if (Close == INDEX_NONE)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' received an unterminated format item"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			FString Item = Format.Mid(Offset + 1, Close - Offset - 1);
			FString Specifier;
			FString Left;
			if (Item.Split(TEXT(":"), &Left, &Specifier))
				Item = Left;
			int32 Alignment = 0;
			FString IndexText;
			FString AlignmentText;
			if (Item.Split(TEXT(","), &IndexText, &AlignmentText))
			{
				Item = IndexText.TrimStartAndEnd();
				if (!LexTryParseString(Alignment, *AlignmentText.TrimStartAndEnd()))
				{
					SetError(FString::Printf(TEXT("EXTERN '%s' received an invalid alignment"), *ExternString));
					return ERedUdonStepResult::Error;
				}
			}
			int32 Index = INDEX_NONE;
			if (!LexTryParseString(Index, *Item.TrimStartAndEnd()) || !Arguments.IsValidIndex(Index))
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' references invalid format argument '%s'"), *ExternString, *Item));
				return ERedUdonStepResult::Error;
			}
			FString Text = FormatArgument(Arguments[Index], Specifier);
			const int32 Padding = FMath::Max(0, FMath::Abs(Alignment) - Text.Len());
			Text = Alignment > 0 ? FString::ChrN(Padding, TEXT(' ')) + Text : Text + FString::ChrN(Padding, TEXT(' '));
			Formatted += Text;
			Offset = Close;
		}
		FRedUdonValue& Result = Heap[Addresses.Last()];
		Result.Type			  = ERedUdonValueType::String;
		Result.String		  = MoveTemp(Formatted);
		return CompleteIntrinsic();
	}
	if (ExternString == TEXT("SystemString.__op_Addition__SystemString_SystemString__SystemString") || ExternString == TEXT("SystemString.__Concat__SystemObject_SystemObject__SystemString") || ExternString == TEXT("SystemString.__op_Equality__SystemString_SystemString__SystemBoolean") || ExternString == TEXT("SystemString.__op_Inequality__SystemString_SystemString__SystemBoolean") || ExternString == TEXT("SystemString.__StartsWith__SystemString__SystemBoolean") || ExternString == TEXT("SystemString.__Contains__SystemString__SystemBoolean"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(3, Addresses))
			return ERedUdonStepResult::Error;
		const FRedUdonValue& AValue = Heap[Addresses[0]];
		const FRedUdonValue& BValue = Heap[Addresses[1]];
		FRedUdonValue& Result = Heap[Addresses[2]];
		if (ExternString.Contains(TEXT("Addition")) || ExternString.Contains(TEXT("Concat")))
		{
			auto GetConcatText = [](const FRedUdonValue& Value)
			{
				return Value.Type == ERedUdonValueType::None || (Value.Type == ERedUdonValueType::Object && !Value.Object)
					? FString()
					: FRedUdonVM::ValueToString(Value);
			};
			Result.Type	  = ERedUdonValueType::String;
			Result.String = GetConcatText(AValue) + GetConcatText(BValue);
		}
		else if (ExternString.Contains(TEXT("Equality")) || ExternString.Contains(TEXT("Inequality")))
		{
			const bool bANull = AValue.Type == ERedUdonValueType::None || (AValue.Type == ERedUdonValueType::Object && !AValue.Object);
			const bool bBNull = BValue.Type == ERedUdonValueType::None || (BValue.Type == ERedUdonValueType::Object && !BValue.Object);
			if ((!bANull && AValue.Type != ERedUdonValueType::String) || (!bBNull && BValue.Type != ERedUdonValueType::String))
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' expected System.String operands"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			const bool bEqual = bANull || bBNull ? bANull == bBNull : AValue.String == BValue.String;
			Result.Type = ERedUdonValueType::Boolean;
			Result.Boolean = ExternString.Contains(TEXT("Inequality")) ? !bEqual : bEqual;
		}
		else
		{
			if (AValue.Type != ERedUdonValueType::String || BValue.Type != ERedUdonValueType::String)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' cannot operate on null or non-string values"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			Result.Type = ERedUdonValueType::Boolean;
			if (ExternString.Contains(TEXT("StartsWith")))
				Result.Boolean = AValue.String.StartsWith(BValue.String, ESearchCase::CaseSensitive);
			else if (ExternString.Contains(TEXT("Contains")))
				Result.Boolean = AValue.String.Contains(BValue.String, ESearchCase::CaseSensitive);
		}
		return CompleteIntrinsic();
	}
	if (ExternString == TEXT("SystemString.__IsNullOrEmpty__SystemString__SystemBoolean"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		Heap[Addresses[1]].Type	   = ERedUdonValueType::Boolean;
		const FRedUdonValue& Value = Heap[Addresses[0]];
		const bool bNull = Value.Type == ERedUdonValueType::None || (Value.Type == ERedUdonValueType::Object && !Value.Object);
		if (!bNull && Value.Type != ERedUdonValueType::String)
		{
			SetError(TEXT("SystemString.IsNullOrEmpty expected System.String"));
			return ERedUdonStepResult::Error;
		}
		Heap[Addresses[1]].Boolean = bNull || Value.String.IsEmpty();
		return CompleteIntrinsic();
	}
	if (bKnownIntrinsic && ExternString.StartsWith(TEXT("SystemMath.__")))
	{
		const bool	   bBinary = ExternString.Contains(TEXT("__Min__")) || ExternString.Contains(TEXT("__Max__")) || ExternString.Contains(TEXT("__Pow__"));
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(bBinary ? 3 : 2, Addresses))
			return ERedUdonStepResult::Error;
		long double A = 0.0L, B = 0.0L;
		if (!TryGetNumericValue(Heap[Addresses[0]], A) || (bBinary && !TryGetNumericValue(Heap[Addresses[1]], B)))
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' received a non-numeric value"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		FRedUdonValue& Result = Heap[Addresses.Last()];
		if (ExternString.EndsWith(TEXT("__SystemInt32")))
		{
			const int32 IntegerA = static_cast<int32>(A);
			const int32 IntegerB = static_cast<int32>(B);
			if (ExternString.Contains(TEXT("__Abs__")) && IntegerA == MIN_int32)
			{
				SetError(TEXT("SystemMath.Abs(System.Int32) overflowed"));
				return ERedUdonStepResult::Error;
			}
			Result.Type	 = ERedUdonValueType::Int32;
			if (ExternString.Contains(TEXT("__Abs__")))
				Result.Int32 = FMath::Abs(IntegerA);
			else if (ExternString.Contains(TEXT("__Max__")))
				Result.Int32 = FMath::Max(IntegerA, IntegerB);
			else
				Result.Int32 = FMath::Min(IntegerA, IntegerB);
		}
		else if (ExternString.EndsWith(TEXT("__SystemSingle")))
		{
			const float FloatA = static_cast<float>(A);
			const float FloatB = static_cast<float>(B);
			Result.Type	 = ERedUdonValueType::Float;
			if (ExternString.Contains(TEXT("__Abs__")))
				Result.Float = FMath::Abs(FloatA);
			else if (FMath::IsNaN(FloatA) || FMath::IsNaN(FloatB))
				Result.Float = NAN;
			else if (ExternString.Contains(TEXT("__Max__")))
				Result.Float = FMath::Max(FloatA, FloatB);
			else
				Result.Float = FMath::Min(FloatA, FloatB);
		}
		else
		{
			const double DoubleA = static_cast<double>(A);
			const double DoubleB = static_cast<double>(B);
			Result.Type	  = ERedUdonValueType::Double;
			if (ExternString.Contains(TEXT("__Abs__")))
				Result.Double = FMath::Abs(DoubleA);
			else if (ExternString.Contains(TEXT("__Pow__")))
				Result.Double = FMath::Pow(DoubleA, DoubleB);
			else if (ExternString.Contains(TEXT("__Truncate__")))
				Result.Double = FMath::TruncToDouble(DoubleA);
			else if (ExternString.Contains(TEXT("__Round__")))
				Result.Double = FMath::RoundHalfToEven(DoubleA);
			else if (FMath::IsNaN(DoubleA) || FMath::IsNaN(DoubleB))
				Result.Double = NAN;
			else if (ExternString.Contains(TEXT("__Max__")))
				Result.Double = FMath::Max(DoubleA, DoubleB);
			else
				Result.Double = FMath::Min(DoubleA, DoubleB);
		}
		return CompleteIntrinsic();
	}
	if (ExternString == TEXT("SystemObject.__GetType__SystemType"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		const FRedUdonValue& Source = Heap[Addresses[0]];
		if (Source.Type == ERedUdonValueType::None || (Source.Type == ERedUdonValueType::Object && !Source.Object))
		{
			SetError(TEXT("SystemObject.GetType cannot be called on null"));
			return ERedUdonStepResult::Error;
		}
		URedUdonSystemType* TypeToken = NewObject<URedUdonSystemType>(GetTransientPackage());
		TypeToken->ValueType = Source.Type;
		TypeToken->ObjectClass = Source.Type == ERedUdonValueType::Object && Source.Object ? Source.Object->GetClass() : nullptr;
		Heap[Addresses[1]].Type	  = ERedUdonValueType::Object;
		Heap[Addresses[1]].Object = TypeToken;
		return CompleteIntrinsic();
	}
	if (ExternString == TEXT("SystemType.__op_Equality__SystemType_SystemType__SystemBoolean"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(3, Addresses))
			return ERedUdonStepResult::Error;
		const URedUdonSystemType* A = Cast<URedUdonSystemType>(Heap[Addresses[0]].Object);
		const URedUdonSystemType* B = Cast<URedUdonSystemType>(Heap[Addresses[1]].Object);
		Heap[Addresses[2]].Type = ERedUdonValueType::Boolean;
		Heap[Addresses[2]].Boolean = A && B
			? A->ValueType == B->ValueType && A->ObjectClass == B->ObjectClass
			: Heap[Addresses[0]].Object == Heap[Addresses[1]].Object;
		return CompleteIntrinsic();
	}
	if (ExternString == TEXT("SystemDateTime.__get_UtcNow__SystemDateTime"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(1, Addresses))
			return ERedUdonStepResult::Error;
		Heap[Addresses[0]].Type	 = ERedUdonValueType::Int64;
		Heap[Addresses[0]].Int64 = FDateTime::UtcNow().GetTicks();
		return CompleteIntrinsic();
	}
	if (ExternString == TEXT("SystemDateTime.__get_Ticks__SystemInt64"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		if (!IsHeapAddressInitialized(Addresses[0]) || Heap[Addresses[0]].Type != ERedUdonValueType::Int64)
		{
			SetError(TEXT("SystemDateTime.get_Ticks requires a System.DateTime value"));
			return ERedUdonStepResult::Error;
		}
		Heap[Addresses[1]].Type	 = ERedUdonValueType::Int64;
		Heap[Addresses[1]].Int64 = Heap[Addresses[0]].Int64;
		return CompleteIntrinsic();
	}
	if (ExternString == TEXT("SystemTimeSpan.__FromHours__SystemDouble__SystemTimeSpan") || ExternString == TEXT("SystemTimeSpan.__get_TotalMilliseconds__SystemDouble"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		long double Value = 0.0L;
		TryGetNumericValue(Heap[Addresses[0]], Value);
		Heap[Addresses[1]].Type	  = ERedUdonValueType::Double;
		Heap[Addresses[1]].Double = ExternString.Contains(TEXT("FromHours")) ? static_cast<double>(Value) * 3600000.0 : static_cast<double>(Value);
		return CompleteIntrinsic();
	}
	if (bKnownIntrinsic && ExternString.StartsWith(TEXT("SystemArray.__")) && ExternString != TEXT("SystemArray.__get_Length__SystemInt32"))
	{
		if (ExternString.Contains(TEXT("__Copy__")))
		{
			const bool	   bRanges = ExternString.Contains(TEXT("SystemInt32_SystemArray_SystemInt32_SystemInt32"));
			TArray<uint32> Addresses;
			if (!ValidateIntrinsicArguments(bRanges ? 5 : 3, Addresses))
				return ERedUdonStepResult::Error;
			int32		   SourceIndex = 0, DestinationIndex = 0, Count = 0;
			FRedUdonValue* Source	   = &Heap[Addresses[0]];
			FRedUdonValue* Destination = nullptr;
			if (bRanges)
			{
				SourceIndex		 = Heap[Addresses[1]].Int32;
				Destination		 = &Heap[Addresses[2]];
				DestinationIndex = Heap[Addresses[3]].Int32;
				Count			 = Heap[Addresses[4]].Int32;
			}
			else
			{
				Destination = &Heap[Addresses[1]];
				Count		= Heap[Addresses[2]].Int32;
			}
			const int32 SourceLength = GetArrayLength(*Source);
			const int32 DestinationLength = Destination ? GetArrayLength(*Destination) : INDEX_NONE;
			if (SourceLength == INDEX_NONE || DestinationLength == INDEX_NONE || SourceIndex < 0 || DestinationIndex < 0 || Count < 0 || SourceIndex > SourceLength - Count || DestinationIndex > DestinationLength - Count)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' received incompatible arrays or an invalid range"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			TArray<FRedUdonValue> Items;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				FRedUdonValue Item;
				if (!GetArrayElement(*Source, SourceIndex + Index, Item))
				{
					SetError(FString::Printf(TEXT("EXTERN '%s' failed to read its source array"), *ExternString));
					return ERedUdonStepResult::Error;
				}
				Items.Add(Item);
			}
			for (int32 Index = 0; Index < Items.Num(); ++Index)
			{
				if (!SetArrayElement(*Destination, DestinationIndex + Index, Items[Index]))
				{
					SetError(FString::Printf(TEXT("EXTERN '%s' received incompatible array element types"), *ExternString));
					return ERedUdonStepResult::Error;
				}
			}
			return CompleteIntrinsic();
		}
		if (ExternString.Contains(TEXT("__GetValue__")) || ExternString.Contains(TEXT("__SetValue__")))
		{
			const bool	   bSet = ExternString.Contains(TEXT("SetValue"));
			TArray<uint32> Addresses;
			if (!ValidateIntrinsicArguments(3, Addresses))
				return ERedUdonStepResult::Error;
			const bool bSucceeded = bSet
				? SetArrayElement(Heap[Addresses[0]], Heap[Addresses[2]].Int32, Heap[Addresses[1]])
				: GetArrayElement(Heap[Addresses[0]], Heap[Addresses[1]].Int32, Heap[Addresses[2]]);
			if (!bSucceeded)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' received an invalid array, index or value"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			return CompleteIntrinsic();
		}
		if (ExternString.Contains(TEXT("__Reverse__")))
		{
			TArray<uint32> Addresses;
			if (!ValidateIntrinsicArguments(1, Addresses))
				return ERedUdonStepResult::Error;
			const int32 Length = GetArrayLength(Heap[Addresses[0]]);
			if (Length == INDEX_NONE)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' received a non-array value"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			for (int32 A = 0; A < Length / 2; ++A)
			{
				FRedUdonValue Left, Right;
				GetArrayElement(Heap[Addresses[0]], A, Left);
				GetArrayElement(Heap[Addresses[0]], Length - A - 1, Right);
				SetArrayElement(Heap[Addresses[0]], A, Right);
				SetArrayElement(Heap[Addresses[0]], Length - A - 1, Left);
			}
			return CompleteIntrinsic();
		}
		if (ExternString.Contains(TEXT("__IndexOf__")))
		{
			TArray<uint32> Addresses;
			if (!ValidateIntrinsicArguments(3, Addresses))
				return ERedUdonStepResult::Error;
			int32		Found  = INDEX_NONE;
			const int32 Length = GetArrayLength(Heap[Addresses[0]]);
			if (Length == INDEX_NONE)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' received a non-array value"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			for (int32 Index = 0; Index < Length; ++Index)
			{
				FRedUdonValue Item;
				if (GetArrayElement(Heap[Addresses[0]], Index, Item) && AreValuesEqual(Item, Heap[Addresses[1]]))
				{
					Found = Index;
					break;
				}
			}
			Heap[Addresses[2]].Type	 = ERedUdonValueType::Int32;
			Heap[Addresses[2]].Int32 = Found;
			return CompleteIntrinsic();
		}
		if (ExternString.Contains(TEXT("__CreateInstance__")))
		{
			TArray<uint32> Addresses;
			if (!ValidateIntrinsicArguments(3, Addresses))
				return ERedUdonStepResult::Error;
			if (Heap[Addresses[1]].Type != ERedUdonValueType::Int32 || Heap[Addresses[1]].Int32 < 0)
			{
				SetError(FString::Printf(TEXT("EXTERN '%s' requires a non-negative System.Int32 length"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			const URedUdonSystemType* ElementType = Cast<URedUdonSystemType>(Heap[Addresses[0]].Object);
			if (!ElementType)
			{
				FRedUdonValue& Result = Heap[Addresses[2]];
				Result = FRedUdonValue();
				Result.Type = ERedUdonValueType::ObjectArray;
				Result.Objects.SetNum(Heap[Addresses[1]].Int32);
				Result.BoxedValues.SetNum(Heap[Addresses[1]].Int32);
				return CompleteIntrinsic();
			}
			const int32 Length = Heap[Addresses[1]].Int32;
			FRedUdonValue& Result = Heap[Addresses[2]];
			Result = FRedUdonValue();
			switch (ElementType->ValueType)
			{
			case ERedUdonValueType::Boolean: Result.Type = ERedUdonValueType::BooleanArray; Result.Booleans.SetNum(Length); break;
			case ERedUdonValueType::Int32: Result.Type = ERedUdonValueType::Int32Array; Result.Int32s.SetNumZeroed(Length); break;
			case ERedUdonValueType::UInt32: Result.Type = ERedUdonValueType::UInt32Array; Result.UInt32s.SetNumZeroed(Length); break;
			case ERedUdonValueType::Int64: Result.Type = ERedUdonValueType::Int64Array; Result.Int64s.SetNumZeroed(Length); break;
			case ERedUdonValueType::UInt64: Result.Type = ERedUdonValueType::UInt64Array; Result.UInt64s.SetNumZeroed(Length); break;
			case ERedUdonValueType::Float: Result.Type = ERedUdonValueType::FloatArray; Result.Floats.SetNumZeroed(Length); break;
			case ERedUdonValueType::Double: Result.Type = ERedUdonValueType::DoubleArray; Result.Doubles.SetNumZeroed(Length); break;
			case ERedUdonValueType::String: Result.Type = ERedUdonValueType::StringArray; Result.Strings.SetNum(Length); break;
			case ERedUdonValueType::Vector2: Result.Type = ERedUdonValueType::Vector2Array; Result.Vector2s.SetNum(Length); break;
			case ERedUdonValueType::Vector3: Result.Type = ERedUdonValueType::Vector3Array; Result.Vector3s.SetNum(Length); break;
			case ERedUdonValueType::Vector4: Result.Type = ERedUdonValueType::Vector4Array; Result.Vector4s.SetNum(Length); break;
			case ERedUdonValueType::Vector2Int: Result.Type = ERedUdonValueType::Vector2IntArray; Result.Vector2Ints.SetNum(Length); break;
			case ERedUdonValueType::Quaternion: Result.Type = ERedUdonValueType::QuaternionArray; Result.Quaternions.SetNum(Length); break;
			case ERedUdonValueType::Color: Result.Type = ERedUdonValueType::ColorArray; Result.Colors.SetNum(Length); break;
			case ERedUdonValueType::Matrix4x4: Result.Type = ERedUdonValueType::Matrix4x4Array; Result.Matrices.SetNum(Length); break;
			case ERedUdonValueType::Object: Result.Type = ERedUdonValueType::ObjectArray; Result.Objects.SetNum(Length); Result.BoxedValues.SetNum(Length); break;
			default:
				SetError(FString::Printf(TEXT("EXTERN '%s' does not support the requested element type"), *ExternString));
				return ERedUdonStepResult::Error;
			}
			return CompleteIntrinsic();
		}
	}
	if (ExternString == TEXT("SystemString.__Format__SystemString_SystemObject__SystemString"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(3, Addresses))
			return ERedUdonStepResult::Error;
		FString Formatted = Heap[Addresses[0]].String;
		Formatted.ReplaceInline(TEXT("{0}"), *ValueToString(Heap[Addresses[1]]));
		Heap[Addresses[2]].Type	  = ERedUdonValueType::String;
		Heap[Addresses[2]].String = MoveTemp(Formatted);
		return ERedUdonStepResult::Executed;
	}

	if (bKnownIntrinsic && (ExternString == TEXT("SystemArray.__get_Length__SystemInt32") || ExternString.EndsWith(TEXT("Array.__get_Length__SystemInt32"))))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		const int32 Length = GetArrayLength(Heap[Addresses[0]]);
		if (Length == INDEX_NONE)
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' received a non-array value"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		Heap[Addresses[1]].Type	 = ERedUdonValueType::Int32;
		Heap[Addresses[1]].Int32 = Length;
		Status					 = FString::Printf(TEXT("Executed EXTERN %s"), *ExternString);
		return ERedUdonStepResult::Executed;
	}
	if (bKnownIntrinsic && ExternString.Contains(TEXT("Array.__Get__SystemInt32__")))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(3, Addresses))
			return ERedUdonStepResult::Error;
		long double NumericIndex = 0.0L;
		if (!TryGetNumericValue(Heap[Addresses[1]], NumericIndex) || !GetArrayElement(Heap[Addresses[0]], static_cast<int32>(NumericIndex), Heap[Addresses[2]]))
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' received an invalid array or index"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		Status = FString::Printf(TEXT("Executed EXTERN %s"), *ExternString);
		return ERedUdonStepResult::Executed;
	}
	if (bKnownIntrinsic && ExternString.Contains(TEXT("Array.__Set__SystemInt32_")))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(3, Addresses))
			return ERedUdonStepResult::Error;
		long double NumericIndex = 0.0L;
		if (!TryGetNumericValue(Heap[Addresses[1]], NumericIndex) || !SetArrayElement(Heap[Addresses[0]], static_cast<int32>(NumericIndex), Heap[Addresses[2]]))
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' received an invalid array, index or value"), *ExternString));
			return ERedUdonStepResult::Error;
		}
		Status = FString::Printf(TEXT("Executed EXTERN %s"), *ExternString);
		return ERedUdonStepResult::Executed;
	}
	if (ExternString == TEXT("SystemString.__get_Length__SystemInt32"))
	{
		TArray<uint32> Addresses;
		if (!ValidateIntrinsicArguments(2, Addresses))
			return ERedUdonStepResult::Error;
		if (Heap[Addresses[0]].Type != ERedUdonValueType::String)
		{
			SetError(TEXT("SystemString.get_Length cannot be called on null or a non-string value"));
			return ERedUdonStepResult::Error;
		}
		Heap[Addresses[1]].Type	 = ERedUdonValueType::Int32;
		Heap[Addresses[1]].Int32 = Heap[Addresses[0]].String.Len();
		Status					 = FString::Printf(TEXT("Executed EXTERN %s"), *ExternString);
		return ERedUdonStepResult::Executed;
	}

	const FRedUdonExternFunction* Extern = FRedUdonExternRegistry::Get().Find(ExternName);
	if (!Extern || !*Extern)
	{
		SetError(FString::Printf(TEXT("Unknown EXTERN '%s' at 0x%08X"), *ExternName.ToString(), InstructionAddress));
		return ERedUdonStepResult::Error;
	}

	TArray<FProperty*> Parameters;
	for (TFieldIterator<FProperty> It(Extern->Function); It; ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_Parm))
		{
			Parameters.Add(*It);
		}
	}
	if (Stack.Num() < Parameters.Num())
	{
		SetError(FString::Printf(
			TEXT("EXTERN '%s' requires %d stack argument(s), but only %d are available"),
			*ExternName.ToString(),
			Parameters.Num(),
			Stack.Num()));
		return ERedUdonStepResult::Error;
	}

	const int32	   FirstArgument = Stack.Num() - Parameters.Num();
	TArray<uint32> ArgumentAddresses;
	ArgumentAddresses.Append(Stack.GetData() + FirstArgument, Parameters.Num());
	for (uint32 Address : ArgumentAddresses)
	{
		if (!IsValidHeapAddress(Address))
		{
			SetError(FString::Printf(TEXT("EXTERN '%s' references invalid heap argument 0x%08X"),
									 *ExternName.ToString(),
									 Address));
			return ERedUdonStepResult::Error;
		}
	}

	FStructOnScope ParameterStorage(Extern->Function);
	uint8*		   ParameterMemory = ParameterStorage.GetStructMemory();
	for (int32 Index = 0; Index < Parameters.Num(); ++Index)
	{
		FProperty* Property = Parameters[Index];
		if (Property->HasAnyPropertyFlags(CPF_ReturnParm))
		{
			continue;
		}
		if (!CopyValueToProperty(Heap[ArgumentAddresses[Index]], Property, Property->ContainerPtrToValuePtr<void>(ParameterMemory)))
		{
			SetError(FString::Printf(TEXT("Unable to marshal EXTERN '%s' parameter '%s' from Udon heap"),
									 *ExternName.ToString(),
									 *Property->GetName()));
			return ERedUdonStepResult::Error;
		}
	}

	UObject*				FunctionOwner = Extern->OwnerClass->GetDefaultObject();
	FScopedExecutionContext ExecutionContext(Owner.Get());
	FunctionOwner->ProcessEvent(Extern->Function, ParameterMemory);

	for (int32 Index = 0; Index < Parameters.Num(); ++Index)
	{
		FProperty* Property = Parameters[Index];
		const bool bOutput	= Property->HasAnyPropertyFlags(CPF_ReturnParm) || (Property->HasAnyPropertyFlags(CPF_OutParm) && !Property->HasAnyPropertyFlags(CPF_ConstParm));
		if (bOutput && !CopyPropertyToValue(
						   Property,
						   Property->ContainerPtrToValuePtr<void>(ParameterMemory),
						   Heap[ArgumentAddresses[Index]]))
		{
			SetError(FString::Printf(TEXT("Unable to marshal EXTERN '%s' output '%s' to Udon heap"),
									 *ExternName.ToString(),
									 *Property->GetName()));
			return ERedUdonStepResult::Error;
		}
	}

	Stack.RemoveAt(FirstArgument, Parameters.Num(), EAllowShrinking::No);
	Status = FString::Printf(TEXT("Executed EXTERN %s"), *ExternName.ToString());
	return ERedUdonStepResult::Executed;
}

ERedUdonStepResult FRedUdonVM::Continue(const TSet<int32>& Breakpoints, int32 MaxInstructions)
{
	if (bHalted)
	{
		return ERedUdonStepResult::Error;
	}
	const bool bResumeFromCurrentBreakpoint = BreakpointResumeAddress == InstructionPointer;
	BreakpointResumeAddress					= INDEX_NONE;
	for (int32 Index = 0; Index < MaxInstructions && bRunning; ++Index)
	{
		const bool bSkipResumedBreakpoint = Index == 0 && bResumeFromCurrentBreakpoint;
		if (!bSkipResumedBreakpoint && TryPauseAtBreakpoint(Breakpoints))
		{
			return ERedUdonStepResult::Breakpoint;
		}
		const ERedUdonStepResult Result = Step();
		if (Result != ERedUdonStepResult::Executed)
		{
			return Result;
		}
	}
	if (bRunning)
	{
		Status = FString::Printf(TEXT("Instruction limit reached after %d instructions"), MaxInstructions);
		return ERedUdonStepResult::InstructionLimit;
	}
	return ERedUdonStepResult::Halted;
}

bool FRedUdonVM::TryPauseAtBreakpoint(const TSet<int32>& Breakpoints)
{
	if (!bRunning || !Breakpoints.Contains(InstructionPointer))
	{
		return false;
	}
	Status					= FString::Printf(TEXT("Breakpoint at 0x%08X"), InstructionPointer);
	BreakpointResumeAddress = InstructionPointer;
	return true;
}

void FRedUdonVM::Stop()
{
	bRunning					= false;
	InstructionPointer			= INDEX_NONE;
	ExecutingInstructionAddress = INDEX_NONE;
	BreakpointResumeAddress		= INDEX_NONE;
	Stack.Reset();
	Status = TEXT("Stopped");
}

bool FRedUdonVM::CheckExecutionTimeLimit()
{
	if (FPlatformMisc::IsDebuggerPresent() || ExecutionStartTime <= 0.0)
	{
		return true;
	}
	if (FPlatformTime::Seconds() - ExecutionStartTime <= MaxExecutionTimeSeconds)
	{
		return true;
	}
	SetError(FString::Printf(
		TEXT("Program execution time exceeded max VM time of %.1f seconds at 0x%08X"),
		MaxExecutionTimeSeconds,
		ExecutingInstructionAddress));
	return false;
}

bool FRedUdonVM::CheckJumpTarget(uint32 Address)
{
	if (Address == MAX_uint32 || (Address % 4u) == 0u)
	{
		return true;
	}
	SetError(FString::Printf(
		TEXT("Unaligned jump address 0x%08X; addresses must be aligned to 4-byte boundaries"),
		Address));
	return false;
}

ERedUdonStepResult FRedUdonVM::JumpTo(uint32 Address)
{
	if (!CheckJumpTarget(Address))
	{
		return ERedUdonStepResult::Error;
	}
	const URedUdonProgram* CurrentProgram = Program.Get();
	if (IsReturnAddress(Address) || Address > static_cast<uint32>(MAX_int32) ||
		!CurrentProgram || Address + 4u > static_cast<uint32>(CurrentProgram->ByteCode.Num()))
	{
		bRunning = false;
		InstructionPointer = Address <= static_cast<uint32>(MAX_int32) ? static_cast<int32>(Address) : INDEX_NONE;
		Status = TEXT("Program returned");
		return ERedUdonStepResult::Halted;
	}
	InstructionPointer = static_cast<int32>(Address);
	return ERedUdonStepResult::Executed;
}

bool FRedUdonVM::IsValidHeapAddress(uint32 Address) const
{
	return Address <= static_cast<uint32>(MAX_int32) && Heap.IsValidIndex(static_cast<int32>(Address));
}

bool FRedUdonVM::IsHeapAddressInitialized(uint32 Address) const
{
	return IsValidHeapAddress(Address) &&
		((HeapInitialized.IsValidIndex(static_cast<int32>(Address)) && HeapInitialized[static_cast<int32>(Address)]) ||
		 Heap[static_cast<int32>(Address)].Type != ERedUdonValueType::None);
}

void FRedUdonVM::MarkHeapAddressInitialized(uint32 Address)
{
	if (Address <= static_cast<uint32>(MAX_int32) && HeapInitialized.IsValidIndex(static_cast<int32>(Address)))
	{
		HeapInitialized[static_cast<int32>(Address)] = true;
	}
}

void FRedUdonVM::SetError(const FString& Message)
{
	bRunning = false;
	bHalted = true;
	Status	 = Message;
}

void FRedUdonVM::Reset()
{
	Owner.Reset();
	Program.Reset();
	Heap.Reset();
	HeapInitialized.Reset();
	Stack.Reset();
	InstructionPointer			= INDEX_NONE;
	ExecutingInstructionAddress = INDEX_NONE;
	BreakpointResumeAddress		= INDEX_NONE;
	bRunning					= false;
	bHalted					= false;
	ExecutionStartTime			= 0.0;
	Status						= TEXT("Not initialized");
}

void FRedUdonVM::AddReferencedObjects(FReferenceCollector& Collector)
{
	for (FRedUdonValue& Value : Heap)
	{
		Collector.AddReferencedObject(Value.Object);
		Collector.AddReferencedObject(Value.SharedArray);
		for (TObjectPtr<UObject>& ObjectValue : Value.Objects)
		{
			Collector.AddReferencedObject(ObjectValue);
		}
		for (TObjectPtr<URedUdonBoxedValue>& BoxedValue : Value.BoxedValues)
		{
			Collector.AddReferencedObject(BoxedValue);
		}
	}
}
