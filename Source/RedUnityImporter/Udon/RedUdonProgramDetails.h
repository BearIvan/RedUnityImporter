#pragma once

#include "IDetailCustomization.h"

class IDetailLayoutBuilder;
class STableViewBase;
enum class ERedUdonOpcode : uint8;

struct FRedUdonDisassemblyLine
{
	FString		 Address;
	FString		 Opcode;
	FString		 Operand;
	FString		 Comment;
	FLinearColor OpcodeColor = FLinearColor::White;
};

class FRedUdonProgramDetails final : public IDetailCustomization
{
public:
	static	TSharedRef<IDetailCustomization>	MakeInstance();

	virtual void								CustomizeDetails		(IDetailLayoutBuilder& DetailBuilder) override;

private:
	static	bool								OperandIsHeapAddress	(ERedUdonOpcode Opcode);
	static	FString								OpcodeToString			(ERedUdonOpcode Opcode);
	static	FLinearColor						OpcodeColor				(ERedUdonOpcode Opcode);

			TSharedRef<ITableRow>				GenerateInstructionRow(TSharedPtr<FRedUdonDisassemblyLine> Item, const TSharedRef<STableViewBase>&	OwnerTable) const;

	TArray<TSharedPtr<FRedUdonDisassemblyLine>> Lines;
};
