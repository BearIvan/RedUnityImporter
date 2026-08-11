#include "RedUdonProgramDetails.h"

#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "Udon/RedUdonProgram.h"
#include "Styling/AppStyle.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"

#define LOCTEXT_NAMESPACE "RedUdonProgramDetails"

bool FRedUdonProgramDetails::OperandIsHeapAddress(ERedUdonOpcode Opcode)
{
	return Opcode == ERedUdonOpcode::Push || Opcode == ERedUdonOpcode::Extern || Opcode == ERedUdonOpcode::Annotation || Opcode == ERedUdonOpcode::JumpIndirect;
}

FString FRedUdonProgramDetails::OpcodeToString(ERedUdonOpcode Opcode)
{
	if (const UEnum* Enum = StaticEnum<ERedUdonOpcode>())
	{
		return Enum->GetNameStringByValue(static_cast<int64>(Opcode)).ToUpper();
	}
	return TEXT("UNKNOWN");
}

FLinearColor FRedUdonProgramDetails::OpcodeColor(ERedUdonOpcode Opcode)
{
	switch (Opcode)
	{
	case ERedUdonOpcode::Push:
	case ERedUdonOpcode::Pop:
	case ERedUdonOpcode::Copy:
		return FLinearColor(0.35f, 0.75f, 1.0f);
	case ERedUdonOpcode::JumpIfFalse:
	case ERedUdonOpcode::Jump:
	case ERedUdonOpcode::JumpIndirect:
		return FLinearColor(1.0f, 0.65f, 0.20f);
	case ERedUdonOpcode::Extern:
		return FLinearColor(0.45f, 1.0f, 0.55f);
	case ERedUdonOpcode::Annotation:
		return FLinearColor(0.85f, 0.55f, 1.0f);
	default:
		return FLinearColor(0.65f, 0.65f, 0.65f);
	}
}

TSharedRef<IDetailCustomization> FRedUdonProgramDetails::MakeInstance()
{
	return MakeShared<FRedUdonProgramDetails>();
}

void FRedUdonProgramDetails::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	Lines.Reset();

	TArray<TWeakObjectPtr<UObject>> Objects;
	DetailBuilder.GetObjectsBeingCustomized(Objects);
	const URedUdonProgram* Program = Objects.Num() == 1 ? Cast<URedUdonProgram>(Objects[0].Get()) : nullptr;
	if (!Program)
	{
		return;
	}

	DetailBuilder.HideProperty(GET_MEMBER_NAME_CHECKED(URedUdonProgram, Information));
	DetailBuilder.HideProperty(GET_MEMBER_NAME_CHECKED(URedUdonProgram, Instructions));

	IDetailCategoryBuilder& InformationCategory = DetailBuilder.EditCategory(
		TEXT("Udon|Information"),
		LOCTEXT("InformationCategory", "Information"),
		ECategoryPriority::Important);
	InformationCategory.AddCustomRow(LOCTEXT("ProgramInformationFilter", "Program Information"))
		.WholeRowContent()
			[SNew(SBox)
				 .Padding(6.0f)
					 [SNew(STextBlock)
						  .Text(FText::FromString(Program->Information))
						  .Font(FAppStyle::GetFontStyle(TEXT("MonoFont")))
						  .ColorAndOpacity(FLinearColor(0.50f, 0.85f, 1.0f))]];

	Lines.Reserve(Program->Instructions.Num());
	TMap<int32, FName>						 SymbolsByAddress;
	TMap<int32, const FRedUdonHeapVariable*> HeapByAddress;
	for (const TPair<FName, int32>& Symbol : Program->Symbols)
	{
		SymbolsByAddress.FindOrAdd(Symbol.Value, Symbol.Key);
	}
	for (const FRedUdonHeapVariable& Variable : Program->InitialHeap)
	{
		HeapByAddress.Add(Variable.Address, &Variable);
	}
	for (const FRedUdonInstruction& Instruction : Program->Instructions)
	{
		TSharedPtr<FRedUdonDisassemblyLine> Line = MakeShared<FRedUdonDisassemblyLine>();
		Line->Address							 = FString::Printf(TEXT("%08X"), Instruction.Address);
		Line->Opcode							 = OpcodeToString(Instruction.Opcode);
		Line->Operand							 = Instruction.bHasOperand ? Instruction.OperandHex : FString();
		if (Instruction.bHasOperand && OperandIsHeapAddress(Instruction.Opcode))
		{
			const uint32 Operand = FCString::Strtoui64(*Instruction.OperandHex, nullptr, 16);
			if (const FRedUdonHeapVariable* const* Variable = HeapByAddress.Find(static_cast<int32>(Operand)))
			{
				Line->Comment = FString::Printf(
					TEXT("; %s : %s = %s"),
					*(*Variable)->Symbol.ToString(),
					*(*Variable)->UdonType.ToString(),
					*(*Variable)->ValueText);
			}
			else if (const FName* SymbolName = SymbolsByAddress.Find(static_cast<int32>(Operand)))
			{
				Line->Comment = FString::Printf(TEXT("; %s"), *SymbolName->ToString());
			}
		}
		Line->OpcodeColor = OpcodeColor(Instruction.Opcode);
		Lines.Add(MoveTemp(Line));
	}

	IDetailCategoryBuilder& DisassemblyCategory = DetailBuilder.EditCategory(
		TEXT("Udon|Disassembly"),
		LOCTEXT("DisassemblyCategory", "Disassembly"),
		ECategoryPriority::Important);
	DisassemblyCategory.InitiallyCollapsed(false);
	DisassemblyCategory.AddCustomRow(LOCTEXT("DisassemblyFilter", "Udon Bytecode Opcodes"))
		.WholeRowContent()
			[SNew(SBox)
				 .MinDesiredWidth(520.0f)
				 .MinDesiredHeight(300.0f)
				 .MaxDesiredHeight(700.0f)
					 [SNew(SListView<TSharedPtr<FRedUdonDisassemblyLine>>)
						  .ListItemsSource(&Lines)
						  .SelectionMode(ESelectionMode::Multi)
						  .OnGenerateRow(this, &FRedUdonProgramDetails::GenerateInstructionRow)]];
}

TSharedRef<ITableRow> FRedUdonProgramDetails::GenerateInstructionRow(
	TSharedPtr<FRedUdonDisassemblyLine> Item,
	const TSharedRef<STableViewBase>&	OwnerTable) const
{
	const FSlateFontInfo MonoFont = FAppStyle::GetFontStyle(TEXT("MonoFont"));
	return SNew(STableRow<TSharedPtr<FRedUdonDisassemblyLine>>, OwnerTable)
		.Padding(FMargin(4.0f, 1.0f))
			[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 14.0f, 0.0f)[SNew(STextBlock).Text(FText::FromString(Item->Address)).Font(MonoFont).ColorAndOpacity(FLinearColor(0.45f, 0.50f, 0.58f))] + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 18.0f, 0.0f)[SNew(SBox).WidthOverride(140.0f)[SNew(STextBlock).Text(FText::FromString(Item->Opcode)).Font(MonoFont).ColorAndOpacity(Item->OpcodeColor)]] + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 18.0f, 0.0f)[SNew(STextBlock).Text(FText::FromString(Item->Operand)).Font(MonoFont).ColorAndOpacity(Item->Operand == TEXT("<truncated>") ? FLinearColor(1.0f, 0.25f, 0.20f) : FLinearColor(0.95f, 0.82f, 0.40f))] + SHorizontalBox::Slot().FillWidth(1.0f)[SNew(STextBlock).Text(FText::FromString(Item->Comment)).Font(MonoFont).ColorAndOpacity(FLinearColor(0.45f, 0.75f, 0.50f))]];
}

#undef LOCTEXT_NAMESPACE
