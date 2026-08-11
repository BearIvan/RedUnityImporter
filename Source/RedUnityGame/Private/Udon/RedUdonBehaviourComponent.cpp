#include "Udon/RedUdonBehaviourComponent.h"

#include "RedUnityGame.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Udon/RedUdonPlayerApi.h"
#include "Udon/RedUdonVideoPlayer.h"

const FName			  URedUdonBehaviourComponent::NAME_UdonOnEnable			  = TEXT("_onEnable");
const FName			  URedUdonBehaviourComponent::NAME_UdonStart			  = TEXT("_start");
const FName			  URedUdonBehaviourComponent::NAME_UdonUpdate			  = TEXT("_update");
const FName			  URedUdonBehaviourComponent::NAME_UdonLateUpdate		  = TEXT("_lateUpdate");
const FName			  URedUdonBehaviourComponent::NAME_UdonFixedUpdate		  = TEXT("_fixedUpdate");
const FName			  URedUdonBehaviourComponent::NAME_UdonOnDisable		  = TEXT("_onDisable");
const FName			  URedUdonBehaviourComponent::NAME_UdonInteract			  = TEXT("_interact");
const FName			  URedUdonBehaviourComponent::NAME_UdonTriggerEnter		  = TEXT("_onTriggerEnter");
const FName			  URedUdonBehaviourComponent::NAME_UdonTriggerExit		  = TEXT("_onTriggerExit");
const FName			  URedUdonBehaviourComponent::NAME_UdonPlayerTriggerEnter = TEXT("_onPlayerTriggerEnter");
const FName			  URedUdonBehaviourComponent::NAME_UdonPlayerTriggerExit  = TEXT("_onPlayerTriggerExit");
const FName			  URedUdonBehaviourComponent::NAME_UdonPlayerJoined		  = TEXT("_onPlayerJoined");
const FName			  URedUdonBehaviourComponent::NAME_UdonPlayerLeft		  = TEXT("_onPlayerLeft");
FRedUdonBreakpointHit URedUdonBehaviourComponent::BreakpointHit;
FRedUdonRuntimeReady  URedUdonBehaviourComponent::RuntimeReady;
FRedUdonEventStarted  URedUdonBehaviourComponent::EventStarted;
FRedUdonEventFinished URedUdonBehaviourComponent::EventFinished;
FRedUdonRuntimeError  URedUdonBehaviourComponent::RuntimeError;

struct URedUdonBehaviourComponent::FScopedExecutingUdonComponent
{
	explicit FScopedExecutingUdonComponent(URedUdonBehaviourComponent* Component)
		: Previous(ExecutingUdonComponentStorage())
	{
		ExecutingUdonComponentStorage() = Component;
	}
	~FScopedExecutingUdonComponent()
	{
		ExecutingUdonComponentStorage() = Previous;
	}
	URedUdonBehaviourComponent* Previous;
};

URedUdonBehaviourComponent*& URedUdonBehaviourComponent::ExecutingUdonComponentStorage()
{
	static thread_local URedUdonBehaviourComponent* ExecutingUdonComponent = nullptr;
	return ExecutingUdonComponent;
}

FRedUdonBreakpointHit& URedUdonBehaviourComponent::OnBreakpointHit()
{
	return BreakpointHit;
}

FRedUdonRuntimeReady& URedUdonBehaviourComponent::OnRuntimeReady()
{
	return RuntimeReady;
}

FRedUdonEventStarted& URedUdonBehaviourComponent::OnEventStarted()
{
	return EventStarted;
}

FRedUdonEventFinished& URedUdonBehaviourComponent::OnEventFinished()
{
	return EventFinished;
}

FRedUdonRuntimeError& URedUdonBehaviourComponent::OnRuntimeError()
{
	return RuntimeError;
}

URedUdonBehaviourComponent::URedUdonBehaviourComponent()
{
	bAutoActivate							   = true;
	PrimaryComponentTick.bCanEverTick		   = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void URedUdonBehaviourComponent::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
	URedUdonBehaviourComponent* Component = CastChecked<URedUdonBehaviourComponent>(InThis);
	Component->VM.AddReferencedObjects(Collector);
	Super::AddReferencedObjects(InThis, Collector);
}

void URedUdonBehaviourComponent::BeginPlay()
{
	Super::BeginPlay();
	ClearEventHistory();
	bHasRuntimeError = false;

	if (!VM.Initialize(this, Program, PublicVariables))
	{
		return;
	}
	RuntimeReady.Broadcast(this);

	if (AActor* OwnerActor = GetOwner())
	{
		OwnerActor->OnActorBeginOverlap.AddUniqueDynamic(this, &URedUdonBehaviourComponent::HandleActorBeginOverlap);
		OwnerActor->OnActorEndOverlap.AddUniqueDynamic(this, &URedUdonBehaviourComponent::HandleActorEndOverlap);
	}
	if (IsActive())
	{
		// Udon initializes every behaviour before dispatching Start. Deferring the
		// event phase until the first tick lets cross-behaviour references receive
		// SetProgramVariable calls regardless of actor BeginPlay order.
		bStartPending = true;
	}

	UpdateTickState();
}

void URedUdonBehaviourComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bUdonStarted && IsActive() && VM.IsInitialized())
	{
		RunEventTracked(NAME_UdonOnDisable, ERedUdonEventDispatchSource::Lifecycle);
	}
	if (AActor* OwnerActor = GetOwner())
	{
		OwnerActor->OnActorBeginOverlap.RemoveDynamic(this, &URedUdonBehaviourComponent::HandleActorBeginOverlap);
		OwnerActor->OnActorEndOverlap.RemoveDynamic(this, &URedUdonBehaviourComponent::HandleActorEndOverlap);
	}

	VM.Reset();
	for (FRedUdonEventTraceEntry& Entry : EventHistory)
	{
		if (Entry.State == ERedUdonEventTraceState::Queued || Entry.State == ERedUdonEventTraceState::Delayed || Entry.State == ERedUdonEventTraceState::Running || Entry.State == ERedUdonEventTraceState::Breakpoint)
		{
			Entry.State		 = ERedUdonEventTraceState::Cancelled;
			Entry.FinishedAt = GetEventTraceTime();
			Entry.Detail	 = TEXT("Component ended play");
		}
	}
	EventQueue.Reset();
	DelayedEvents.Reset();
	ActiveTraceStack.Reset();
	ActiveDebugTraceId	   = 0;
	ActiveDebugEventName   = NAME_None;
	bUdonStarted		   = false;
	bStartPending		   = false;
	bDebugging			   = false;
	bExecutingEvent		   = false;
	FixedUpdateAccumulator = 0.0f;
	VideoPlayers.Reset();
	Super::EndPlay(EndPlayReason);
}

URedUdonVideoPlayer* URedUdonBehaviourComponent::GetOrCreateVideoPlayer(UObject* SourceObject)
{
	if (URedUdonVideoPlayer* VideoPlayer = Cast<URedUdonVideoPlayer>(SourceObject))
		return VideoPlayer;
	UObject*						 Key		 = SourceObject ? SourceObject : this;
	TObjectPtr<URedUdonVideoPlayer>& VideoPlayer = VideoPlayers.FindOrAdd(Key);
	if (!VideoPlayer)
	{
		VideoPlayer = NewObject<URedUdonVideoPlayer>(this);
		VideoPlayer->Initialize(this);
		if (MediaBackendFactory)
		{
			VideoPlayer->SetMediaBackend(MediaBackendFactory(VideoPlayer));
		}
	}
	return VideoPlayer;
}

void URedUdonBehaviourComponent::SetMediaBackendFactory(
	TFunction<TSharedPtr<IRedUdonMediaBackend>(URedUdonVideoPlayer*)> InFactory)
{
	MediaBackendFactory = MoveTemp(InFactory);
	if (!MediaBackendFactory)
	{
		return;
	}
	for (TPair<TObjectPtr<UObject>, TObjectPtr<URedUdonVideoPlayer>>& Pair : VideoPlayers)
	{
		if (Pair.Value)
		{
			Pair.Value->SetMediaBackend(MediaBackendFactory(Pair.Value));
		}
	}
}

void URedUdonBehaviourComponent::TickComponent(
	float						 DeltaTime,
	ELevelTick					 TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TickUdon(DeltaTime);
}

void URedUdonBehaviourComponent::TickUdon(const float DeltaTime)
{
	FRedUdonValue DeltaTimeValue;
	DeltaTimeValue.Type	 = ERedUdonValueType::Float;
	DeltaTimeValue.Float = DeltaTime;
	VM.SetHeapValue(TEXT("_deltaTime"), DeltaTimeValue);

	TArray<FName>  ReadyEvents;
	TArray<uint64> ReadyTraceIds;
	for (int32 Index = DelayedEvents.Num() - 1; Index >= 0; --Index)
	{
		FPendingUdonEvent& Pending = DelayedEvents[Index];
		if (Pending.bUseFrames)
		{
			--Pending.RemainingFrames;
		}
		else
		{
			Pending.RemainingSeconds -= DeltaTime;
		}
		if (FRedUdonEventTraceEntry* Trace = FindEventTrace(Pending.TraceId))
		{
			Trace->RemainingFrames	= Pending.RemainingFrames;
			Trace->RemainingSeconds = Pending.RemainingSeconds;
		}
		if ((Pending.bUseFrames && Pending.RemainingFrames <= 0) || (!Pending.bUseFrames && Pending.RemainingSeconds <= 0.0f))
		{
			ReadyEvents.Insert(Pending.Name, 0);
			// Preserve the diagnostic record while moving from Delayed to Running.
			if (FRedUdonEventTraceEntry* Trace = FindEventTrace(Pending.TraceId))
			{
				Trace->RemainingFrames	= 0;
				Trace->RemainingSeconds = 0.0f;
			}
			ReadyTraceIds.Insert(Pending.TraceId, 0);
			DelayedEvents.RemoveAt(Index, 1, EAllowShrinking::No);
		}
	}
	for (int32 ReadyIndex = 0; ReadyIndex < ReadyEvents.Num(); ++ReadyIndex)
	{
		RunEventTracked(ReadyEvents[ReadyIndex], ERedUdonEventDispatchSource::Direct, ReadyTraceIds[ReadyIndex]);
	}

	// A delayed event requested by _onEnable/_start must not consume its first
	// frame during the same TickComponent call. Processing the previous frame's
	// queue before StartUdon matches Udon's SendCustomEventDelayedFrames(1)
	// contract and gives every behaviour in the world a chance to run _start
	// before any one-frame post-initialization callback is dispatched.
	if (bStartPending && IsActive())
	{
		StartUdon();
	}
	if (Program && Program->HasEvent(NAME_UdonFixedUpdate))
	{
		const float Interval = FMath::Max(0.001f, FixedUpdateInterval);
		FixedUpdateAccumulator += DeltaTime;
		int32 FixedSteps = 0;
		while (FixedUpdateAccumulator >= Interval && FixedSteps < 8)
		{
			FixedUpdateAccumulator -= Interval;
			RunEventTracked(NAME_UdonFixedUpdate, ERedUdonEventDispatchSource::Tick);
			++FixedSteps;
		}
		if (FixedSteps == 8)
		{
			FixedUpdateAccumulator = FMath::Fmod(FixedUpdateAccumulator, Interval);
		}
	}
	RunEventTracked(NAME_UdonUpdate, ERedUdonEventDispatchSource::Tick);
	RunEventTracked(NAME_UdonLateUpdate, ERedUdonEventDispatchSource::Tick);
	UpdateTickState();
}

void URedUdonBehaviourComponent::Activate(bool bReset)
{
	const bool bWasActive = IsActive();
	Super::Activate(bReset);

	if (!bWasActive)
	{
		if (bUdonStarted)
			RunEventTracked(NAME_UdonOnEnable, ERedUdonEventDispatchSource::Lifecycle);
		else if (VM.IsInitialized())
			bStartPending = true;
	}
	UpdateTickState();
}

void URedUdonBehaviourComponent::StartUdon()
{
	if (bUdonStarted || !VM.IsInitialized())
		return;
	bStartPending = false;
	RunEventTracked(NAME_UdonOnEnable, ERedUdonEventDispatchSource::Lifecycle);
	RunEventTracked(NAME_UdonStart, ERedUdonEventDispatchSource::Lifecycle);
	bUdonStarted = true;
	if (Program && Program->HasEvent(NAME_UdonPlayerJoined) && GetWorld())
	{
		if (APlayerController* Controller = GetWorld()->GetFirstPlayerController())
		{
			URedUdonPlayerApi* Player = NewObject<URedUdonPlayerApi>(this);
			Player->Initialize(Controller);
			NotifyPlayerJoined(Player);
		}
	}
}

void URedUdonBehaviourComponent::Deactivate()
{
	const bool bWasActive = IsActive();
	Super::Deactivate();

	if (bWasActive && bUdonStarted)
	{
		RunEventTracked(NAME_UdonOnDisable, ERedUdonEventDispatchSource::Lifecycle);
	}
	UpdateTickState();
}

bool URedUdonBehaviourComponent::RunEvent(FName EventName)
{
	return RunEventTracked(EventName, ERedUdonEventDispatchSource::Direct);
}

bool URedUdonBehaviourComponent::RunEventTracked(
	FName						EventName,
	ERedUdonEventDispatchSource Source,
	uint64						ExistingTraceId)
{
	if (bHasRuntimeError || VM.IsHalted())
	{
		return false;
	}
	const FString EventString	   = EventName.ToString();
	const bool	  bHasAliasedEvent = EventString.StartsWith(TEXT("__")) && Program && Program->HasEvent(FName(EventString.RightChop(1)));
	if (!Program || (!Program->HasEvent(EventName) && !bHasAliasedEvent))
	{
		return false;
	}

	if (ExecutingUdonComponentStorage())
	{
		Source = ERedUdonEventDispatchSource::Nested;
	}
	uint64 TraceId = ExistingTraceId;
	if (TraceId == 0)
	{
		TraceId = AddEventTrace(
			EventName,
			Source,
			bDebugging ? ERedUdonEventTraceState::Queued : ERedUdonEventTraceState::Running);
	}

	if (bDebugging)
	{
		if (FRedUdonEventTraceEntry* Trace = FindEventTrace(TraceId))
		{
			Trace->State  = ERedUdonEventTraceState::Queued;
			Trace->Detail = TEXT("Waiting for the paused VM");
		}
		EventQueue.Add({EventName, TraceId});
		return true;
	}
	if (bExecutingEvent)
	{
		// SendCustomEvent is synchronous in Udon. Generated UdonSharp code can
		// call A -> B -> A and read a return value written into A's heap before B
		// continues. Preserve only the execution frame; the shared heap must keep
		// all writes made by the nested event.
		FRedUdonExecutionState OuterState = VM.CaptureExecutionState();
		bExecutingEvent					  = false;
		const bool bResult				  = ExecuteEvent(EventName, TraceId);
		VM.RestoreExecutionState(MoveTemp(OuterState));
		bExecutingEvent = true;
		return bResult;
	}

	const bool bResult = ExecuteEvent(EventName, TraceId);
	DrainEventQueue();
	return bResult;
}

double URedUdonBehaviourComponent::GetEventTraceTime() const
{
	return GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : FPlatformTime::Seconds();
}

uint64 URedUdonBehaviourComponent::AddEventTrace(
	const FName						  EventName,
	const ERedUdonEventDispatchSource Source,
	const ERedUdonEventTraceState	  State)
{
	FRedUdonEventTraceEntry& Entry = EventHistory.AddDefaulted_GetRef();
	Entry.Id					   = NextEventTraceId++;
	Entry.EventName				   = EventName;
	Entry.Source				   = Source;
	Entry.State					   = State;
	Entry.QueuedAt				   = GetEventTraceTime();
	if (State == ERedUdonEventTraceState::Running)
	{
		Entry.StartedAt = Entry.QueuedAt;
	}

	if (URedUdonBehaviourComponent* ExecutingComponent = ExecutingUdonComponentStorage())
	{
		Entry.DispatcherPath  = ExecutingComponent->GetPathName();
		Entry.DispatchAddress = ExecutingComponent->VM.GetExecutingInstructionAddress();
		if (!ExecutingComponent->ActiveTraceStack.IsEmpty())
		{
			Entry.ParentId = ExecutingComponent->ActiveTraceStack.Last();
		}
	}
	else
	{
		Entry.DispatcherPath = GetPathName();
	}
	TrimEventHistory();
	return NextEventTraceId - 1;
}

FRedUdonEventTraceEntry* URedUdonBehaviourComponent::FindEventTrace(const uint64 TraceId)
{
	return TraceId == 0 ? nullptr : EventHistory.FindByPredicate([TraceId](const FRedUdonEventTraceEntry& Entry)
																 { return Entry.Id == TraceId; });
}

void URedUdonBehaviourComponent::FinishEventTrace(
	const uint64			 TraceId,
	const ERedUdonStepResult Result,
	const FString&			 Detail)
{
	FRedUdonEventTraceEntry* Entry = FindEventTrace(TraceId);
	if (!Entry)
		return;

	Entry->Detail = Detail;
	if (Result == ERedUdonStepResult::Breakpoint)
	{
		Entry->State  = ERedUdonEventTraceState::Breakpoint;
		Entry->Detail = Entry->Detail.IsEmpty()
							? FString::Printf(TEXT("Paused at 0x%08X"), VM.GetInstructionPointer())
							: Entry->Detail;
		return;
	}
	if (Result != ERedUdonStepResult::Halted)
	{
		Entry->State	  = ERedUdonEventTraceState::Error;
		Entry->FinishedAt = GetEventTraceTime();
		return;
	}

	Entry->State	  = ERedUdonEventTraceState::Completed;
	Entry->FinishedAt = GetEventTraceTime();
	if (Entry->Source == ERedUdonEventDispatchSource::Tick)
	{
		const uint64 CompletedId = Entry->Id;
		for (int32 Index = EventHistory.Num() - 1; Index >= 0; --Index)
		{
			FRedUdonEventTraceEntry& Previous = EventHistory[Index];
			if (Previous.Id != CompletedId && Previous.EventName == Entry->EventName && Previous.Source == ERedUdonEventDispatchSource::Tick && Previous.State == ERedUdonEventTraceState::Completed)
			{
				Previous.InvocationCount += Entry->InvocationCount;
				Previous.FinishedAt = Entry->FinishedAt;
				Previous.Detail		= FString::Printf(TEXT("Aggregated %d tick calls"), Previous.InvocationCount);
				EventHistory.RemoveAll([CompletedId](const FRedUdonEventTraceEntry& Candidate)
									   { return Candidate.Id == CompletedId; });
				break;
			}
		}
	}
	TrimEventHistory();
}

void URedUdonBehaviourComponent::TrimEventHistory()
{
	constexpr int32 MaxHistoryEntries = 512;
	while (EventHistory.Num() > MaxHistoryEntries)
	{
		const int32 RemovableIndex = EventHistory.IndexOfByPredicate([](const FRedUdonEventTraceEntry& Entry)
																	 { return Entry.State == ERedUdonEventTraceState::Completed || Entry.State == ERedUdonEventTraceState::Error || Entry.State == ERedUdonEventTraceState::Cancelled; });
		if (RemovableIndex == INDEX_NONE)
			break;
		EventHistory.RemoveAt(RemovableIndex, 1, EAllowShrinking::No);
	}
}

void URedUdonBehaviourComponent::GetEventHistorySnapshot(TArray<FRedUdonEventTraceEntry>& OutHistory) const
{
	OutHistory = EventHistory;
	OutHistory.Sort([](const FRedUdonEventTraceEntry& A, const FRedUdonEventTraceEntry& B)
					{ return A.GetLastTimestamp() > B.GetLastTimestamp(); });
}

void URedUdonBehaviourComponent::ClearEventHistory()
{
	const bool	bPreserveActiveDebugEvent = bDebugging && ActiveDebugTraceId != 0 && !ActiveDebugEventName.IsNone();
	const FName PreservedDebugEventName	  = ActiveDebugEventName;
	EventHistory.Reset();
	NextEventTraceId = 1;
	ActiveTraceStack.Reset();
	ActiveDebugTraceId	 = 0;
	ActiveDebugEventName = NAME_None;
	if (bPreserveActiveDebugEvent)
	{
		ActiveDebugTraceId = AddEventTrace(
			PreservedDebugEventName,
			ERedUdonEventDispatchSource::Direct,
			ERedUdonEventTraceState::Breakpoint);
		ActiveDebugEventName = PreservedDebugEventName;
		if (FRedUdonEventTraceEntry* Trace = FindEventTrace(ActiveDebugTraceId))
		{
			Trace->StartedAt = Trace->QueuedAt;
			Trace->Detail	 = FString::Printf(TEXT("Paused at 0x%08X"), VM.GetInstructionPointer());
		}
	}
	for (FPendingUdonEvent& Pending : DelayedEvents)
	{
		Pending.TraceId = AddEventTrace(
			Pending.Name,
			Pending.bUseFrames
				? ERedUdonEventDispatchSource::DelayedFrames
				: ERedUdonEventDispatchSource::DelayedSeconds,
			ERedUdonEventTraceState::Delayed);
		if (FRedUdonEventTraceEntry* Trace = FindEventTrace(Pending.TraceId))
		{
			Trace->RemainingFrames	= Pending.RemainingFrames;
			Trace->RemainingSeconds = Pending.RemainingSeconds;
		}
	}
	for (FQueuedUdonEvent& Pending : EventQueue)
	{
		Pending.TraceId = AddEventTrace(
			Pending.Name,
			ERedUdonEventDispatchSource::Queued,
			ERedUdonEventTraceState::Queued);
	}
}

bool URedUdonBehaviourComponent::GetProgramVariable(FName VariableName, FRedUdonValue& OutValue) const
{
	if (const FRedUdonValue* Value = VM.FindHeapValue(VariableName))
	{
		OutValue = *Value;
		while (OutValue.SharedArray)
		{
			URedUdonBoxedValue* SharedArray = OutValue.SharedArray;
			OutValue						= SharedArray->Value;
		}
		return true;
	}
	if (const FRedUdonValue* Value = PublicVariables.Find(VariableName))
	{
		OutValue = *Value;
		return true;
	}
	return false;
}

bool URedUdonBehaviourComponent::SetProgramVariable(FName VariableName, const FRedUdonValue& Value)
{
	if (VM.SetHeapValue(VariableName, Value))
	{
		return true;
	}
	if (PublicVariables.Contains(VariableName))
	{
		PublicVariables[VariableName] = Value;
		return true;
	}
	return false;
}

bool URedUdonBehaviourComponent::ExecuteEvent(FName EventName, uint64 TraceId)
{
	FRedUdonEventTraceEntry* Trace = FindEventTrace(TraceId);
	if (Trace)
	{
		Trace->State	 = ERedUdonEventTraceState::Running;
		Trace->StartedAt = GetEventTraceTime();
		Trace->Detail.Reset();
	}
	if (!VM.StartEvent(EventName))
	{
		FinishEventTrace(TraceId, ERedUdonStepResult::Error, TEXT("Event entry point was not found"));
		return false;
	}
	ActiveTraceStack.Add(TraceId);
	EventStarted.Broadcast(this, EventName);

	const TSet<int32>& Breakpoints = Program->GetDebugBreakpoints();
	if (VM.TryPauseAtBreakpoint(Breakpoints))
	{
		bDebugging			 = true;
		ActiveDebugTraceId	 = TraceId;
		ActiveDebugEventName = EventName;
		FinishEventTrace(TraceId, ERedUdonStepResult::Breakpoint);
		ActiveTraceStack.Pop(EAllowShrinking::No);
		EventFinished.Broadcast(this, EventName, ERedUdonStepResult::Breakpoint);
		BreakpointHit.Broadcast(this, VM.GetInstructionPointer());
		return true;
	}
	bExecutingEvent = true;
	ERedUdonStepResult Result;
	{
		FScopedExecutingUdonComponent ExecutingScope(this);
		Result = VM.Continue(Breakpoints, FMath::Max(1, MaxInstructionsPerEvent));
	}
	bExecutingEvent = false;
	ActiveTraceStack.Pop(EAllowShrinking::No);
	if (Result == ERedUdonStepResult::Halted)
	{
		FinishEventTrace(TraceId, Result);
		EventFinished.Broadcast(this, EventName, Result);
		return true;
	}
	if (Result == ERedUdonStepResult::Breakpoint)
	{
		EventFinished.Broadcast(this, EventName, Result);
		bDebugging			 = true;
		ActiveDebugTraceId	 = TraceId;
		ActiveDebugEventName = EventName;
		FinishEventTrace(TraceId, Result);
		BreakpointHit.Broadcast(this, VM.GetInstructionPointer());
		return true;
	}

	EventFinished.Broadcast(this, EventName, Result);
	FinishEventTrace(TraceId, Result, VM.GetStatus());
	HandleRuntimeError(EventName, Result);
	return false;
}

void URedUdonBehaviourComponent::HandleRuntimeError(FName EventName, ERedUdonStepResult Result)
{
	UE_LOG(
		LogRedUnityGame,
		Warning,
		TEXT("Udon event %s did not finish: %s"),
		*EventName.ToString(),
		*VM.GetStatus());
	RuntimeError.Broadcast(this, EventName, VM.GetStatus());
	bHasRuntimeError = true;
	Deactivate();
}

void URedUdonBehaviourComponent::DrainEventQueue()
{
	constexpr int32 MaxQueuedEventsPerDispatch = 1024;
	int32			ExecutedCount			   = 0;
	while (!bDebugging && !bExecutingEvent && !EventQueue.IsEmpty() && ExecutedCount < MaxQueuedEventsPerDispatch)
	{
		const FQueuedUdonEvent Pending = EventQueue[0];
		EventQueue.RemoveAt(0, 1, EAllowShrinking::No);
		RunEventTracked(Pending.Name, ERedUdonEventDispatchSource::Queued, Pending.TraceId);
		++ExecutedCount;
	}
	if (!EventQueue.IsEmpty() && ExecutedCount >= MaxQueuedEventsPerDispatch)
	{
		UE_LOG(LogRedUnityGame, Error, TEXT("Udon event queue exceeded %d events; discarding %d event(s)"), MaxQueuedEventsPerDispatch, EventQueue.Num());
		for (const FQueuedUdonEvent& Pending : EventQueue)
		{
			if (FRedUdonEventTraceEntry* Trace = FindEventTrace(Pending.TraceId))
			{
				Trace->State	  = ERedUdonEventTraceState::Cancelled;
				Trace->FinishedAt = GetEventTraceTime();
				Trace->Detail	  = TEXT("Queue dispatch limit exceeded");
			}
		}
		EventQueue.Reset();
	}
}

bool URedUdonBehaviourComponent::SendCustomEvent(FName EventName)
{
	return RunEventTracked(EventName, ERedUdonEventDispatchSource::CustomEvent);
}

void URedUdonBehaviourComponent::SendCustomEventDelayedSeconds(FName EventName, float DelaySeconds)
{
	FPendingUdonEvent& Pending = DelayedEvents.AddDefaulted_GetRef();
	Pending.Name			   = EventName;
	Pending.RemainingSeconds   = FMath::Max(0.0f, DelaySeconds);
	Pending.TraceId			   = AddEventTrace(
		   EventName,
		   ERedUdonEventDispatchSource::DelayedSeconds,
		   ERedUdonEventTraceState::Delayed);
	if (FRedUdonEventTraceEntry* Trace = FindEventTrace(Pending.TraceId))
	{
		Trace->RemainingSeconds = Pending.RemainingSeconds;
	}
	// _onEnable/_start run before bUdonStarted is committed. Updating the tick
	// state here would disable this component from inside its first tick. The
	// enclosing TickComponent updates it after StartUdon completes.
	if (bUdonStarted)
		UpdateTickState();
}

void URedUdonBehaviourComponent::SendCustomEventDelayedFrames(FName EventName, int32 DelayFrames)
{
	FPendingUdonEvent& Pending = DelayedEvents.AddDefaulted_GetRef();
	Pending.Name			   = EventName;
	Pending.RemainingFrames	   = FMath::Max(1, DelayFrames);
	Pending.bUseFrames		   = true;
	Pending.TraceId			   = AddEventTrace(
		   EventName,
		   ERedUdonEventDispatchSource::DelayedFrames,
		   ERedUdonEventTraceState::Delayed);
	if (FRedUdonEventTraceEntry* Trace = FindEventTrace(Pending.TraceId))
	{
		Trace->RemainingFrames = Pending.RemainingFrames;
	}
	if (bUdonStarted)
		UpdateTickState();
}

bool URedUdonBehaviourComponent::Interact()
{
	return RunEventTracked(NAME_UdonInteract, ERedUdonEventDispatchSource::Lifecycle);
}

void URedUdonBehaviourComponent::NotifyPlayerJoined(URedUdonPlayerApi* Player)
{
	FRedUdonValue PlayerValue;
	PlayerValue.Type   = ERedUdonValueType::Object;
	PlayerValue.Object = Player;
	VM.SetHeapValue(TEXT("_onPlayerJoinedPlayer"), PlayerValue);
	RunEventTracked(NAME_UdonPlayerJoined, ERedUdonEventDispatchSource::Lifecycle);
}

void URedUdonBehaviourComponent::NotifyPlayerLeft(URedUdonPlayerApi* Player)
{
	FRedUdonValue PlayerValue;
	PlayerValue.Type   = ERedUdonValueType::Object;
	PlayerValue.Object = Player;
	VM.SetHeapValue(TEXT("_onPlayerLeftPlayer"), PlayerValue);
	RunEventTracked(NAME_UdonPlayerLeft, ERedUdonEventDispatchSource::Lifecycle);
}

void URedUdonBehaviourComponent::HandleActorBeginOverlap(AActor*, AActor* OtherActor)
{
	FRedUdonValue OtherValue;
	OtherValue.Type	  = ERedUdonValueType::Object;
	OtherValue.Object = OtherActor;
	VM.SetHeapValue(TEXT("other"), OtherValue);
	VM.SetHeapValue(TEXT("_onTriggerEnterOther"), OtherValue);
	RunEventTracked(NAME_UdonTriggerEnter, ERedUdonEventDispatchSource::Lifecycle);
	const APawn*	   Pawn		  = Cast<APawn>(OtherActor);
	APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (Controller)
	{
		URedUdonPlayerApi* Player = NewObject<URedUdonPlayerApi>(this);
		Player->Initialize(Controller);
		FRedUdonValue PlayerValue;
		PlayerValue.Type   = ERedUdonValueType::Object;
		PlayerValue.Object = Player;
		VM.SetHeapValue(TEXT("_onPlayerTriggerEnterPlayer"), PlayerValue);
		RunEventTracked(NAME_UdonPlayerTriggerEnter, ERedUdonEventDispatchSource::Lifecycle);
	}
}

void URedUdonBehaviourComponent::HandleActorEndOverlap(AActor*, AActor* OtherActor)
{
	FRedUdonValue OtherValue;
	OtherValue.Type	  = ERedUdonValueType::Object;
	OtherValue.Object = OtherActor;
	VM.SetHeapValue(TEXT("other"), OtherValue);
	VM.SetHeapValue(TEXT("_onTriggerExitOther"), OtherValue);
	RunEventTracked(NAME_UdonTriggerExit, ERedUdonEventDispatchSource::Lifecycle);
	const APawn*	   Pawn		  = Cast<APawn>(OtherActor);
	APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (Controller)
	{
		URedUdonPlayerApi* Player = NewObject<URedUdonPlayerApi>(this);
		Player->Initialize(Controller);
		FRedUdonValue PlayerValue;
		PlayerValue.Type   = ERedUdonValueType::Object;
		PlayerValue.Object = Player;
		VM.SetHeapValue(TEXT("_onPlayerTriggerExitPlayer"), PlayerValue);
		RunEventTracked(NAME_UdonPlayerTriggerExit, ERedUdonEventDispatchSource::Lifecycle);
	}
}

void URedUdonBehaviourComponent::UpdateTickState()
{
	const bool bHasPerFrameEvent = Program && (Program->HasEvent(NAME_UdonUpdate) || Program->HasEvent(NAME_UdonLateUpdate) || Program->HasEvent(NAME_UdonFixedUpdate));
	SetComponentTickEnabled(IsActive() && (bStartPending || (bUdonStarted && (bHasPerFrameEvent || !DelayedEvents.IsEmpty()))));
}

bool URedUdonBehaviourComponent::BeginDebugEvent(FName EventName)
{
	if (bHasRuntimeError || VM.IsHalted())
	{
		return false;
	}
	const FString EventString	   = EventName.ToString();
	const bool	  bHasAliasedEvent = EventString.StartsWith(TEXT("__")) && Program && Program->HasEvent(FName(EventString.RightChop(1)));
	if (!Program || (!Program->HasEvent(EventName) && !bHasAliasedEvent))
	{
		return false;
	}
	if (!VM.IsInitialized())
	{
		if (!VM.Initialize(this, Program, PublicVariables))
		{
			return false;
		}
	}
	ActiveDebugTraceId = AddEventTrace(
		EventName,
		ERedUdonEventDispatchSource::Direct,
		ERedUdonEventTraceState::Running);
	ActiveDebugEventName = EventName;
	bDebugging			 = VM.StartEvent(EventName);
	if (!bDebugging)
	{
		FinishEventTrace(ActiveDebugTraceId, ERedUdonStepResult::Error, TEXT("Event entry point was not found"));
		ActiveDebugTraceId	 = 0;
		ActiveDebugEventName = NAME_None;
		return false;
	}
	EventStarted.Broadcast(this, EventName);
	if (bDebugging && VM.TryPauseAtBreakpoint(Program->GetDebugBreakpoints()))
	{
		FinishEventTrace(ActiveDebugTraceId, ERedUdonStepResult::Breakpoint);
		EventFinished.Broadcast(this, EventName, ERedUdonStepResult::Breakpoint);
		BreakpointHit.Broadcast(this, VM.GetInstructionPointer());
	}
	return bDebugging;
}

ERedUdonStepResult URedUdonBehaviourComponent::DebugStep()
{
	// A paused VM is still in the middle of its original synchronous event.
	// Temporarily restore the normal execution flags so EXTERN calls such as
	// SendCustomEvent preserve and restore the outer frame instead of being
	// rejected by RunEvent while debugging.
	bDebugging		= false;
	bExecutingEvent = true;
	ERedUdonStepResult Result;
	{
		FScopedExecutingUdonComponent ExecutingScope(this);
		Result = VM.Step();
	}
	bExecutingEvent = false;
	if (Result == ERedUdonStepResult::Halted || Result == ERedUdonStepResult::Error)
	{
		const FName FinishedEventName = ActiveDebugEventName;
		FinishEventTrace(ActiveDebugTraceId, Result, Result == ERedUdonStepResult::Error ? VM.GetStatus() : FString());
		EventFinished.Broadcast(this, FinishedEventName, Result);
		ActiveDebugTraceId	 = 0;
		ActiveDebugEventName = NAME_None;
		if (Result == ERedUdonStepResult::Error)
		{
			HandleRuntimeError(FinishedEventName, Result);
		}
		DrainEventQueue();
	}
	else
	{
		bDebugging = true;
	}
	return Result;
}

ERedUdonStepResult URedUdonBehaviourComponent::DebugContinue(const TSet<int32>& Breakpoints)
{
	// See DebugStep: continuing must behave exactly like the interrupted
	// ExecuteEvent call, including synchronous nested Udon events.
	bDebugging		= false;
	bExecutingEvent = true;
	ERedUdonStepResult Result;
	{
		FScopedExecutingUdonComponent ExecutingScope(this);
		Result = VM.Continue(Breakpoints, FMath::Max(1, MaxInstructionsPerEvent));
	}
	bExecutingEvent = false;
	if (Result == ERedUdonStepResult::Halted || Result == ERedUdonStepResult::Error)
	{
		const FName FinishedEventName = ActiveDebugEventName;
		FinishEventTrace(ActiveDebugTraceId, Result, Result == ERedUdonStepResult::Error ? VM.GetStatus() : FString());
		EventFinished.Broadcast(this, FinishedEventName, Result);
		ActiveDebugTraceId	 = 0;
		ActiveDebugEventName = NAME_None;
		if (Result == ERedUdonStepResult::Error)
		{
			HandleRuntimeError(FinishedEventName, Result);
		}
		DrainEventQueue();
	}
	else if (Result == ERedUdonStepResult::Breakpoint)
	{
		bDebugging = true;
		FinishEventTrace(ActiveDebugTraceId, Result);
		EventFinished.Broadcast(this, ActiveDebugEventName, Result);
		BreakpointHit.Broadcast(this, VM.GetInstructionPointer());
	}
	else
	{
		bDebugging = true;
	}
	return Result;
}

void URedUdonBehaviourComponent::StopDebugging()
{
	if (FRedUdonEventTraceEntry* Trace = FindEventTrace(ActiveDebugTraceId))
	{
		Trace->State	  = ERedUdonEventTraceState::Cancelled;
		Trace->FinishedAt = GetEventTraceTime();
		Trace->Detail	  = TEXT("Stopped by debugger");
	}
	ActiveDebugTraceId	 = 0;
	ActiveDebugEventName = NAME_None;
	bDebugging			 = false;
	VM.Stop();
}
