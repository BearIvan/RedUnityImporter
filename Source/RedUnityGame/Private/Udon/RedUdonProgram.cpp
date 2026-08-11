#include "Udon/RedUdonProgram.h"
#include "Udon/RedUdonOdinProgramDecoder.h"
#include "Misc/Crc.h"

// Program assets may be duplicated for PIE. Their transient C++ members are not copied,
// so editor breakpoints are stored by the program's stable imported asset name instead.
TMap<uint64, URedUdonProgram::FDebugBreakpointState> URedUdonProgram::DebugBreakpointStates;
const TSet<int32>									 URedUdonProgram::EmptyDebugBreakpoints;

void URedUdonProgram::RebuildActiveBreakpoints(FDebugBreakpointState& State)
{
	State.Active = State.Editor;
	State.Active.Append(State.MCP);
	for (const int32 Address : State.Disabled)
	{
		State.Active.Remove(Address);
	}
	for (auto It = State.Disabled.CreateIterator(); It; ++It)
	{
		if (!State.Editor.Contains(*It) && !State.MCP.Contains(*It))
		{
			It.RemoveCurrent();
		}
	}
}

bool URedUdonProgram::OpcodeHasOperand(uint8 Opcode)
{
	switch (static_cast<ERedUdonOpcode>(Opcode))
	{
	case ERedUdonOpcode::Push:
	case ERedUdonOpcode::JumpIfFalse:
	case ERedUdonOpcode::Jump:
	case ERedUdonOpcode::Extern:
	case ERedUdonOpcode::Annotation:
	case ERedUdonOpcode::JumpIndirect:
		return true;
	default:
		return false;
	}
}

bool URedUdonProgram::IsKnownOpcode(uint8 Opcode)
{
	return Opcode == static_cast<uint8>(ERedUdonOpcode::Nop) || Opcode == static_cast<uint8>(ERedUdonOpcode::Push) || Opcode == static_cast<uint8>(ERedUdonOpcode::Pop) || Opcode == static_cast<uint8>(ERedUdonOpcode::JumpIfFalse) || Opcode == static_cast<uint8>(ERedUdonOpcode::Jump) || Opcode == static_cast<uint8>(ERedUdonOpcode::Extern) || Opcode == static_cast<uint8>(ERedUdonOpcode::Annotation) || Opcode == static_cast<uint8>(ERedUdonOpcode::JumpIndirect) || Opcode == static_cast<uint8>(ERedUdonOpcode::Copy);
}

uint32 URedUdonProgram::ReadBigEndianUInt32(const uint8* Data)
{
	return static_cast<uint32>(Data[0]) << 24 | static_cast<uint32>(Data[1]) << 16 | static_cast<uint32>(Data[2]) << 8 | static_cast<uint32>(Data[3]);
}

bool URedUdonProgram::ValidateByteCode(const uint8* Data, int32 Size)
{
	// An explicitly serialized zero-length instruction stream is a valid no-op
	// Udon program. TArray::GetData() may be null for that representation.
	if (Size < 0 || Size % sizeof(uint32) != 0 || (Size > 0 && !Data))
	{
		return false;
	}

	int32 Offset = 0;
	while (Offset < Size)
	{
		const uint32 Opcode = ReadBigEndianUInt32(Data + Offset);
		Offset += sizeof(uint32);
		if (Opcode > MAX_uint8 || !IsKnownOpcode(static_cast<uint8>(Opcode)))
		{
			return false;
		}

		if (OpcodeHasOperand(static_cast<uint8>(Opcode)))
		{
			if (Offset + sizeof(uint32) > Size)
			{
				return false;
			}
			Offset += sizeof(uint32);
		}
	}
	return Offset == Size;
}

void URedUdonProgram::SetDebugBreakpoints(const TSet<int32>& InBreakpoints)
{
	FDebugBreakpointState& State = DebugBreakpointStates.FindOrAdd(GetDebugIdentity());
	State.Editor				 = InBreakpoints;
	RebuildActiveBreakpoints(State);
}

void URedUdonProgram::SetMCPDebugBreakpoints(const TSet<int32>& InBreakpoints)
{
	FDebugBreakpointState& State = DebugBreakpointStates.FindOrAdd(GetDebugIdentity());
	State.MCP					 = InBreakpoints;
	RebuildActiveBreakpoints(State);
}

const TSet<int32>& URedUdonProgram::GetDebugBreakpoints() const
{
	if (const FDebugBreakpointState* State = DebugBreakpointStates.Find(GetDebugIdentity()))
	{
		return State->Active;
	}
	return EmptyDebugBreakpoints;
}

const TSet<int32>& URedUdonProgram::GetEditorDebugBreakpoints() const
{
	if (const FDebugBreakpointState* State = DebugBreakpointStates.Find(GetDebugIdentity()))
		return State->Editor;
	return EmptyDebugBreakpoints;
}

const TSet<int32>& URedUdonProgram::GetMCPDebugBreakpoints() const
{
	if (const FDebugBreakpointState* State = DebugBreakpointStates.Find(GetDebugIdentity()))
		return State->MCP;
	return EmptyDebugBreakpoints;
}

bool URedUdonProgram::IsDebugBreakpointEnabled(const int32 Address) const
{
	const FDebugBreakpointState* State = DebugBreakpointStates.Find(GetDebugIdentity());
	return !State || !State->Disabled.Contains(Address);
}

void URedUdonProgram::SetDebugBreakpointEnabled(const int32 Address, const bool bEnabled)
{
	FDebugBreakpointState& State = DebugBreakpointStates.FindOrAdd(GetDebugIdentity());
	if (bEnabled)
		State.Disabled.Remove(Address);
	else
		State.Disabled.Add(Address);
	RebuildActiveBreakpoints(State);
}

void URedUdonProgram::ClearAllEditorDebugBreakpoints()
{
	for (TPair<uint64, FDebugBreakpointState>& Pair : DebugBreakpointStates)
	{
		Pair.Value.Editor.Reset();
		RebuildActiveBreakpoints(Pair.Value);
	}
}

void URedUdonProgram::ClearAllMCPDebugBreakpoints()
{
	for (TPair<uint64, FDebugBreakpointState>& Pair : DebugBreakpointStates)
	{
		Pair.Value.MCP.Reset();
		RebuildActiveBreakpoints(Pair.Value);
	}
}

uint64 URedUdonProgram::GetDebugIdentity() const
{
	const TArray<uint8>& IdentityData = ByteCode.IsEmpty() ? SerializedProgramData : ByteCode;
	if (!IdentityData.IsEmpty())
	{
		return static_cast<uint64>(IdentityData.Num()) << 32 | FCrc::MemCrc32(IdentityData.GetData(), IdentityData.Num());
	}
	return static_cast<uint64>(GetTypeHash(GetFName()));
}

bool URedUdonProgram::HasSameDebugIdentity(const URedUdonProgram* Other) const
{
	return Other && GetDebugIdentity() == Other->GetDebugIdentity();
}

bool URedUdonProgram::DecodeSerializedProgram()
{
	ByteCode.Reset();
	Instructions.Reset();
	Symbols.Reset();
	ExportedEvents.Reset();
	ExternNames.Reset();
	InitialHeap.Reset();
	Information.Reset();
	FRedUdonOdinProgramDecoder Decoder;
	FString DecoderError;
	if (!Decoder.Decode(
		SerializedProgramData,
		SerializedUnityObjects,
		this,
		ByteCode,
		Symbols,
		ExportedEvents,
		InitialHeap,
		DecoderError))
	{
		Information = MoveTemp(DecoderError);
		return false;
	}
	if (!ValidateByteCode(ByteCode.GetData(), ByteCode.Num()))
	{
		Information = TEXT("Odin ByteCode field does not contain valid Udon bytecode.");
		return false;
	}

	for (int32 Address = 0; Address < ByteCode.Num();)
	{
		FRedUdonInstruction& Instruction = Instructions.AddDefaulted_GetRef();
		Instruction.Address				 = Address;
		Instruction.Opcode				 = static_cast<ERedUdonOpcode>(ReadBigEndianUInt32(ByteCode.GetData() + Address));
		Address += sizeof(uint32);
		Instruction.bHasOperand = OpcodeHasOperand(static_cast<uint8>(Instruction.Opcode));
		if (Instruction.bHasOperand)
		{
			const uint32 Operand   = ReadBigEndianUInt32(ByteCode.GetData() + Address);
			Instruction.OperandHex = FString::Printf(TEXT("0x%08X"), Operand);
			if (Instruction.Opcode == ERedUdonOpcode::Extern && Operand <= static_cast<uint32>(MAX_int32))
			{
				for (const FRedUdonHeapVariable& Variable : InitialHeap)
				{
					if (Variable.Address == static_cast<int32>(Operand) && Variable.InitialValue.Type == ERedUdonValueType::String && !Variable.InitialValue.String.IsEmpty())
					{
						ExternNames.AddUnique(FName(Variable.InitialValue.String));
						break;
					}
				}
			}
			Address += sizeof(uint32);
		}
	}
	ExternNames.Sort(FNameLexicalLess());

	Information = FString::Printf(
		TEXT("Serialized payload: %d bytes\nBytecode: %d bytes\nInstructions: %d\nHeap values: %d\nSymbols: %d\nEntry points: %d\nExterns: %d"),
		SerializedProgramData.Num(),
		ByteCode.Num(),
		Instructions.Num(),
		InitialHeap.Num(),
		Symbols.Num(),
		ExportedEvents.Num(),
		ExternNames.Num());
	return true;
}
