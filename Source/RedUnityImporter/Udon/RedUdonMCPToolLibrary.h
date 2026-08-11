#pragma once

#include "ModelContextProtocolToolLibrary.h"
#include "RedUdonMCPToolLibrary.generated.h"

class FJsonObject;
class URedUdonBehaviourComponent;
class UWorld;
struct FRedUdonValue;
enum class ERedUdonStepResult : uint8;

/** MCP tools for inspecting and controlling live Red Udon VM instances in the Unreal Editor. */
UCLASS()
class URedUdonMCPToolLibrary final : public UModelContextProtocolToolLibrary
{
	GENERATED_BODY()

public:
	/** Lists Udon components and returns stable object paths accepted by the other RedUdon MCP tools. */
	UFUNCTION(meta = (CPP_Default_NameFilter = "", CPP_Default_bGameWorldOnly = "true"))
	static FString RedUdonListInstances(const FString& NameFilter, bool bGameWorldOnly);

	/** Returns VM state, stack, breakpoints and filtered heap values for one Udon component. */
	UFUNCTION(meta = (CPP_Default_HeapFilter = "", CPP_Default_MaxHeapEntries = "200"))
	static FString RedUdonGetState(
		const FString& ComponentPath,
		const FString& HeapFilter,
		int32		   MaxHeapEntries);

	/** Returns native media-player proxies created by one Udon behaviour. */
	UFUNCTION()
	static FString RedUdonGetMediaPlayers(const FString& ComponentPath);

	/** Replaces the debug breakpoints using comma/space separated decimal or 0x-prefixed addresses. */
	UFUNCTION()
	static FString RedUdonSetBreakpoints(const FString& ComponentPath, const FString& Addresses);

	/** Starts an exported Udon event in manual debug mode and pauses PIE before its first instruction. */
	UFUNCTION()
	static FString RedUdonBeginEvent(const FString& ComponentPath, const FString& EventName);

	/** Executes one instruction on a component currently in Udon debug mode. */
	UFUNCTION()
	static FString RedUdonStep(const FString& ComponentPath);

	/** Continues a component until it halts, errors, or reaches one of its program breakpoints. */
	UFUNCTION()
	static FString RedUdonContinue(const FString& ComponentPath);

	/** Stops manual Udon debugging and resumes PIE. */
	UFUNCTION()
	static FString RedUdonStopDebugging(const FString& ComponentPath);

	/** Sends a custom event to an initialized runtime Udon component. */
	UFUNCTION()
	static FString RedUdonSendCustomEvent(const FString& ComponentPath, const FString& EventName);

	/** Starts Play In Editor using the active level-editor viewport. */
	UFUNCTION()
	static FString RedUdonStartPIE();

	/** Requests the active Play In Editor session to stop. */
	UFUNCTION()
	static FString RedUdonStopPIE();

	/** Pauses or resumes all active PIE worlds. */
	UFUNCTION()
	static FString RedUdonSetPIEPaused(bool bPaused);

private:
	static FString					   WorldTypeName(const UWorld* World);
	static FString					   JsonString(const TSharedRef<FJsonObject>& Object);
	static FString					   ErrorResult(const FString& Error);
	static FString					   StepResultName(ERedUdonStepResult Result);
	static const FRedUdonValue&		   ResolveValue(const FRedUdonValue& Value);
	static FString					   FormatValue(const FRedUdonValue& Value);
	static FString					   ValueTypeName(const FRedUdonValue& Value);
	static bool						   IsUsableComponent(const URedUdonBehaviourComponent* Component);
	static URedUdonBehaviourComponent* ResolveComponent(const FString& Query, FString& OutError);
	static TSharedRef<FJsonObject>	   ComponentState(URedUdonBehaviourComponent* Component, bool bIncludeHeap, const FString& HeapFilter, int32 MaxHeapEntries);
};
