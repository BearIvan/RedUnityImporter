#pragma once

#include "CoreMinimal.h"
#include "RedUdonProgram.h"

class URedUdonBehaviourComponent;
class FProperty;

enum class ERedUdonStepResult : uint8
{
	Executed,
	Breakpoint,
	InstructionLimit,
	Extern,
	Halted,
	Error
};

struct FRedUdonExecutionState
{
	int32		   InstructionPointer	   = INDEX_NONE;
	int32		   BreakpointResumeAddress = INDEX_NONE;
	bool		   bRunning				   = false;
	double		   ExecutionStartTime	   = 0.0;
	FString		   Status;
};

class REDUNITYGAME_API FRedUdonVM
{
public:
			bool										Initialize						(URedUdonBehaviourComponent* InOwner, URedUdonProgram* InProgram, const TMap<FName, FRedUdonValue>& PublicVariableOverrides);
			bool										InitializeDebug					(URedUdonProgram* InProgram);

			bool										RunEvent						(FName EventName);
			bool										StartEvent						(FName EventName);
			bool										SetHeapValue					(FName Symbol, const FRedUdonValue& Value);
			const FRedUdonValue*						FindHeapValue					(FName Symbol) const;
			ERedUdonStepResult							Step							();
			ERedUdonStepResult							Continue						(const TSet<int32>& Breakpoints, int32 MaxInstructions = 100000);
			bool										TryPauseAtBreakpoint			(const TSet<int32>& Breakpoints);
			void										Stop							();
			void										Reset							();
			void										AddReferencedObjects			(FReferenceCollector& Collector);

			bool										IsInitialized					() const { return Program.IsValid(); }
			const TArray<FRedUdonValue>&				GetHeap							() const { return Heap; }
			const TArray<uint32>&						GetStack						() const { return Stack; }
			int32										GetInstructionPointer			() const { return InstructionPointer; }
			int32										GetExecutingInstructionAddress	() const { return ExecutingInstructionAddress; }
			bool										IsRunning						() const { return bRunning; }
			bool										IsHalted						() const { return bHalted; }
			const FString&								GetStatus						() const { return Status; }
			FRedUdonExecutionState						CaptureExecutionState			() const;
			void										RestoreExecutionState			(FRedUdonExecutionState&& State);
	static	URedUdonBehaviourComponent*					GetExecutingBehaviour			();
	static	bool										IsIntrinsicExtern				(FName ExternName);
	static	int32										GetIntrinsicExternParameterCount	(FName ExternName);
	static	int32										GetSDKSystemExternParameterCount	(FName ExternName);

#if WITH_DEV_AUTOMATION_TESTS
			void										SetExecutionStartTimeForAutomation(double Value) { ExecutionStartTime = Value; }
#endif

private:
	struct FScopedExecutionContext;

	static	constexpr	double							MaxExecutionTimeSeconds			= 10.0;

	static	URedUdonBehaviourComponent*&				ExecutingBehaviourStorage		();
	static	uint32										ReadBigEndianUInt32				(const uint8* Data);
	static	bool										IsReturnAddress					(uint32 Address);
	static	bool										TryGetNumericValue				(const FRedUdonValue& Value, long double& OutValue);
	static	bool										IsArray							(const FRedUdonValue& Value);
	static	const FRedUdonValue&						ResolveArray					(const FRedUdonValue& Value);
	static	FRedUdonValue&								ResolveArray					(FRedUdonValue& Value);
	static	FString										ValueToString					(const FRedUdonValue& Value);
	static	int32										GetArrayLength					(const FRedUdonValue& Value);
	static	bool										GetArrayElement					(const FRedUdonValue& Array, int32 Index, FRedUdonValue& OutValue);
	static	bool										SetArrayElement					(FRedUdonValue& Array, int32 Index, const FRedUdonValue& InValue);
	static	bool										AreValuesEqual					(const FRedUdonValue& A, const FRedUdonValue& B);
	static	bool										CopyValueToProperty				(const FRedUdonValue& Value, FProperty* Property, void* ValuePtr);
	static	bool										CopyPropertyToValue				(FProperty* Property, const void* ValuePtr, FRedUdonValue& Value);

			bool										InitializeHeap					(URedUdonProgram* InProgram, const TMap<FName, FRedUdonValue>& PublicVariableOverrides);
			void										ResolveObjectReference			(FRedUdonValue& Value) const;
			void										BindOwnerReferences				();
			ERedUdonStepResult							ExecuteExtern					(uint32 ExternNameAddress, int32 InstructionAddress);
			bool										CheckExecutionTimeLimit			();
			bool										CheckJumpTarget					(uint32 Address);
			ERedUdonStepResult							JumpTo							(uint32 Address);
			bool										IsValidHeapAddress				(uint32 Address) const;
			bool										IsHeapAddressInitialized		(uint32 Address) const;
			void										MarkHeapAddressInitialized		(uint32 Address);
			void										SetError						(const FString& Message);

			TWeakObjectPtr<URedUdonBehaviourComponent>	Owner;
			TWeakObjectPtr<URedUdonProgram>				Program;
			TArray<FRedUdonValue>						Heap;
			TBitArray<>									HeapInitialized;
			TArray<uint32>								Stack;
			int32										InstructionPointer			= INDEX_NONE;
			int32										ExecutingInstructionAddress	= INDEX_NONE;
			int32										BreakpointResumeAddress		= INDEX_NONE;
			bool										bRunning					= false;
			bool										bHalted					= false;
			double										ExecutionStartTime		= 0.0;
			FString										Status;
};
