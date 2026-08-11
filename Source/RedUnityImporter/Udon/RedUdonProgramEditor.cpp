#include "RedUdonProgramEditor.h"

#include "Framework/Docking/TabManager.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "IDetailsView.h"
#include "IStructureDetailsView.h"
#include "PropertyEditorModule.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Styling/AppStyle.h"
#include "Udon/RedUdonProgram.h"
#include "Udon/RedUdonBehaviourComponent.h"
#include "Udon/RedUdonExternRegistry.h"
#include "UObject/UObjectIterator.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SSearchableComboBox.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SExpanderArrow.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"
#include "Widgets/Views/STreeView.h"

#define LOCTEXT_NAMESPACE "RedUdonProgramEditor"

const FName FRedUdonProgramEditor::AppIdentifier(TEXT("RedUdonProgramEditor"));
const FName FRedUdonProgramEditor::DisassemblyTabId(TEXT("RedUdonProgramEditor_Disassembly"));
const FName FRedUdonProgramEditor::HeapTabId(TEXT("RedUdonProgramEditor_Heap"));
const FName FRedUdonProgramEditor::DebuggerTabId(TEXT("RedUdonProgramEditor_Debugger"));
const FName FRedUdonProgramEditor::BreakpointsTabId(TEXT("RedUdonProgramEditor_Breakpoints"));
const FName FRedUdonProgramEditor::EventHistoryTabId(TEXT("RedUdonProgramEditor_EventHistory"));

namespace
{
class FRedUdonProgramEditorPrivate final
{
public:
	inline static TArray<FRedUdonProgramEditor*> OpenEditors;

	static FString OpcodeName(ERedUdonOpcode Opcode)
	{
		const UEnum* Enum = StaticEnum<ERedUdonOpcode>();
		return Enum ? Enum->GetNameStringByValue(static_cast<int64>(Opcode)).ToUpper() : TEXT("UNKNOWN");
	}

	static FLinearColor OpcodeColor(const FString& Opcode)
	{
		if (Opcode == TEXT("EXTERN"))
			return FLinearColor(0.40f, 1.0f, 0.50f);
		if (Opcode.StartsWith(TEXT("JUMP")))
			return FLinearColor(1.0f, 0.65f, 0.20f);
		if (Opcode == TEXT("PUSH") || Opcode == TEXT("POP") || Opcode == TEXT("COPY"))
			return FLinearColor(0.35f, 0.75f, 1.0f);
		return FLinearColor(0.70f, 0.70f, 0.70f);
	}

	static FString EventTraceStateName(const ERedUdonEventTraceState State)
	{
		switch (State)
		{
		case ERedUdonEventTraceState::Queued:
			return TEXT("QUEUED");
		case ERedUdonEventTraceState::Delayed:
			return TEXT("DELAYED");
		case ERedUdonEventTraceState::Running:
			return TEXT("RUNNING");
		case ERedUdonEventTraceState::Completed:
			return TEXT("COMPLETED");
		case ERedUdonEventTraceState::Breakpoint:
			return TEXT("BREAKPOINT");
		case ERedUdonEventTraceState::Error:
			return TEXT("ERROR");
		case ERedUdonEventTraceState::Cancelled:
			return TEXT("CANCELLED");
		default:
			return TEXT("UNKNOWN");
		}
	}

	static FString EventDispatchSourceName(const ERedUdonEventDispatchSource Source)
	{
		switch (Source)
		{
		case ERedUdonEventDispatchSource::Direct:
			return TEXT("Direct");
		case ERedUdonEventDispatchSource::Lifecycle:
			return TEXT("Lifecycle");
		case ERedUdonEventDispatchSource::Tick:
			return TEXT("Tick");
		case ERedUdonEventDispatchSource::CustomEvent:
			return TEXT("Custom event");
		case ERedUdonEventDispatchSource::Nested:
			return TEXT("Nested dispatch");
		case ERedUdonEventDispatchSource::Queued:
			return TEXT("Queue");
		case ERedUdonEventDispatchSource::DelayedSeconds:
			return TEXT("Delayed seconds");
		case ERedUdonEventDispatchSource::DelayedFrames:
			return TEXT("Delayed frames");
		default:
			return TEXT("Unknown");
		}
	}

	static FLinearColor EventTraceStateColor(const FString& State)
	{
		if (State == TEXT("ERROR"))
			return FLinearColor(1.0f, 0.20f, 0.15f);
		if (State == TEXT("BREAKPOINT"))
			return FLinearColor(1.0f, 0.72f, 0.12f);
		if (State == TEXT("RUNNING"))
			return FLinearColor(0.25f, 0.75f, 1.0f);
		if (State == TEXT("QUEUED") || State == TEXT("DELAYED"))
			return FLinearColor(0.82f, 0.55f, 1.0f);
		if (State == TEXT("COMPLETED"))
			return FLinearColor(0.35f, 0.90f, 0.45f);
		return FLinearColor(0.65f, 0.65f, 0.65f);
	}

	static FString FormatUdonValue(const FRedUdonValue& Value)
	{
		switch (Value.Type)
		{
		case ERedUdonValueType::None:
			return TEXT("<unset>");
		case ERedUdonValueType::Boolean:
			return Value.Boolean ? TEXT("true") : TEXT("false");
		case ERedUdonValueType::Int32:
			return FString::Printf(TEXT("%d (0x%08X)"), Value.Int32, static_cast<uint32>(Value.Int32));
		case ERedUdonValueType::UInt32:
			return FString::Printf(TEXT("%u (0x%08X)"), Value.UInt32, Value.UInt32);
		case ERedUdonValueType::Int64:
			return FString::Printf(TEXT("%lld"), Value.Int64);
		case ERedUdonValueType::UInt64:
			return FString::Printf(TEXT("%llu (0x%016llX)"), Value.UInt64, Value.UInt64);
		case ERedUdonValueType::Float:
			return FString::SanitizeFloat(Value.Float);
		case ERedUdonValueType::Double:
			return FString::SanitizeFloat(Value.Double);
		case ERedUdonValueType::String:
			return FString::Printf(TEXT("\"%s\""), *Value.String);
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
			return Value.Object ? Value.Object->GetPathName() : TEXT("null");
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
			return FString::Printf(TEXT("Float[%d]"), Value.Floats.Num());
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
			return TEXT("<unknown>");
		}
	}

	static TSharedPtr<FRedUdonEditorValueNode> BuildValueNode(
		const FString&		 Name,
		const FString&		 Type,
		const FRedUdonValue& SourceValue,
		const FString&		 Address = FString())
	{
		const FRedUdonValue* Value = &SourceValue;
		while (Value->SharedArray)
		{
			Value = &Value->SharedArray->Value;
		}
		TSharedPtr<FRedUdonEditorValueNode> Node = MakeShared<FRedUdonEditorValueNode>();
		Node->Address							 = Address;
		Node->Name								 = Name;
		Node->Type								 = Type;
		Node->Value								 = FormatUdonValue(*Value);
		Node->RuntimeValue						 = *Value;
		Node->RuntimeValue.SharedArray			 = nullptr;
		Node->bHasRuntimeValue					 = true;

		auto AddChild = [&Node](const int32 Index, const FString& ChildType, const FRedUdonValue& ChildValue)
		{
			Node->Children.Add(BuildValueNode(FString::Printf(TEXT("[%d]"), Index), ChildType, ChildValue));
		};
		const int32 MaxElements = 2048;
		switch (Value->Type)
		{
		case ERedUdonValueType::BooleanArray:
			for (int32 Index = 0; Index < FMath::Min(Value->Booleans.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	  = ERedUdonValueType::Boolean;
				Child.Boolean = Value->Booleans[Index];
				AddChild(Index, TEXT("SystemBoolean"), Child);
			}
			break;
		case ERedUdonValueType::Int32Array:
			for (int32 Index = 0; Index < FMath::Min(Value->Int32s.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	= ERedUdonValueType::Int32;
				Child.Int32 = Value->Int32s[Index];
				AddChild(Index, TEXT("SystemInt32"), Child);
			}
			break;
		case ERedUdonValueType::UInt32Array:
			for (int32 Index = 0; Index < FMath::Min(Value->UInt32s.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	 = ERedUdonValueType::UInt32;
				Child.UInt32 = Value->UInt32s[Index];
				AddChild(Index, TEXT("SystemUInt32"), Child);
			}
			break;
		case ERedUdonValueType::Int64Array:
			for (int32 Index = 0; Index < FMath::Min(Value->Int64s.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	= ERedUdonValueType::Int64;
				Child.Int64 = Value->Int64s[Index];
				AddChild(Index, TEXT("SystemInt64"), Child);
			}
			break;
		case ERedUdonValueType::UInt64Array:
			for (int32 Index = 0; Index < FMath::Min(Value->UInt64s.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	 = ERedUdonValueType::UInt64;
				Child.UInt64 = Value->UInt64s[Index];
				AddChild(Index, TEXT("SystemUInt64"), Child);
			}
			break;
		case ERedUdonValueType::FloatArray:
			for (int32 Index = 0; Index < FMath::Min(Value->Floats.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	= ERedUdonValueType::Float;
				Child.Float = Value->Floats[Index];
				AddChild(Index, TEXT("SystemSingle"), Child);
			}
			break;
		case ERedUdonValueType::DoubleArray:
			for (int32 Index = 0; Index < FMath::Min(Value->Doubles.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	 = ERedUdonValueType::Double;
				Child.Double = Value->Doubles[Index];
				AddChild(Index, TEXT("SystemDouble"), Child);
			}
			break;
		case ERedUdonValueType::StringArray:
			for (int32 Index = 0; Index < FMath::Min(Value->Strings.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	 = ERedUdonValueType::String;
				Child.String = Value->Strings[Index];
				AddChild(Index, TEXT("SystemString"), Child);
			}
			break;
		case ERedUdonValueType::Vector3Array:
			for (int32 Index = 0; Index < FMath::Min(Value->Vector3s.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	  = ERedUdonValueType::Vector3;
				Child.Vector3 = Value->Vector3s[Index];
				AddChild(Index, TEXT("UnityEngineVector3"), Child);
			}
			break;
		case ERedUdonValueType::QuaternionArray:
			for (int32 Index = 0; Index < FMath::Min(Value->Quaternions.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type		 = ERedUdonValueType::Quaternion;
				Child.Quaternion = Value->Quaternions[Index];
				AddChild(Index, TEXT("UnityEngineQuaternion"), Child);
			}
			break;
		case ERedUdonValueType::ColorArray:
			for (int32 Index = 0; Index < FMath::Min(Value->Colors.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	= ERedUdonValueType::Color;
				Child.Color = Value->Colors[Index];
				AddChild(Index, TEXT("UnityEngineColor"), Child);
			}
			break;
		case ERedUdonValueType::Matrix4x4Array:
			for (int32 Index = 0; Index < FMath::Min(Value->Matrices.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type		= ERedUdonValueType::Matrix4x4;
				Child.Matrix4x4 = Value->Matrices[Index];
				AddChild(Index, TEXT("UnityEngineMatrix4x4"), Child);
			}
			break;
		case ERedUdonValueType::ObjectArray:
			for (int32 Index = 0; Index < FMath::Min(Value->Objects.Num(), MaxElements); ++Index)
			{
				FRedUdonValue Child;
				Child.Type	 = ERedUdonValueType::Object;
				Child.Object = Value->Objects[Index];
				AddChild(Index, Child.Object ? Child.Object->GetClass()->GetName() : TEXT("SystemObject"), Child);
			}
			break;
		case ERedUdonValueType::Object:
			if (Value->Object)
			{
				Node->Value			= Value->Object->GetPathName();
				int32 PropertyCount = 0;
				for (TFieldIterator<FProperty> It(Value->Object->GetClass(), EFieldIterationFlags::IncludeSuper); It && PropertyCount < 512; ++It, ++PropertyCount)
				{
					FProperty*	Property = *It;
					FString		PropertyValue;
					const void* ValuePtr = Property->ContainerPtrToValuePtr<void>(Value->Object);
					Property->ExportTextItem_Direct(PropertyValue, ValuePtr, ValuePtr, Value->Object, PPF_PropertyWindow);
					TSharedPtr<FRedUdonEditorValueNode> PropertyNode = MakeShared<FRedUdonEditorValueNode>();
					PropertyNode->Name								 = Property->GetDisplayNameText().ToString();
					PropertyNode->Type								 = Property->GetCPPType();
					PropertyNode->Value								 = MoveTemp(PropertyValue);
					Node->Children.Add(PropertyNode);
				}
			}
			break;
		default:
			break;
		}
		return Node;
	}
};

class SRedUdonInstructionRow final
	: public SMultiColumnTableRow<TSharedPtr<FRedUdonEditorInstruction>>
{
public:
	SLATE_BEGIN_ARGS(SRedUdonInstructionRow) {}
	SLATE_ARGUMENT(TSharedPtr<FRedUdonEditorInstruction>, Item)
	SLATE_ARGUMENT(bool, IsCurrent)
	SLATE_ARGUMENT(bool, HasBreakpoint)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, const TSharedRef<STableViewBase>& OwnerTable)
	{
		Item		= Args._Item;
		bCurrent	= Args._IsCurrent;
		bBreakpoint = Args._HasBreakpoint;
		SMultiColumnTableRow::Construct(
			FSuperRowType::FArguments().Padding(FMargin(0.0f, 1.0f)), OwnerTable);
	}

	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& ColumnName) override
	{
		const FSlateFontInfo Font = FAppStyle::GetFontStyle(TEXT("MonoFont"));
		FText				 Text;
		FLinearColor		 Color(0.75f, 0.75f, 0.75f);
		FText				 Tooltip;
		if (ColumnName == TEXT("State"))
		{
			Text	= FText::FromString(bCurrent ? TEXT("\x25B6") : (bBreakpoint ? TEXT("\x25CF") : TEXT("")));
			Color	= bCurrent ? FLinearColor(1.0f, 0.78f, 0.16f) : FLinearColor(1.0f, 0.18f, 0.12f);
			Tooltip = bCurrent
						  ? LOCTEXT("InstructionPointerTooltip", "Current instruction pointer")
						  : (bBreakpoint ? LOCTEXT("BreakpointTooltip", "Breakpoint") : FText::GetEmpty());
		}
		else if (ColumnName == TEXT("Entry"))
		{
			Text	= Item->EntryPointLabel.IsEmpty()
						  ? FText::GetEmpty()
						  : FText::FromString(FString::Printf(TEXT("ENTRY  %s"), *Item->EntryPointLabel));
			Color	= FLinearColor(0.36f, 0.78f, 1.0f);
			Tooltip = LOCTEXT("EntryPointTooltip", "Exported Udon event or function starts here");
		}
		else if (ColumnName == TEXT("Address"))
		{
			Text  = FText::FromString(FString::Printf(TEXT("%08X"), Item->Address));
			Color = FLinearColor(0.50f, 0.55f, 0.62f);
		}
		else if (ColumnName == TEXT("Opcode"))
		{
			Text  = FText::FromString(Item->Opcode);
			Color = FRedUdonProgramEditorPrivate::OpcodeColor(Item->Opcode);
		}
		else if (ColumnName == TEXT("Operand"))
		{
			Text  = FText::FromString(Item->Operand);
			Color = FLinearColor(0.95f, 0.82f, 0.40f);
		}
		else
		{
			Text	= FText::FromString(Item->Comment);
			Tooltip = Text;
			Color	= Item->bUnsupportedExtern
						  ? FLinearColor(1.0f, 0.25f, 0.20f)
						  : FLinearColor(0.45f, 0.80f, 0.52f);
		}

		const FLinearColor Background = bCurrent
											? FLinearColor(0.04f, 0.24f, 0.40f, 0.90f)
											: (Item->EntryPointLabel.IsEmpty()
												   ? FLinearColor::Transparent
												   : FLinearColor(0.03f, 0.12f, 0.20f, 0.65f));
		return SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush(TEXT("WhiteBrush")))
			.BorderBackgroundColor(Background)
			.Padding(FMargin(5.0f, Item->EntryPointLabel.IsEmpty() ? 2.0f : 4.0f))
			.ToolTipText(Tooltip)
				[SNew(STextBlock)
					 .Text(Text)
					 .Font(Font)
					 .ColorAndOpacity(Color)
					 .OverflowPolicy(ETextOverflowPolicy::Ellipsis)];
	}

private:
	TSharedPtr<FRedUdonEditorInstruction> Item;
	bool								  bCurrent	  = false;
	bool								  bBreakpoint = false;
};

class SRedUdonHeapRow final : public SMultiColumnTableRow<TSharedPtr<FRedUdonEditorHeapRow>>
{
public:
	SLATE_BEGIN_ARGS(SRedUdonHeapRow) {}
	SLATE_ARGUMENT(TSharedPtr<FRedUdonEditorHeapRow>, Item)
	SLATE_ARGUMENT(FString, Value)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, const TSharedRef<STableViewBase>& OwnerTable)
	{
		Item  = Args._Item;
		Value = Args._Value;
		SMultiColumnTableRow::Construct(
			FSuperRowType::FArguments().Padding(FMargin(0.0f, 1.0f)), OwnerTable);
	}

	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& ColumnName) override
	{
		FString		 CellText;
		FLinearColor Color;
		if (ColumnName == TEXT("Address"))
		{
			CellText = FString::Printf(TEXT("%08X"), Item->Address);
			Color	 = FLinearColor(0.50f, 0.55f, 0.62f);
		}
		else if (ColumnName == TEXT("Symbol"))
		{
			CellText = Item->Symbol.ToString();
			Color	 = FLinearColor(0.40f, 0.80f, 1.0f);
		}
		else if (ColumnName == TEXT("Type"))
		{
			CellText = Item->Type.ToString();
			Color	 = FLinearColor(0.75f, 0.60f, 1.0f);
		}
		else
		{
			CellText = Value;
			Color	 = FLinearColor(0.90f, 0.82f, 0.50f);
		}
		return SNew(STextBlock)
			.Text(FText::FromString(CellText))
			.ToolTipText(FText::FromString(CellText))
			.Font(FAppStyle::GetFontStyle(TEXT("MonoFont")))
			.ColorAndOpacity(Color)
			.Margin(FMargin(5.0f, 2.0f))
			.OverflowPolicy(ETextOverflowPolicy::Ellipsis);
	}

private:
	TSharedPtr<FRedUdonEditorHeapRow> Item;
	FString							  Value;
};

class SRedUdonValueNodeRow final : public SMultiColumnTableRow<TSharedPtr<FRedUdonEditorValueNode>>
{
public:
	SLATE_BEGIN_ARGS(SRedUdonValueNodeRow) {}
	SLATE_ARGUMENT(TSharedPtr<FRedUdonEditorValueNode>, Item)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, const TSharedRef<STableViewBase>& OwnerTable)
	{
		Item = Args._Item;
		SMultiColumnTableRow::Construct(
			FSuperRowType::FArguments().Padding(FMargin(0.0f, 1.0f)), OwnerTable);
	}

	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& ColumnName) override
	{
		FString		 CellText;
		FLinearColor Color(0.82f, 0.82f, 0.82f);
		if (ColumnName == TEXT("Address"))
		{
			CellText = Item->Address;
			Color	 = FLinearColor(0.50f, 0.55f, 0.62f);
		}
		else if (ColumnName == TEXT("Name"))
		{
			return SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SExpanderArrow, SharedThis(this))] + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)[SNew(STextBlock).Text(FText::FromString(Item->Name)).ToolTipText(FText::FromString(Item->Name)).Font(FAppStyle::GetFontStyle(TEXT("MonoFont"))).ColorAndOpacity(FLinearColor(0.40f, 0.80f, 1.0f)).OverflowPolicy(ETextOverflowPolicy::Ellipsis)];
		}
		else if (ColumnName == TEXT("Type"))
		{
			CellText = Item->Type;
			Color	 = FLinearColor(0.75f, 0.60f, 1.0f);
		}
		else
		{
			CellText = Item->Value;
			Color	 = FLinearColor(0.90f, 0.82f, 0.50f);
		}

		return SNew(STextBlock)
			.Text(FText::FromString(CellText))
			.ToolTipText(FText::FromString(CellText))
			.Font(FAppStyle::GetFontStyle(TEXT("MonoFont")))
			.ColorAndOpacity(Color)
			.Margin(FMargin(5.0f, 2.0f))
			.OverflowPolicy(ETextOverflowPolicy::Ellipsis);
	}

private:
	TSharedPtr<FRedUdonEditorValueNode> Item;
};

class SRedUdonBreakpointRow final : public SMultiColumnTableRow<TSharedPtr<FRedUdonEditorBreakpoint>>
{
public:
	SLATE_BEGIN_ARGS(SRedUdonBreakpointRow) {}
	SLATE_ARGUMENT(TSharedPtr<FRedUdonEditorBreakpoint>, Item)
	SLATE_EVENT(FOnCheckStateChanged, OnEnabledChanged)
	SLATE_EVENT(FSimpleDelegate, OnRemove)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, const TSharedRef<STableViewBase>& OwnerTable)
	{
		Item			 = Args._Item;
		OnEnabledChanged = Args._OnEnabledChanged;
		OnRemove		 = Args._OnRemove;
		SMultiColumnTableRow::Construct(FSuperRowType::FArguments().Padding(FMargin(0.0f, 1.0f)), OwnerTable);
	}

	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& ColumnName) override
	{
		if (ColumnName == TEXT("Enabled"))
		{
			return SNew(SCheckBox)
				.IsChecked(Item->bEnabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
				.OnCheckStateChanged(OnEnabledChanged)
				.ToolTipText(LOCTEXT("BreakpointEnabledTooltip", "Enable or disable this breakpoint without removing it"));
		}
		if (ColumnName == TEXT("Remove"))
		{
			return SNew(SButton)
				.ButtonStyle(FAppStyle::Get(), TEXT("SimpleButton"))
				.ToolTipText(LOCTEXT("RemoveBreakpointTooltip", "Remove this breakpoint from every source"))
				.OnClicked_Lambda([Remove = OnRemove]()
								  {
						Remove.ExecuteIfBound();
						return FReply::Handled(); })
					[SNew(STextBlock).Text(FText::FromString(TEXT("\x2715")))];
		}

		FString Text;
		if (ColumnName == TEXT("Address"))
			Text = FString::Printf(TEXT("0x%08X"), Item->Address);
		else if (ColumnName == TEXT("Entry"))
			Text = Item->EntryPoint.IsEmpty() ? TEXT("-") : Item->EntryPoint;
		else
			Text = Item->bEditor && Item->bMCP ? TEXT("Editor + MCP") : (Item->bMCP ? TEXT("MCP") : TEXT("Editor"));
		return SNew(STextBlock)
			.Text(FText::FromString(Text))
			.Font(FAppStyle::GetFontStyle(ColumnName == TEXT("Address") ? TEXT("MonoFont") : TEXT("NormalFont")))
			.ColorAndOpacity(ColumnName == TEXT("Source") && Item->bMCP
								 ? FLinearColor(0.95f, 0.70f, 0.25f)
								 : FLinearColor(0.78f, 0.80f, 0.84f))
			.Margin(FMargin(5.0f, 2.0f));
	}

private:
	TSharedPtr<FRedUdonEditorBreakpoint> Item;
	FOnCheckStateChanged				 OnEnabledChanged;
	FSimpleDelegate						 OnRemove;
};

class SRedUdonEventHistoryRow final : public SMultiColumnTableRow<TSharedPtr<FRedUdonEditorEventRow>>
{
public:
	SLATE_BEGIN_ARGS(SRedUdonEventHistoryRow) {}
	SLATE_ARGUMENT(TSharedPtr<FRedUdonEditorEventRow>, Item)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, const TSharedRef<STableViewBase>& OwnerTable)
	{
		Item = Args._Item;
		SMultiColumnTableRow::Construct(FSuperRowType::FArguments().Padding(FMargin(0.0f, 1.0f)), OwnerTable);
	}

	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& ColumnName) override
	{
		FString		 Text;
		FLinearColor Color(0.78f, 0.80f, 0.84f);
		if (ColumnName == TEXT("Time"))
			Text = Item->Time;
		else if (ColumnName == TEXT("State"))
		{
			Text  = Item->State;
			Color = FRedUdonProgramEditorPrivate::EventTraceStateColor(Item->State);
		}
		else if (ColumnName == TEXT("Event"))
		{
			Text  = Item->Event;
			Color = FLinearColor(0.38f, 0.80f, 1.0f);
		}
		else if (ColumnName == TEXT("Source"))
			Text = Item->Source;
		else if (ColumnName == TEXT("Count"))
		{
			Text  = Item->Count;
			Color = FLinearColor(0.95f, 0.80f, 0.35f);
		}
		else if (ColumnName == TEXT("Dispatcher"))
			Text = Item->Dispatcher;
		else
			Text = Item->Detail;
		return SNew(STextBlock)
			.Text(FText::FromString(Text))
			.ToolTipText(FText::FromString(Text))
			.Font(FAppStyle::GetFontStyle(TEXT("MonoFont")))
			.ColorAndOpacity(Color)
			.Margin(FMargin(5.0f, 2.0f))
			.OverflowPolicy(ETextOverflowPolicy::Ellipsis);
	}

private:
	TSharedPtr<FRedUdonEditorEventRow> Item;
};
}

FRedUdonProgramEditor::~FRedUdonProgramEditor()
{
	FRedUdonProgramEditorPrivate::OpenEditors.Remove(this);
	if (RuntimeReadyHandle.IsValid())
	{
		URedUdonBehaviourComponent::OnRuntimeReady().Remove(RuntimeReadyHandle);
	}
	if (EventHistoryTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(EventHistoryTickerHandle);
	}
}

void FRedUdonProgramEditor::FocusRuntimeBreakpoint(URedUdonBehaviourComponent* Component, const int32 Address)
{
	if (!Component || !Component->Program)
		return;
	for (FRedUdonProgramEditor* Editor : FRedUdonProgramEditorPrivate::OpenEditors)
	{
		if (Editor && Editor->Program.IsValid() && Editor->Program->HasSameDebugIdentity(Component->Program))
		{
			Editor->HandleRuntimeBreakpoint(Component, Address);
		}
	}
}

void FRedUdonProgramEditor::RefreshOpenEditorsForProgram(URedUdonProgram* ChangedProgram)
{
	if (!ChangedProgram)
		return;
	for (FRedUdonProgramEditor* Editor : FRedUdonProgramEditorPrivate::OpenEditors)
	{
		if (Editor && Editor->Program.IsValid() && Editor->Program->HasSameDebugIdentity(ChangedProgram))
		{
			Editor->Breakpoints = Editor->Program->GetEditorDebugBreakpoints();
			Editor->RefreshBreakpointRows();
			Editor->RefreshDebugger();
		}
	}
}

void FRedUdonProgramEditor::RefreshAllOpenEditors()
{
	for (FRedUdonProgramEditor* Editor : FRedUdonProgramEditorPrivate::OpenEditors)
	{
		if (Editor && Editor->Program.IsValid())
		{
			Editor->Breakpoints = Editor->Program->GetEditorDebugBreakpoints();
			Editor->RefreshBreakpointRows();
			Editor->RefreshDebugger();
		}
	}
}

void FRedUdonProgramEditor::InitEditor(
	EToolkitMode::Type				Mode,
	const TSharedPtr<IToolkitHost>& InToolkitHost,
	URedUdonProgram*				InProgram)
{
	Program = InProgram;
	DebugVM.InitializeDebug(InProgram);
	Breakpoints = InProgram->GetEditorDebugBreakpoints();
	FRedUdonProgramEditorPrivate::OpenEditors.AddUnique(this);
	RuntimeReadyHandle = URedUdonBehaviourComponent::OnRuntimeReady().AddSP(
		this,
		&FRedUdonProgramEditor::HandleRuntimeReady);
	EventHistoryTickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateSP(this, &FRedUdonProgramEditor::TickEventHistory),
		0.2f);
	RefreshDebugTargets();

	TMap<int32, const FRedUdonHeapVariable*> HeapByAddress;
	for (const FRedUdonHeapVariable& Variable : InProgram->InitialHeap)
	{
		HeapByAddress.Add(Variable.Address, &Variable);
		TSharedPtr<FRedUdonEditorHeapRow> Row = MakeShared<FRedUdonEditorHeapRow>();
		Row->Address						  = Variable.Address;
		Row->Symbol							  = Variable.Symbol;
		Row->Type							  = Variable.UdonType;
		Row->InitialValue					  = Variable.ValueText;
		HeapRows.Add(Row);
	}
	HeapRows.Sort([](const auto& A, const auto& B)
				  { return A->Address < B->Address; });
	FilteredHeapRows = HeapRows;

	TMap<int32, TArray<FName>> EntryPointsByAddress;
	for (const TPair<FName, int32>& Event : InProgram->ExportedEvents)
	{
		EntryPointsByAddress.FindOrAdd(Event.Value).Add(Event.Key);
	}
	for (TPair<int32, TArray<FName>>& EntryPoints : EntryPointsByAddress)
	{
		EntryPoints.Value.Sort(FNameLexicalLess());
	}

	for (const FRedUdonInstruction& Instruction : InProgram->Instructions)
	{
		TSharedPtr<FRedUdonEditorInstruction> Row = MakeShared<FRedUdonEditorInstruction>();
		Row->Address							  = Instruction.Address;
		Row->Opcode								  = FRedUdonProgramEditorPrivate::OpcodeName(Instruction.Opcode);
		Row->Operand							  = Instruction.OperandHex;
		if (const TArray<FName>* EntryPoints = EntryPointsByAddress.Find(Instruction.Address))
		{
			TArray<FString> Names;
			Names.Reserve(EntryPoints->Num());
			for (const FName EntryPoint : *EntryPoints)
			{
				Names.Add(EntryPoint.ToString());
			}
			Row->EntryPointLabel = FString::Join(Names, TEXT(", "));
		}
		if (Instruction.bHasOperand)
		{
			const uint32 Operand = FCString::Strtoui64(*Instruction.OperandHex, nullptr, 16);
			if (const FRedUdonHeapVariable* const* Variable = HeapByAddress.Find(static_cast<int32>(Operand)))
			{
				Row->Comment = FString::Printf(TEXT("; %s : %s = %s"),
											   *(*Variable)->Symbol.ToString(),
											   *(*Variable)->UdonType.ToString(),
											   *(*Variable)->ValueText);
				if (Instruction.Opcode == ERedUdonOpcode::Extern && (*Variable)->InitialValue.Type == ERedUdonValueType::String && !FRedUdonExternRegistry::Get().Find(FName((*Variable)->InitialValue.String)) && !FRedUdonVM::IsIntrinsicExtern(FName((*Variable)->InitialValue.String)))
				{
					Row->bUnsupportedExtern = true;
					Row->Comment += TEXT("  [UNSUPPORTED]");
				}
			}
		}
		Instructions.Add(Row);
	}
	FilteredInstructions = Instructions;

	for (const TPair<FName, int32>& Event : InProgram->ExportedEvents)
	{
		Events.Add(MakeShared<FString>(Event.Key.ToString()));
	}
	Events.Sort([](const auto& A, const auto& B)
				{ return *A < *B; });
	if (!Events.IsEmpty())
		SelectedEvent = Events[0];

	RefreshBreakpointRows();

	const TSharedRef<FTabManager::FLayout> Layout = FTabManager::NewLayout(TEXT("RedUdonProgramEditor_Layout_v4"))
														->AddArea(FTabManager::NewPrimaryArea()->SetOrientation(Orient_Horizontal)->Split(FTabManager::NewStack()->SetSizeCoefficient(0.66f)->AddTab(DisassemblyTabId, ETabState::OpenedTab))->Split(FTabManager::NewSplitter()->SetOrientation(Orient_Vertical)->SetSizeCoefficient(0.34f)->Split(FTabManager::NewStack()->SetSizeCoefficient(0.30f)->AddTab(DebuggerTabId, ETabState::OpenedTab)->AddTab(BreakpointsTabId, ETabState::OpenedTab)->AddTab(EventHistoryTabId, ETabState::OpenedTab)->SetForegroundTab(DebuggerTabId))->Split(FTabManager::NewStack()->SetSizeCoefficient(0.70f)->AddTab(HeapTabId, ETabState::OpenedTab))));

	InitAssetEditor(Mode, InToolkitHost, AppIdentifier, Layout, true, true, InProgram);

	TSharedRef<FExtender> ToolbarExtender = MakeShared<FExtender>();
	ToolbarExtender->AddToolBarExtension(
		TEXT("Asset"),
		EExtensionHook::After,
		GetToolkitCommands(),
		FToolBarExtensionDelegate::CreateSP(this, &FRedUdonProgramEditor::FillDebuggerToolbar));
	AddToolbarExtender(ToolbarExtender);
	RegenerateMenusAndToolbars();
}

void FRedUdonProgramEditor::RegisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	WorkspaceMenuCategory = InTabManager->AddLocalWorkspaceMenuCategory(LOCTEXT("Workspace", "Udon Program"));
	FAssetEditorToolkit::RegisterTabSpawners(InTabManager);
	InTabManager->RegisterTabSpawner(DisassemblyTabId, FOnSpawnTab::CreateSP(this, &FRedUdonProgramEditor::SpawnDisassemblyTab))
		.SetDisplayName(LOCTEXT("Disassembly", "Disassembly"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef());
	InTabManager->RegisterTabSpawner(HeapTabId, FOnSpawnTab::CreateSP(this, &FRedUdonProgramEditor::SpawnHeapTab))
		.SetDisplayName(LOCTEXT("Heap", "Heap"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef());
	InTabManager->RegisterTabSpawner(DebuggerTabId, FOnSpawnTab::CreateSP(this, &FRedUdonProgramEditor::SpawnDebuggerTab))
		.SetDisplayName(LOCTEXT("Debugger", "Debugger"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef());
	InTabManager->RegisterTabSpawner(BreakpointsTabId, FOnSpawnTab::CreateSP(this, &FRedUdonProgramEditor::SpawnBreakpointsTab))
		.SetDisplayName(LOCTEXT("Breakpoints", "Breakpoints"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef());
	InTabManager->RegisterTabSpawner(EventHistoryTabId, FOnSpawnTab::CreateSP(this, &FRedUdonProgramEditor::SpawnEventHistoryTab))
		.SetDisplayName(LOCTEXT("EventHistory", "Event History"))
		.SetGroup(WorkspaceMenuCategory.ToSharedRef());
}

void FRedUdonProgramEditor::UnregisterTabSpawners(const TSharedRef<FTabManager>& InTabManager)
{
	InTabManager->UnregisterTabSpawner(DisassemblyTabId);
	InTabManager->UnregisterTabSpawner(HeapTabId);
	InTabManager->UnregisterTabSpawner(DebuggerTabId);
	InTabManager->UnregisterTabSpawner(BreakpointsTabId);
	InTabManager->UnregisterTabSpawner(EventHistoryTabId);
	FAssetEditorToolkit::UnregisterTabSpawners(InTabManager);
}

TSharedRef<SDockTab> FRedUdonProgramEditor::SpawnDisassemblyTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(5.0f, 4.0f)[SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1.0f)[SNew(SSearchBox).HintText(LOCTEXT("InstructionSearchHint", "Search address, entry point, opcode, operand or comment")).OnTextChanged(this, &FRedUdonProgramEditor::OnInstructionSearchTextChanged)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f, 4.0f, 0.0f)[SNew(STextBlock).Text(this, &FRedUdonProgramEditor::GetInstructionFilterSummary).ColorAndOpacity(FLinearColor(0.55f, 0.60f, 0.68f))]] + SVerticalBox::Slot().FillHeight(1.0f)[SAssignNew(InstructionList, SListView<TSharedPtr<FRedUdonEditorInstruction>>).ListItemsSource(&FilteredInstructions).OnGenerateRow(this, &FRedUdonProgramEditor::GenerateInstructionRow).OnMouseButtonDoubleClick(this, &FRedUdonProgramEditor::OnInstructionDoubleClicked).SelectionMode(ESelectionMode::Single).HeaderRow(SNew(SHeaderRow) + SHeaderRow::Column(TEXT("State")).FixedWidth(38.0f).DefaultLabel(FText::GetEmpty()) + SHeaderRow::Column(TEXT("Entry")).FixedWidth(190.0f).DefaultLabel(LOCTEXT("EntryColumn", "Entry point")) + SHeaderRow::Column(TEXT("Address")).FixedWidth(88.0f).DefaultLabel(LOCTEXT("AddressColumn", "Address")) + SHeaderRow::Column(TEXT("Opcode")).FixedWidth(125.0f).DefaultLabel(LOCTEXT("OpcodeColumn", "Opcode")) + SHeaderRow::Column(TEXT("Operand")).FixedWidth(125.0f).DefaultLabel(LOCTEXT("OperandColumn", "Operand")) + SHeaderRow::Column(TEXT("Comment")).FillWidth(1.0f).DefaultLabel(LOCTEXT("CommentColumn", "Resolved value / comment")))]];
}

TSharedRef<SDockTab> FRedUdonProgramEditor::SpawnHeapTab(const FSpawnTabArgs& Args)
{
	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	FDetailsViewArgs	   DetailsArgs;
	DetailsArgs.NameAreaSettings		  = FDetailsViewArgs::HideNameArea;
	DetailsArgs.bUpdatesFromSelection	  = false;
	DetailsArgs.bLockable				  = false;
	DetailsArgs.bAllowSearch			  = true;
	DetailsArgs.bHideSelectionTip		  = true;
	DetailsArgs.bShowPropertyMatrixButton = false;
	DetailsArgs.bShowOptions			  = false;
	FStructureDetailsViewArgs StructureArgs;
	StructureArgs.bShowObjects = true;
	HeapStructureDetailsView   = PropertyEditor.CreateStructureDetailView(DetailsArgs, StructureArgs, nullptr);
	HeapObjectDetailsView	   = PropertyEditor.CreateDetailView(DetailsArgs);
	HeapStructureDetailsView->GetDetailsView()->SetIsPropertyEditingEnabledDelegate(
		FIsPropertyEditingEnabled::CreateLambda([]()
												{ return false; }));
	HeapObjectDetailsView->SetIsPropertyEditingEnabledDelegate(
		FIsPropertyEditingEnabled::CreateLambda([]()
												{ return false; }));

	return SNew(SDockTab)
		[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(5.0f, 4.0f)[SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1.0f)[SNew(SSearchBox).HintText(LOCTEXT("HeapSearchHint", "Search address, symbol, type or value")).OnTextChanged(this, &FRedUdonProgramEditor::OnHeapSearchTextChanged)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10.0f, 0.0f, 4.0f, 0.0f)[SNew(STextBlock).Text(this, &FRedUdonProgramEditor::GetHeapFilterSummary).ColorAndOpacity(FLinearColor(0.55f, 0.60f, 0.68f))]] + SVerticalBox::Slot().FillHeight(1.0f)[SNew(SSplitter).Orientation(Orient_Vertical) + SSplitter::Slot().Value(0.62f)[SAssignNew(HeapList, SListView<TSharedPtr<FRedUdonEditorHeapRow>>).ListItemsSource(&FilteredHeapRows).OnGenerateRow(this, &FRedUdonProgramEditor::GenerateHeapRow).OnSelectionChanged(this, &FRedUdonProgramEditor::OnHeapRowSelected).SelectionMode(ESelectionMode::Single).HeaderRow(SNew(SHeaderRow) + SHeaderRow::Column(TEXT("Address")).FixedWidth(92.0f).DefaultLabel(LOCTEXT("HeapAddressColumn", "Address")) + SHeaderRow::Column(TEXT("Symbol")).FillWidth(0.42f).DefaultLabel(LOCTEXT("HeapSymbolColumn", "Symbol")) + SHeaderRow::Column(TEXT("Type")).FillWidth(0.24f).DefaultLabel(LOCTEXT("HeapTypeColumn", "Type")) + SHeaderRow::Column(TEXT("Value")).FillWidth(0.34f).DefaultLabel(LOCTEXT("HeapValueColumn", "Value")))] + SSplitter::Slot().Value(0.38f)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(6.0f, 4.0f)[SNew(STextBlock).Text(LOCTEXT("HeapValueInspectorLabel", "Selected value")).Font(FAppStyle::GetFontStyle(TEXT("NormalFontBold")))] + SVerticalBox::Slot().FillHeight(1.0f)[SAssignNew(HeapDetailsSwitcher, SWidgetSwitcher).WidgetIndex(0) + SWidgetSwitcher::Slot()[HeapStructureDetailsView->GetWidget().ToSharedRef()] + SWidgetSwitcher::Slot()[HeapObjectDetailsView.ToSharedRef()]]]]];
}

TSharedRef<SDockTab> FRedUdonProgramEditor::SpawnDebuggerTab(const FSpawnTabArgs& Args)
{
	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	FDetailsViewArgs	   DetailsArgs;
	DetailsArgs.NameAreaSettings		  = FDetailsViewArgs::HideNameArea;
	DetailsArgs.bUpdatesFromSelection	  = false;
	DetailsArgs.bLockable				  = false;
	DetailsArgs.bAllowSearch			  = true;
	DetailsArgs.bHideSelectionTip		  = true;
	DetailsArgs.bShowPropertyMatrixButton = false;
	DetailsArgs.bShowOptions			  = false;
	FStructureDetailsViewArgs StructureArgs;
	StructureArgs.bShowObjects = true;
	StackStructureDetailsView  = PropertyEditor.CreateStructureDetailView(DetailsArgs, StructureArgs, nullptr);
	StackObjectDetailsView	   = PropertyEditor.CreateDetailView(DetailsArgs);
	StackStructureDetailsView->GetDetailsView()->SetIsPropertyEditingEnabledDelegate(
		FIsPropertyEditingEnabled::CreateLambda([]()
												{ return false; }));
	StackObjectDetailsView->SetIsPropertyEditingEnabledDelegate(
		FIsPropertyEditingEnabled::CreateLambda([]()
												{ return false; }));

	return SNew(SDockTab)
		[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(6.0f)[SNew(SBorder).BorderImage(FAppStyle::GetBrush(TEXT("WhiteBrush"))).BorderBackgroundColor(FLinearColor(0.035f, 0.10f, 0.16f, 0.90f)).Padding(FMargin(8.0f, 6.0f))[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 1.0f, 8.0f, 0.0f)[SNew(STextBlock).Text(FText::FromString(TEXT("\x25CF"))).ColorAndOpacity(FLinearColor(0.25f, 0.75f, 1.0f))] + SHorizontalBox::Slot().FillWidth(1.0f)[SNew(STextBlock).Text(this, &FRedUdonProgramEditor::GetStatusText).Font(FAppStyle::GetFontStyle(TEXT("MonoFont"))).AutoWrapText(true)]]] + SVerticalBox::Slot().AutoHeight().Padding(8.0f, 2.0f, 8.0f, 3.0f)[SNew(STextBlock).Text(LOCTEXT("StackLabel", "Value stack (top first)")).Font(FAppStyle::GetFontStyle(TEXT("NormalFontBold")))] + SVerticalBox::Slot().FillHeight(1.0f).Padding(6.0f, 0.0f, 6.0f, 6.0f)[SNew(SSplitter).Orientation(Orient_Vertical) + SSplitter::Slot().Value(0.55f)[SNew(SBorder).Padding(2.0f).BorderImage(FAppStyle::GetBrush(TEXT("ToolPanel.GroupBorder")))[SAssignNew(StackValueTree, STreeView<TSharedPtr<FRedUdonEditorValueNode>>).TreeItemsSource(&StackValueRoots).OnGenerateRow(this, &FRedUdonProgramEditor::GenerateValueNodeRow).OnGetChildren(this, &FRedUdonProgramEditor::GetValueNodeChildren).OnSelectionChanged(this, &FRedUdonProgramEditor::OnStackValueSelected).SelectionMode(ESelectionMode::Single).HeaderRow(SNew(SHeaderRow) + SHeaderRow::Column(TEXT("Address")).FixedWidth(105.0f).DefaultLabel(LOCTEXT("StackAddressColumn", "Heap address")) + SHeaderRow::Column(TEXT("Name")).FillWidth(0.30f).DefaultLabel(LOCTEXT("StackNameColumn", "Stack / symbol")) + SHeaderRow::Column(TEXT("Type")).FillWidth(0.25f).DefaultLabel(LOCTEXT("StackTypeColumn", "Type")) + SHeaderRow::Column(TEXT("Value")).FillWidth(0.45f).DefaultLabel(LOCTEXT("StackValueColumn", "Value")))]] + SSplitter::Slot().Value(0.45f)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(6.0f, 4.0f)[SNew(STextBlock).Text(LOCTEXT("StackValueInspectorLabel", "Selected stack value")).Font(FAppStyle::GetFontStyle(TEXT("NormalFontBold")))] + SVerticalBox::Slot().FillHeight(1.0f)[SAssignNew(StackDetailsSwitcher, SWidgetSwitcher).WidgetIndex(0) + SWidgetSwitcher::Slot()[StackStructureDetailsView->GetWidget().ToSharedRef()] + SWidgetSwitcher::Slot()[StackObjectDetailsView.ToSharedRef()]]]]];
}

TSharedRef<SDockTab> FRedUdonProgramEditor::SpawnBreakpointsTab(const FSpawnTabArgs& Args)
{
	RefreshBreakpointRows();
	return SNew(SDockTab)
		[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(5.0f, 4.0f)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 4.0f, 0.0f)[SNew(SButton).Text(LOCTEXT("EnableAllBreakpoints", "Enable all")).OnClicked_Lambda([this]()
																																																																 { SetAllBreakpointsEnabled(true); return FReply::Handled(); })] +
																					SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 4.0f, 0.0f)[SNew(SButton).Text(LOCTEXT("DisableAllBreakpoints", "Disable all")).OnClicked_Lambda([this]()
																																																											{ SetAllBreakpointsEnabled(false); return FReply::Handled(); })] +
																					SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f, 4.0f, 0.0f)[SNew(SButton).Text(LOCTEXT("ClearMCPBreakpoints", "Reset MCP asset")).ToolTipText(LOCTEXT("ClearMCPBreakpointsTooltip", "Remove all breakpoints installed through MCP, preserving editor breakpoints")).OnClicked_Lambda([this]()
																																																																																												{ ClearMCPBreakpoints(); return FReply::Handled(); })] +
																					SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f, 4.0f, 0.0f)[SNew(SButton).Text(LOCTEXT("ClearAllMCPBreakpointsGlobally", "Reset MCP all")).ToolTipText(LOCTEXT("ClearAllMCPBreakpointsGloballyTooltip", "Remove MCP breakpoints from every Udon program")).OnClicked_Lambda([this]()
																																																																																									   { ClearAllMCPBreakpointsGlobally(); return FReply::Handled(); })] +
																					SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 4.0f, 0.0f)[SNew(SButton).Text(LOCTEXT("ClearAllEditorBreakpointsGlobally", "Reset Editor all")).ToolTipText(LOCTEXT("ClearAllEditorBreakpointsGloballyTooltip", "Remove editor breakpoints from every Udon program")).OnClicked_Lambda([this]()
																																																																																												   { ClearAllEditorBreakpointsGlobally(); return FReply::Handled(); })] +
																					SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(LOCTEXT("ClearAllBreakpoints", "Clear all")).OnClicked_Lambda([this]()
																																																		{ ClearAllBreakpoints(); return FReply::Handled(); })]] +
		 SVerticalBox::Slot().FillHeight(1.0f)
			 [SAssignNew(BreakpointList, SListView<TSharedPtr<FRedUdonEditorBreakpoint>>)
				  .ListItemsSource(&BreakpointRows)
				  .OnGenerateRow(this, &FRedUdonProgramEditor::GenerateBreakpointRow)
				  .OnMouseButtonDoubleClick_Lambda([this](TSharedPtr<FRedUdonEditorBreakpoint> Item)
												   {
				if (Item) FocusInstruction(Item->Address); })
				  .HeaderRow(
					  SNew(SHeaderRow) + SHeaderRow::Column(TEXT("Enabled")).FixedWidth(62.0f).DefaultLabel(LOCTEXT("BreakpointEnabledColumn", "On")) + SHeaderRow::Column(TEXT("Address")).FixedWidth(110.0f).DefaultLabel(LOCTEXT("BreakpointAddressColumn", "Address")) + SHeaderRow::Column(TEXT("Entry")).FillWidth(0.48f).DefaultLabel(LOCTEXT("BreakpointEntryColumn", "Entry point")) + SHeaderRow::Column(TEXT("Source")).FillWidth(0.32f).DefaultLabel(LOCTEXT("BreakpointSourceColumn", "Source")) + SHeaderRow::Column(TEXT("Remove")).FixedWidth(38.0f).DefaultLabel(FText::GetEmpty()))]];
}

TSharedRef<SDockTab> FRedUdonProgramEditor::SpawnEventHistoryTab(const FSpawnTabArgs& Args)
{
	RefreshEventHistory();
	return SNew(SDockTab)
		[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(5.0f, 4.0f)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[SNew(SButton).Text(LOCTEXT("ClearEventHistory", "Clear history")).ToolTipText(LOCTEXT("ClearEventHistoryTooltip", "Clear completed history while preserving live queued and delayed events")).IsEnabled_Lambda([this]()
																																																																																							 { return SelectedDebugTarget && SelectedDebugTarget->Component.IsValid(); })
																																				  .OnClicked_Lambda([this]()
																																									{
					ClearEventHistory();
					return FReply::Handled(); })] +
																					SHorizontalBox::Slot().FillWidth(1.0f).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(8.0f, 0.0f)[SNew(STextBlock).Text_Lambda([this]()
																																																					   { return FText::Format(
																																																							 LOCTEXT("EventHistoryCount", "{0} event records"),
																																																							 FText::AsNumber(EventHistoryRows.Num())); })
																																															  .ColorAndOpacity(FLinearColor(0.55f, 0.60f, 0.68f))]] +
		 SVerticalBox::Slot().FillHeight(1.0f)
			 [SAssignNew(EventHistoryList, SListView<TSharedPtr<FRedUdonEditorEventRow>>)
				  .ListItemsSource(&EventHistoryRows)
				  .OnGenerateRow(this, &FRedUdonProgramEditor::GenerateEventHistoryRow)
				  .OnMouseButtonDoubleClick_Lambda([this](TSharedPtr<FRedUdonEditorEventRow> Item)
												   {
				if (Item && Item->DispatchAddress != INDEX_NONE) FocusInstruction(Item->DispatchAddress); })
				  .SelectionMode(ESelectionMode::Single)
				  .HeaderRow(
					  SNew(SHeaderRow) + SHeaderRow::Column(TEXT("Time")).FixedWidth(82.0f).DefaultLabel(LOCTEXT("EventTimeColumn", "Time")) + SHeaderRow::Column(TEXT("State")).FixedWidth(105.0f).DefaultLabel(LOCTEXT("EventStateColumn", "State")) + SHeaderRow::Column(TEXT("Event")).FillWidth(0.20f).DefaultLabel(LOCTEXT("EventNameColumn", "Event")) + SHeaderRow::Column(TEXT("Source")).FixedWidth(125.0f).DefaultLabel(LOCTEXT("EventSourceColumn", "Dispatch")) + SHeaderRow::Column(TEXT("Count")).FixedWidth(58.0f).DefaultLabel(LOCTEXT("EventCountColumn", "Calls")) + SHeaderRow::Column(TEXT("Dispatcher")).FillWidth(0.34f).DefaultLabel(LOCTEXT("EventDispatcherColumn", "Caller / instruction")) + SHeaderRow::Column(TEXT("Detail")).FillWidth(0.46f).DefaultLabel(LOCTEXT("EventDetailColumn", "Result / pending")))]];
}

TSharedRef<ITableRow> FRedUdonProgramEditor::GenerateInstructionRow(
	TSharedPtr<FRedUdonEditorInstruction> Item,
	const TSharedRef<STableViewBase>&	  OwnerTable)
{
	const FRedUdonVM& ActiveVM = GetActiveVM();
	const bool		  bCurrent = ActiveVM.IsRunning() && ActiveVM.GetInstructionPointer() == Item->Address;
	return SNew(SRedUdonInstructionRow, OwnerTable)
		.Item(Item)
		.IsCurrent(bCurrent)
		.HasBreakpoint(Program.IsValid() && Program->GetDebugBreakpoints().Contains(Item->Address));
}

TSharedRef<ITableRow> FRedUdonProgramEditor::GenerateHeapRow(
	TSharedPtr<FRedUdonEditorHeapRow> Item,
	const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(SRedUdonHeapRow, OwnerTable)
		.Item(Item)
		.Value(GetHeapValue(*Item));
}

TSharedRef<ITableRow> FRedUdonProgramEditor::GenerateBreakpointRow(
	TSharedPtr<FRedUdonEditorBreakpoint> Item,
	const TSharedRef<STableViewBase>&	 OwnerTable)
{
	return SNew(SRedUdonBreakpointRow, OwnerTable)
		.Item(Item)
		.OnEnabledChanged(FOnCheckStateChanged::CreateSP(this, &FRedUdonProgramEditor::SetBreakpointEnabled, Item))
		.OnRemove(FSimpleDelegate::CreateSP(this, &FRedUdonProgramEditor::RemoveBreakpoint, Item));
}

TSharedRef<ITableRow> FRedUdonProgramEditor::GenerateEventHistoryRow(
	TSharedPtr<FRedUdonEditorEventRow> Item,
	const TSharedRef<STableViewBase>&  OwnerTable)
{
	return SNew(SRedUdonEventHistoryRow, OwnerTable).Item(Item);
}

TSharedRef<SWidget> FRedUdonProgramEditor::GenerateEventWidget(TSharedPtr<FString> Item) const
{
	return SNew(STextBlock).Text(Item ? FText::FromString(*Item) : FText::GetEmpty());
}

TSharedRef<SWidget> FRedUdonProgramEditor::GenerateDebugTargetWidget(
	TSharedPtr<FRedUdonEditorDebugTarget> Item) const
{
	return SNew(STextBlock).Text(Item ? FText::FromString(Item->Label) : FText::GetEmpty());
}

void FRedUdonProgramEditor::FillDebuggerToolbar(FToolBarBuilder& ToolbarBuilder)
{
	const FName StyleSet = FAppStyle::GetAppStyleSetName();
	ToolbarBuilder.BeginSection(TEXT("UdonDebugger"));
	ToolbarBuilder.AddToolBarButton(
		FUIAction(
			FExecuteAction::CreateSP(this, &FRedUdonProgramEditor::StartDebugging),
			FCanExecuteAction::CreateSP(this, &FRedUdonProgramEditor::CanStartSimulation)),
		NAME_None,
		LOCTEXT("SimulationLabel", "Simulation"),
		LOCTEXT("SimulationTooltip", "Run the selected event in the isolated asset-preview VM. Live PIE events are never started manually."),
		FSlateIcon(StyleSet, TEXT("PlayWorld.Simulate")));
	ToolbarBuilder.AddWidget(
		SNew(SBox)
			.WidthOverride(195.0f)
				[SNew(SSearchableComboBox)
					 .OptionsSource(&Events)
					 .InitiallySelectedItem(SelectedEvent)
					 .OnComboBoxOpening(this, &FRedUdonProgramEditor::OnEventComboOpening)
					 .OnGenerateWidget(this, &FRedUdonProgramEditor::GenerateEventWidget)
					 .OnSelectionChanged(this, &FRedUdonProgramEditor::OnEventSelected)
					 .SearchVisibility(EVisibility::Visible)
					 .ToolTipText(LOCTEXT("EventTooltip", "Entry event used by Simulation"))
						 [SNew(STextBlock).Text(this, &FRedUdonProgramEditor::GetSelectedEventText)]],
		TEXT("UdonDebugEvent"));
	ToolbarBuilder.AddSeparator();
	ToolbarBuilder.AddToolBarButton(
		FUIAction(
			FExecuteAction::CreateSP(this, &FRedUdonProgramEditor::ContinueDebugging),
			FCanExecuteAction::CreateSP(this, &FRedUdonProgramEditor::CanControlDebugging)),
		NAME_None,
		FText::GetEmpty(),
		LOCTEXT("ContinueTooltip", "Continue until breakpoint, error or return"),
		FSlateIcon(StyleSet, TEXT("PlayWorld.ResumePlaySession")));
	ToolbarBuilder.AddToolBarButton(
		FUIAction(
			FExecuteAction::CreateSP(this, &FRedUdonProgramEditor::PauseDebugging),
			FCanExecuteAction::CreateSP(this, &FRedUdonProgramEditor::CanPauseDebugging)),
		NAME_None,
		FText::GetEmpty(),
		LOCTEXT("PauseTooltip", "Pause the attached PIE session"),
		FSlateIcon(StyleSet, TEXT("PlayWorld.PausePlaySession")));
	ToolbarBuilder.AddToolBarButton(
		FUIAction(
			FExecuteAction::CreateSP(this, &FRedUdonProgramEditor::StepDebugging),
			FCanExecuteAction::CreateSP(this, &FRedUdonProgramEditor::CanControlDebugging)),
		NAME_None,
		FText::GetEmpty(),
		LOCTEXT("StepTooltip", "Execute one Udon instruction"),
		FSlateIcon(StyleSet, TEXT("PlayWorld.SingleFrameAdvance")));
	ToolbarBuilder.AddToolBarButton(
		FUIAction(
			FExecuteAction::CreateSP(this, &FRedUdonProgramEditor::StopDebugging),
			FCanExecuteAction::CreateSP(this, &FRedUdonProgramEditor::CanControlDebugging)),
		NAME_None,
		FText::GetEmpty(),
		LOCTEXT("StopTooltip", "Stop debugging and reset the instruction pointer"),
		FSlateIcon(StyleSet, TEXT("PlayWorld.StopPlaySession")));
	ToolbarBuilder.AddToolBarButton(
		FUIAction(FExecuteAction::CreateSP(this, &FRedUdonProgramEditor::OpenBreakpointsTab)),
		NAME_None,
		FText::GetEmpty(),
		LOCTEXT("BreakpointsTooltip", "Open the breakpoint table"),
		FSlateIcon(StyleSet, TEXT("Icons.Debug")));
	ToolbarBuilder.AddSeparator();
	ToolbarBuilder.AddWidget(
		SNew(SBox)
			.WidthOverride(230.0f)
				[SAssignNew(DebugTargetCombo, SComboBox<TSharedPtr<FRedUdonEditorDebugTarget>>)
					 .OptionsSource(&DebugTargets)
					 .InitiallySelectedItem(SelectedDebugTarget)
					 .OnComboBoxOpening(this, &FRedUdonProgramEditor::RefreshDebugTargets)
					 .OnGenerateWidget(this, &FRedUdonProgramEditor::GenerateDebugTargetWidget)
					 .OnSelectionChanged(this, &FRedUdonProgramEditor::OnDebugTargetSelected)
					 .ToolTipText(LOCTEXT("DebugTargetTooltip", "Select the preview VM or a live PIE Udon component"))
						 [SNew(STextBlock).Text(this, &FRedUdonProgramEditor::GetSelectedDebugTargetText)]],
		TEXT("UdonDebugTarget"));
	ToolbarBuilder.EndSection();
}

void FRedUdonProgramEditor::OnEventSelected(TSharedPtr<FString> Item, ESelectInfo::Type)
{
	SelectedEvent = Item;
	if (!Item || !Program.IsValid())
	{
		return;
	}

	if (const int32* Address = Program->ExportedEvents.Find(FName(**Item)))
	{
		FocusInstruction(*Address);
	}
}

void FRedUdonProgramEditor::OnEventComboOpening()
{
	// SSearchableComboBox does not emit OnSelectionChanged when the already selected
	// event is clicked again. Navigating on open makes that repeated action useful.
	OnEventSelected(SelectedEvent, ESelectInfo::Direct);
}

void FRedUdonProgramEditor::OnInstructionSearchTextChanged(const FText& SearchText)
{
	InstructionSearchText = SearchText;
	RefreshInstructionFilter();
}

void FRedUdonProgramEditor::RefreshInstructionFilter()
{
	const FString Filter = InstructionSearchText.ToString().TrimStartAndEnd();
	FilteredInstructions.Reset();
	for (const TSharedPtr<FRedUdonEditorInstruction>& Row : Instructions)
	{
		if (!Row)
		{
			continue;
		}
		const FString SearchableText = FString::Printf(
			TEXT("%08X %s %s %s %s"),
			Row->Address,
			*Row->EntryPointLabel,
			*Row->Opcode,
			*Row->Operand,
			*Row->Comment);
		if (Filter.IsEmpty() || SearchableText.Contains(Filter, ESearchCase::IgnoreCase))
		{
			FilteredInstructions.Add(Row);
		}
	}
	if (InstructionList)
	{
		InstructionList->RequestListRefresh();
	}
}

void FRedUdonProgramEditor::OnHeapSearchTextChanged(const FText& SearchText)
{
	HeapSearchText = SearchText;
	RefreshHeapFilter();
}

void FRedUdonProgramEditor::RefreshHeapFilter()
{
	const FString Filter = HeapSearchText.ToString().TrimStartAndEnd();
	FilteredHeapRows.Reset();
	for (const TSharedPtr<FRedUdonEditorHeapRow>& Row : HeapRows)
	{
		if (!Row)
		{
			continue;
		}

		const FString SearchableText = FString::Printf(
			TEXT("%08X %s %s %s"),
			Row->Address,
			*Row->Symbol.ToString(),
			*Row->Type.ToString(),
			*GetHeapValue(*Row));
		if (Filter.IsEmpty() || SearchableText.Contains(Filter, ESearchCase::IgnoreCase))
		{
			FilteredHeapRows.Add(Row);
		}
	}

	if (HeapList)
	{
		HeapList->RequestListRefresh();
	}
}

void FRedUdonProgramEditor::OnHeapRowSelected(
	TSharedPtr<FRedUdonEditorHeapRow> Item,
	ESelectInfo::Type)
{
	SelectedHeapRow = Item;
	RefreshValueInspectors();
}

void FRedUdonProgramEditor::OnStackValueSelected(
	TSharedPtr<FRedUdonEditorValueNode> Item,
	ESelectInfo::Type)
{
	SelectedStackValue = Item;
	ShowStackValueDetails(Item && Item->bHasRuntimeValue ? &Item->RuntimeValue : nullptr);
}

void FRedUdonProgramEditor::ShowHeapValueDetails(const FRedUdonValue* Value)
{
	if (!HeapStructureDetailsView || !HeapObjectDetailsView || !HeapDetailsSwitcher)
	{
		return;
	}
	if (Value && Value->Type == ERedUdonValueType::Object && Value->Object)
	{
		HeapObjectDetailsView->SetObject(Value->Object, true);
		HeapDetailsSwitcher->SetActiveWidgetIndex(1);
		return;
	}

	HeapObjectDetailsView->SetObject(nullptr, true);
	if (Value)
	{
		HeapValueStruct														  = MakeShared<FStructOnScope>(FRedUdonValue::StaticStruct());
		*reinterpret_cast<FRedUdonValue*>(HeapValueStruct->GetStructMemory()) = *Value;
		HeapStructureDetailsView->SetStructureData(HeapValueStruct);
	}
	else
	{
		HeapValueStruct.Reset();
		HeapStructureDetailsView->SetStructureData(nullptr);
	}
	HeapDetailsSwitcher->SetActiveWidgetIndex(0);
}

void FRedUdonProgramEditor::ShowStackValueDetails(const FRedUdonValue* Value)
{
	if (!StackStructureDetailsView || !StackObjectDetailsView || !StackDetailsSwitcher)
	{
		return;
	}
	if (Value && Value->Type == ERedUdonValueType::Object && Value->Object)
	{
		StackObjectDetailsView->SetObject(Value->Object, true);
		StackDetailsSwitcher->SetActiveWidgetIndex(1);
		return;
	}

	StackObjectDetailsView->SetObject(nullptr, true);
	if (Value)
	{
		StackValueStruct													   = MakeShared<FStructOnScope>(FRedUdonValue::StaticStruct());
		*reinterpret_cast<FRedUdonValue*>(StackValueStruct->GetStructMemory()) = *Value;
		StackStructureDetailsView->SetStructureData(StackValueStruct);
	}
	else
	{
		StackValueStruct.Reset();
		StackStructureDetailsView->SetStructureData(nullptr);
	}
	StackDetailsSwitcher->SetActiveWidgetIndex(0);
}

TSharedRef<ITableRow> FRedUdonProgramEditor::GenerateValueNodeRow(
	TSharedPtr<FRedUdonEditorValueNode> Item,
	const TSharedRef<STableViewBase>&	OwnerTable)
{
	return SNew(SRedUdonValueNodeRow, OwnerTable).Item(Item);
}

void FRedUdonProgramEditor::GetValueNodeChildren(
	TSharedPtr<FRedUdonEditorValueNode>			 Item,
	TArray<TSharedPtr<FRedUdonEditorValueNode>>& OutChildren) const
{
	if (Item)
	{
		OutChildren = Item->Children;
	}
}

void FRedUdonProgramEditor::RefreshValueInspectors()
{
	const FString SelectedStackKey = SelectedStackValue
										 ? SelectedStackValue->Address + TEXT("|") + SelectedStackValue->Name
										 : FString();
	HeapInspectorRoots.Reset();
	StackValueRoots.Reset();
	SelectedStackValue.Reset();

	const FRedUdonVM&			 ActiveVM = GetActiveVM();
	const TArray<FRedUdonValue>& Heap	  = ActiveVM.GetHeap();
	if (SelectedHeapRow && Heap.IsValidIndex(SelectedHeapRow->Address))
	{
		HeapInspectorRoots.Add(FRedUdonProgramEditorPrivate::BuildValueNode(
			SelectedHeapRow->Symbol.ToString(),
			SelectedHeapRow->Type.ToString(),
			Heap[SelectedHeapRow->Address],
			FString::Printf(TEXT("0x%08X"), SelectedHeapRow->Address)));
		ShowHeapValueDetails(&Heap[SelectedHeapRow->Address]);
	}
	else
	{
		ShowHeapValueDetails(nullptr);
	}

	const TArray<uint32>& Stack		   = ActiveVM.GetStack();
	int32				  DisplayIndex = 0;
	int32				  RenderedRows = 0;
	for (int32 Index = Stack.Num() - 1; Index >= 0;)
	{
		const uint32 Address	 = Stack[Index];
		int32		 RepeatCount = 1;
		while (Index - RepeatCount >= 0 && Stack[Index - RepeatCount] == Address)
		{
			++RepeatCount;
		}

		const TSharedPtr<FRedUdonEditorHeapRow>* Row = HeapRows.FindByPredicate(
			[Address](const TSharedPtr<FRedUdonEditorHeapRow>& Candidate)
			{
				return Candidate && Candidate->Address == static_cast<int32>(Address);
			});
		const FString StackIndex = RepeatCount > 1
									   ? FString::Printf(TEXT("[%02d..%02d] x%d"), DisplayIndex, DisplayIndex + RepeatCount - 1, RepeatCount)
									   : FString::Printf(TEXT("[%02d]"), DisplayIndex);
		if (Row && Heap.IsValidIndex(static_cast<int32>(Address)))
		{
			StackValueRoots.Add(FRedUdonProgramEditorPrivate::BuildValueNode(
				FString::Printf(TEXT("%s  %s"), *StackIndex, *(*Row)->Symbol.ToString()),
				(*Row)->Type.ToString(),
				Heap[Address],
				FString::Printf(TEXT("0x%08X"), Address)));
		}
		else
		{
			TSharedPtr<FRedUdonEditorValueNode> RawNode = MakeShared<FRedUdonEditorValueNode>();
			RawNode->Address							= FString::Printf(TEXT("0x%08X"), Address);
			RawNode->Name								= StackIndex;
			RawNode->Type								= TEXT("<raw address>");
			RawNode->Value								= Heap.IsValidIndex(static_cast<int32>(Address))
															  ? FRedUdonProgramEditorPrivate::FormatUdonValue(Heap[Address])
															  : TEXT("<outside heap>");
			StackValueRoots.Add(RawNode);
		}

		DisplayIndex += RepeatCount;
		Index -= RepeatCount;
		if (++RenderedRows >= 512 && Index >= 0)
		{
			TSharedPtr<FRedUdonEditorValueNode> OmittedNode = MakeShared<FRedUdonEditorValueNode>();
			OmittedNode->Name								= FString::Printf(TEXT("... %d additional stack entries omitted ..."), Index + 1);
			StackValueRoots.Add(OmittedNode);
			break;
		}
	}

	if (HeapInspectorTree)
	{
		HeapInspectorTree->RequestTreeRefresh();
	}
	if (StackValueTree)
	{
		StackValueTree->RequestTreeRefresh();
		if (!SelectedStackKey.IsEmpty())
		{
			for (const TSharedPtr<FRedUdonEditorValueNode>& Root : StackValueRoots)
			{
				if (Root && Root->Address + TEXT("|") + Root->Name == SelectedStackKey)
				{
					SelectedStackValue = Root;
					StackValueTree->SetSelection(Root);
					ShowStackValueDetails(&Root->RuntimeValue);
					break;
				}
			}
		}
	}
	if (!SelectedStackValue)
	{
		ShowStackValueDetails(nullptr);
	}
}

void FRedUdonProgramEditor::OnDebugTargetSelected(
	TSharedPtr<FRedUdonEditorDebugTarget> Item,
	ESelectInfo::Type)
{
	URedUdonBehaviourComponent* PreviousComponent = SelectedDebugTarget
														? SelectedDebugTarget->Component.Get()
														: nullptr;
	URedUdonBehaviourComponent* NewComponent	  = Item ? Item->Component.Get() : nullptr;
	if (PreviousComponent && PreviousComponent != NewComponent)
	{
		PreviousComponent->StopDebugging();
	}
	SelectedDebugTarget = Item;
	RefreshDebugger();
	RefreshEventHistory();
}

void FRedUdonProgramEditor::RefreshDebugTargets()
{
	URedUdonBehaviourComponent* PreviouslySelected = SelectedDebugTarget
														 ? SelectedDebugTarget->Component.Get()
														 : nullptr;
	const bool					bPreviewSelected   = !SelectedDebugTarget || !SelectedDebugTarget->Component.IsValid();

	DebugTargets.Reset();
	TSharedPtr<FRedUdonEditorDebugTarget> Preview = MakeShared<FRedUdonEditorDebugTarget>();
	Preview->Label								  = TEXT("PIE auto-attach");
	DebugTargets.Add(Preview);
	SelectedDebugTarget = bPreviewSelected ? Preview : nullptr;

	for (TObjectIterator<URedUdonBehaviourComponent> It; It; ++It)
	{
		URedUdonBehaviourComponent* Component = *It;
		const UWorld*				World	  = Component->GetWorld();
		if (Component->IsTemplate() || Component->HasAnyFlags(RF_BeginDestroyed | RF_FinishDestroyed) || !Program->HasSameDebugIdentity(Component->Program) || !World || !World->IsGameWorld() || !Component->HasBegunPlay())
		{
			continue;
		}

		TSharedPtr<FRedUdonEditorDebugTarget> Target = MakeShared<FRedUdonEditorDebugTarget>();
		Target->Component							 = Component;
		Target->Label								 = Component->GetOwner()
														   ? FString::Printf(TEXT("%s / %s"), *Component->GetOwner()->GetActorLabel(), *Component->GetName())
														   : Component->GetPathName();
		DebugTargets.Add(Target);
		if (Component == PreviouslySelected)
		{
			SelectedDebugTarget = Target;
		}
	}

	if (!SelectedDebugTarget)
	{
		SelectedDebugTarget = Preview;
	}
	if (DebugTargetCombo)
	{
		DebugTargetCombo->RefreshOptions();
		DebugTargetCombo->SetSelectedItem(SelectedDebugTarget);
	}
}

void FRedUdonProgramEditor::OnInstructionDoubleClicked(TSharedPtr<FRedUdonEditorInstruction> Item)
{
	if (!Item)
		return;
	if (Breakpoints.Contains(Item->Address))
		Breakpoints.Remove(Item->Address);
	else
		Breakpoints.Add(Item->Address);
	ApplyBreakpointsToProgram();
	RefreshDebugger();
}

void FRedUdonProgramEditor::ApplyBreakpointsToProgram()
{
	if (Program.IsValid())
	{
		Program->SetDebugBreakpoints(Breakpoints);
		RefreshBreakpointRows();
	}
}

void FRedUdonProgramEditor::RefreshBreakpointRows()
{
	BreakpointRows.Reset();
	if (!Program.IsValid())
		return;

	TSet<int32> Addresses = Program->GetEditorDebugBreakpoints();
	Addresses.Append(Program->GetMCPDebugBreakpoints());
	TArray<int32> SortedAddresses = Addresses.Array();
	SortedAddresses.Sort();
	for (const int32 Address : SortedAddresses)
	{
		TSharedPtr<FRedUdonEditorBreakpoint> Row = MakeShared<FRedUdonEditorBreakpoint>();
		Row->Address							 = Address;
		Row->bEnabled							 = Program->IsDebugBreakpointEnabled(Address);
		Row->bEditor							 = Program->GetEditorDebugBreakpoints().Contains(Address);
		Row->bMCP								 = Program->GetMCPDebugBreakpoints().Contains(Address);
		if (const TSharedPtr<FRedUdonEditorInstruction>* Instruction = Instructions.FindByPredicate(
				[Address](const TSharedPtr<FRedUdonEditorInstruction>& Candidate)
				{
					return Candidate && Candidate->Address == Address;
				}))
		{
			Row->EntryPoint = (*Instruction)->EntryPointLabel;
		}
		BreakpointRows.Add(Row);
	}
	if (BreakpointList)
		BreakpointList->RequestListRefresh();
}

void FRedUdonProgramEditor::SetBreakpointEnabled(const ECheckBoxState State, TSharedPtr<FRedUdonEditorBreakpoint> Item)
{
	if (!Program.IsValid() || !Item)
		return;
	Program->SetDebugBreakpointEnabled(Item->Address, State == ECheckBoxState::Checked);
	RefreshBreakpointRows();
	RefreshDebugger();
}

void FRedUdonProgramEditor::RemoveBreakpoint(TSharedPtr<FRedUdonEditorBreakpoint> Item)
{
	if (!Program.IsValid() || !Item)
		return;
	TSet<int32> EditorBreakpoints = Program->GetEditorDebugBreakpoints();
	TSet<int32> MCPBreakpoints	  = Program->GetMCPDebugBreakpoints();
	EditorBreakpoints.Remove(Item->Address);
	MCPBreakpoints.Remove(Item->Address);
	Breakpoints = EditorBreakpoints;
	Program->SetDebugBreakpoints(EditorBreakpoints);
	Program->SetMCPDebugBreakpoints(MCPBreakpoints);
	RefreshBreakpointRows();
	RefreshDebugger();
}

void FRedUdonProgramEditor::SetAllBreakpointsEnabled(const bool bEnabled)
{
	if (!Program.IsValid())
		return;
	for (const TSharedPtr<FRedUdonEditorBreakpoint>& Row : BreakpointRows)
	{
		if (Row)
			Program->SetDebugBreakpointEnabled(Row->Address, bEnabled);
	}
	RefreshBreakpointRows();
	RefreshDebugger();
}

void FRedUdonProgramEditor::ClearMCPBreakpoints()
{
	if (!Program.IsValid())
		return;
	Program->SetMCPDebugBreakpoints({});
	RefreshBreakpointRows();
	RefreshDebugger();
}

void FRedUdonProgramEditor::ClearAllMCPBreakpointsGlobally()
{
	URedUdonProgram::ClearAllMCPDebugBreakpoints();
	RefreshAllOpenEditors();
}

void FRedUdonProgramEditor::ClearAllEditorBreakpointsGlobally()
{
	URedUdonProgram::ClearAllEditorDebugBreakpoints();
	RefreshAllOpenEditors();
}

void FRedUdonProgramEditor::ClearAllBreakpoints()
{
	if (!Program.IsValid())
		return;
	Breakpoints.Reset();
	Program->SetDebugBreakpoints({});
	Program->SetMCPDebugBreakpoints({});
	RefreshBreakpointRows();
	RefreshDebugger();
}

void FRedUdonProgramEditor::OpenBreakpointsTab()
{
	RefreshBreakpointRows();
	if (const TSharedPtr<FTabManager> EditorTabManager = GetTabManager())
	{
		EditorTabManager->TryInvokeTab(BreakpointsTabId);
	}
}

void FRedUdonProgramEditor::RefreshEventHistory()
{
	EventHistoryRows.Reset();
	URedUdonBehaviourComponent* Component = SelectedDebugTarget
												? SelectedDebugTarget->Component.Get()
												: nullptr;
	if (Component)
	{
		TArray<FRedUdonEventTraceEntry> Snapshot;
		Component->GetEventHistorySnapshot(Snapshot);
		for (const FRedUdonEventTraceEntry& Entry : Snapshot)
		{
			TSharedPtr<FRedUdonEditorEventRow> Row = MakeShared<FRedUdonEditorEventRow>();
			Row->Id								   = Entry.Id;
			Row->ParentId						   = Entry.ParentId;
			Row->SortTime						   = Entry.GetLastTimestamp();
			Row->DispatchAddress				   = Entry.DispatchAddress;
			Row->Time							   = FString::Printf(TEXT("%8.3f"), Row->SortTime);
			Row->State							   = FRedUdonProgramEditorPrivate::EventTraceStateName(Entry.State);
			Row->Event							   = Entry.EventName.ToString();
			Row->Source							   = FRedUdonProgramEditorPrivate::EventDispatchSourceName(Entry.Source);
			Row->Count							   = Entry.InvocationCount > 1
														 ? FString::Printf(TEXT("x%d"), Entry.InvocationCount)
														 : TEXT("1");
			Row->Dispatcher						   = Entry.DispatcherPath;
			if (Entry.DispatchAddress != INDEX_NONE)
			{
				Row->Dispatcher += FString::Printf(TEXT(" @ 0x%08X"), Entry.DispatchAddress);
			}
			Row->Detail = Entry.Detail;
			if (Entry.ParentId != 0)
			{
				if (!Row->Detail.IsEmpty())
					Row->Detail += TEXT(" | ");
				Row->Detail += FString::Printf(TEXT("parent #%llu"), Entry.ParentId);
			}
			if (Entry.State == ERedUdonEventTraceState::Delayed)
			{
				if (!Row->Detail.IsEmpty())
					Row->Detail += TEXT(" | ");
				Row->Detail += Entry.Source == ERedUdonEventDispatchSource::DelayedFrames
								   ? FString::Printf(TEXT("%d frame(s) remaining"), FMath::Max(0, Entry.RemainingFrames))
								   : FString::Printf(TEXT("%.3f s remaining"), FMath::Max(0.0f, Entry.RemainingSeconds));
			}
			EventHistoryRows.Add(Row);
		}
	}
	if (EventHistoryList)
	{
		EventHistoryList->RequestListRefresh();
	}
}

bool FRedUdonProgramEditor::TickEventHistory(float)
{
	RefreshEventHistory();
	return true;
}

void FRedUdonProgramEditor::ClearEventHistory()
{
	if (SelectedDebugTarget && SelectedDebugTarget->Component.IsValid())
	{
		SelectedDebugTarget->Component->ClearEventHistory();
	}
	RefreshEventHistory();
}

void FRedUdonProgramEditor::FocusInstruction(const int32 Address)
{
	InstructionSearchText = FText::GetEmpty();
	RefreshInstructionFilter();
	if (!InstructionList)
		return;
	for (const TSharedPtr<FRedUdonEditorInstruction>& Item : Instructions)
	{
		if (Item && Item->Address == Address)
		{
			InstructionList->SetSelection(Item);
			InstructionList->RequestScrollIntoView(Item);
			break;
		}
	}
}

void FRedUdonProgramEditor::HandleRuntimeReady(URedUdonBehaviourComponent* Component)
{
	if (!Component || !Program.IsValid() || !Program->HasSameDebugIdentity(Component->Program))
	{
		return;
	}

	RefreshDebugTargets();
	for (const TSharedPtr<FRedUdonEditorDebugTarget>& ExistingTarget : DebugTargets)
	{
		if (ExistingTarget && ExistingTarget->Component.Get() == Component)
		{
			SelectedDebugTarget = ExistingTarget;
			if (DebugTargetCombo)
			{
				DebugTargetCombo->SetSelectedItem(ExistingTarget);
			}
			RefreshDebugger();
			return;
		}
	}

	TSharedPtr<FRedUdonEditorDebugTarget> NewTarget = MakeShared<FRedUdonEditorDebugTarget>();
	NewTarget->Component							= Component;
	NewTarget->Label								= Component->GetOwner()
														  ? FString::Printf(TEXT("%s / %s"), *Component->GetOwner()->GetActorLabel(), *Component->GetName())
														  : Component->GetPathName();
	DebugTargets.Add(NewTarget);
	SelectedDebugTarget = NewTarget;
	if (DebugTargetCombo)
	{
		DebugTargetCombo->RefreshOptions();
		DebugTargetCombo->SetSelectedItem(NewTarget);
	}
	RefreshDebugger();
}

void FRedUdonProgramEditor::HandleRuntimeBreakpoint(URedUdonBehaviourComponent* Component, int32 Address)
{
	if (!Component || !Program.IsValid() || !Program->HasSameDebugIdentity(Component->Program))
	{
		return;
	}

	HandleRuntimeReady(Component);

	if (const TSharedPtr<FTabManager> EditorTabManager = GetTabManager())
	{
		if (const TSharedPtr<SDockTab> DisassemblyTab = EditorTabManager->TryInvokeTab(DisassemblyTabId))
		{
			EditorTabManager->DrawAttention(DisassemblyTab.ToSharedRef());
		}
		EditorTabManager->TryInvokeTab(DebuggerTabId);
	}
	FocusInstruction(Address);
	RefreshDebugger();
}

void FRedUdonProgramEditor::StartDebugging()
{
	if (!CanStartSimulation())
		return;
	if (Program.IsValid())
		DebugVM.InitializeDebug(Program.Get());
	if (SelectedEvent)
		DebugVM.StartEvent(FName(**SelectedEvent));
	RefreshDebugger();
}

bool FRedUdonProgramEditor::CanStartSimulation() const
{
	return Program.IsValid() && SelectedEvent.IsValid() && (!SelectedDebugTarget || !SelectedDebugTarget->Component.IsValid());
}

void FRedUdonProgramEditor::PauseDebugging()
{
	if (GEditor && SelectedDebugTarget && SelectedDebugTarget->Component.IsValid())
	{
		if (GEditor->SetPIEWorldsPaused(true))
		{
			GEditor->PlaySessionPaused();
		}
	}
	RefreshDebugger();
}

void FRedUdonProgramEditor::StepDebugging()
{
	if (SelectedDebugTarget && SelectedDebugTarget->Component.IsValid())
		SelectedDebugTarget->Component->DebugStep();
	else
		DebugVM.Step();
	RefreshDebugger();
}

void FRedUdonProgramEditor::ContinueDebugging()
{
	if (SelectedDebugTarget && SelectedDebugTarget->Component.IsValid())
	{
		const TSet<int32>&		 ActiveBreakpoints = Program.IsValid() ? Program->GetDebugBreakpoints() : Breakpoints;
		const ERedUdonStepResult Result			   = SelectedDebugTarget->Component->DebugContinue(ActiveBreakpoints);
		if ((Result == ERedUdonStepResult::Halted || Result == ERedUdonStepResult::Error) && GEditor)
		{
			if (GEditor->SetPIEWorldsPaused(false))
			{
				GEditor->PlaySessionResumed();
			}
		}
	}
	else
		DebugVM.Continue(Program.IsValid() ? Program->GetDebugBreakpoints() : Breakpoints);
	RefreshDebugger();
}

void FRedUdonProgramEditor::StopDebugging()
{
	if (SelectedDebugTarget && SelectedDebugTarget->Component.IsValid())
	{
		SelectedDebugTarget->Component->StopDebugging();
		if (GEditor)
		{
			if (GEditor->SetPIEWorldsPaused(false))
			{
				GEditor->PlaySessionResumed();
			}
		}
	}
	else
		DebugVM.Stop();
	RefreshDebugger();
}

void FRedUdonProgramEditor::RefreshDebugger()
{
	RefreshInstructionFilter();
	if (InstructionList)
	{
		InstructionList->RebuildList();
		const FRedUdonVM& ActiveVM = GetActiveVM();
		if (ActiveVM.IsRunning())
		{
			for (const auto& Item : Instructions)
				if (Item->Address == ActiveVM.GetInstructionPointer())
				{
					InstructionList->RequestScrollIntoView(Item);
					break;
				}
		}
	}
	RefreshHeapFilter();
	RefreshValueInspectors();
}

bool FRedUdonProgramEditor::CanControlDebugging() const
{
	return GetActiveVM().IsRunning();
}

bool FRedUdonProgramEditor::CanPauseDebugging() const
{
	return SelectedDebugTarget && SelectedDebugTarget->Component.IsValid();
}

FText FRedUdonProgramEditor::GetStatusText() const
{
	const FRedUdonVM& ActiveVM				= GetActiveVM();
	const int32		  ActiveBreakpointCount = Program.IsValid() ? Program->GetDebugBreakpoints().Num() : Breakpoints.Num();
	if (!ActiveVM.IsRunning() && ActiveBreakpointCount > 0 && (!SelectedDebugTarget || !SelectedDebugTarget->Component.IsValid()))
	{
		return FText::Format(
			LOCTEXT("PIEArmedStatus", "PIE armed with {0} breakpoint(s). Waiting for a runtime instance."),
			FText::AsNumber(ActiveBreakpointCount));
	}
	return FText::FromString(FString::Printf(TEXT("IP: %s\n%s"),
											 ActiveVM.GetInstructionPointer() == INDEX_NONE ? TEXT("-") : *FString::Printf(TEXT("0x%08X"), ActiveVM.GetInstructionPointer()),
											 *ActiveVM.GetStatus()));
}

FText FRedUdonProgramEditor::GetToolbarStatusText() const
{
	const FRedUdonVM& ActiveVM				= GetActiveVM();
	const int32		  ActiveBreakpointCount = Program.IsValid() ? Program->GetDebugBreakpoints().Num() : Breakpoints.Num();
	if (!ActiveVM.IsRunning() && ActiveBreakpointCount > 0 && (!SelectedDebugTarget || !SelectedDebugTarget->Component.IsValid()))
	{
		return FText::Format(
			LOCTEXT("PIEArmedToolbarStatus", "Armed: {0} | Waiting for PIE"),
			FText::AsNumber(ActiveBreakpointCount));
	}
	if (ActiveVM.GetInstructionPointer() == INDEX_NONE)
	{
		return FText::FromString(ActiveVM.GetStatus());
	}
	return FText::FromString(FString::Printf(TEXT("IP 0x%08X | %s"),
											 ActiveVM.GetInstructionPointer(),
											 *ActiveVM.GetStatus()));
}

FSlateColor FRedUdonProgramEditor::GetToolbarStatusColor() const
{
	const FRedUdonVM& ActiveVM = GetActiveVM();
	const FString	  Status   = ActiveVM.GetStatus();
	if (Status.Contains(TEXT("error"), ESearchCase::IgnoreCase) || Status.Contains(TEXT("invalid"), ESearchCase::IgnoreCase) || Status.Contains(TEXT("unknown"), ESearchCase::IgnoreCase))
	{
		return FLinearColor(1.0f, 0.22f, 0.16f);
	}
	if (ActiveVM.IsRunning())
	{
		return FLinearColor(1.0f, 0.68f, 0.16f);
	}
	const int32 ActiveBreakpointCount = Program.IsValid() ? Program->GetDebugBreakpoints().Num() : Breakpoints.Num();
	if (ActiveBreakpointCount > 0)
	{
		return FLinearColor(0.20f, 0.72f, 1.0f);
	}
	return FLinearColor(0.30f, 0.85f, 0.48f);
}

FText FRedUdonProgramEditor::GetStackText() const
{
	FString						 Result;
	const FRedUdonVM&			 ActiveVM	   = GetActiveVM();
	const TArray<uint32>&		 Stack		   = ActiveVM.GetStack();
	const TArray<FRedUdonValue>& Heap		   = ActiveVM.GetHeap();
	int32						 DisplayIndex  = 0;
	int32						 RenderedLines = 0;
	for (int32 Index = Stack.Num() - 1; Index >= 0;)
	{
		const uint32 Address	 = Stack[Index];
		int32		 RepeatCount = 1;
		while (Index - RepeatCount >= 0 && Stack[Index - RepeatCount] == Address)
		{
			++RepeatCount;
		}
		const TSharedPtr<FRedUdonEditorHeapRow>* Row = HeapRows.FindByPredicate(
			[Address](const TSharedPtr<FRedUdonEditorHeapRow>& Candidate)
			{
				return Candidate && Candidate->Address == static_cast<int32>(Address);
			});

		if (Row && Heap.IsValidIndex(static_cast<int32>(Address)))
		{
			const FString IndexText = RepeatCount > 1
										  ? FString::Printf(TEXT("[%02d..%02d] x%d"), DisplayIndex, DisplayIndex + RepeatCount - 1, RepeatCount)
										  : FString::Printf(TEXT("[%02d]"), DisplayIndex);
			Result += FString::Printf(TEXT("%-18s  0x%08X  ->  %s : %s = %s\n"),
									  *IndexText,
									  Address,
									  *(*Row)->Symbol.ToString(),
									  *(*Row)->Type.ToString(),
									  *FRedUdonProgramEditorPrivate::FormatUdonValue(Heap[Address]));
		}
		else
		{
			const FString IndexText = RepeatCount > 1
										  ? FString::Printf(TEXT("[%02d..%02d] x%d"), DisplayIndex, DisplayIndex + RepeatCount - 1, RepeatCount)
										  : FString::Printf(TEXT("[%02d]"), DisplayIndex);
			Result += FString::Printf(TEXT("%-18s  0x%08X  ->  <raw address>\n"), *IndexText, Address);
		}
		DisplayIndex += RepeatCount;
		Index -= RepeatCount;
		if (++RenderedLines >= 512 && Index >= 0)
		{
			Result += FString::Printf(TEXT("... %d additional stack entries omitted ...\n"), Index + 1);
			break;
		}
	}
	return FText::FromString(Result.IsEmpty() ? TEXT("<empty>") : Result);
}

FText FRedUdonProgramEditor::GetSelectedEventText() const
{
	return SelectedEvent ? FText::FromString(*SelectedEvent) : LOCTEXT("NoEvents", "No exported events");
}

FText FRedUdonProgramEditor::GetSelectedDebugTargetText() const
{
	return SelectedDebugTarget
			   ? FText::FromString(SelectedDebugTarget->Label)
			   : LOCTEXT("NoDebugTarget", "Asset preview / PIE auto-attach");
}

FText FRedUdonProgramEditor::GetInstructionFilterSummary() const
{
	return FText::Format(
		LOCTEXT("InstructionFilterSummary", "{0} / {1} instructions"),
		FText::AsNumber(FilteredInstructions.Num()),
		FText::AsNumber(Instructions.Num()));
}

FText FRedUdonProgramEditor::GetHeapFilterSummary() const
{
	return FText::Format(
		LOCTEXT("HeapFilterSummary", "{0} / {1} values"),
		FText::AsNumber(FilteredHeapRows.Num()),
		FText::AsNumber(HeapRows.Num()));
}

FString FRedUdonProgramEditor::GetHeapValue(const FRedUdonEditorHeapRow& Row) const
{
	const TArray<FRedUdonValue>& Heap = GetActiveVM().GetHeap();
	if (!Heap.IsValidIndex(Row.Address))
		return Row.InitialValue;
	return FRedUdonProgramEditorPrivate::FormatUdonValue(Heap[Row.Address]);
}

const FRedUdonVM& FRedUdonProgramEditor::GetActiveVM() const
{
	if (SelectedDebugTarget && SelectedDebugTarget->Component.IsValid())
	{
		return SelectedDebugTarget->Component->GetVM();
	}
	return DebugVM;
}

FName		 FRedUdonProgramEditor::GetToolkitFName() const { return TEXT("RedUdonProgramEditor"); }
FText		 FRedUdonProgramEditor::GetBaseToolkitName() const { return LOCTEXT("EditorName", "Udon Program Editor"); }
FText		 FRedUdonProgramEditor::GetToolkitName() const { return Program.IsValid() ? FText::FromString(Program->GetName()) : GetBaseToolkitName(); }
FString		 FRedUdonProgramEditor::GetWorldCentricTabPrefix() const { return TEXT("Udon Program"); }
FLinearColor FRedUdonProgramEditor::GetWorldCentricTabColorScale() const { return FLinearColor(0.35f, 0.7f, 1.0f); }

#undef LOCTEXT_NAMESPACE
