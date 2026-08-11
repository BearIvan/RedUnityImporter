#pragma once

#include "Components/ActorComponent.h"
#include "RedUdonProgram.h"
#include "RedUdonVM.h"
#include "RedUdonBehaviourComponent.generated.h"

class URedUdonVideoPlayer;
class URedUdonBehaviourComponent;
class IRedUdonMediaBackend;

enum class ERedUdonEventDispatchSource : uint8
{
	Direct,
	Lifecycle,
	Tick,
	CustomEvent,
	Nested,
	Queued,
	DelayedSeconds,
	DelayedFrames
};

enum class ERedUdonEventTraceState : uint8
{
	Queued,
	Delayed,
	Running,
	Completed,
	Breakpoint,
	Error,
	Cancelled
};

struct REDUNITYGAME_API FRedUdonEventTraceEntry
{
	uint64						Id		 = 0;
	uint64						ParentId = 0;
	FName						EventName;
	ERedUdonEventDispatchSource Source = ERedUdonEventDispatchSource::Direct;
	ERedUdonEventTraceState		State  = ERedUdonEventTraceState::Running;
	FString						DispatcherPath;
	int32						DispatchAddress	 = INDEX_NONE;
	double						QueuedAt		 = 0.0;
	double						StartedAt		 = 0.0;
	double						FinishedAt		 = 0.0;
	float						RemainingSeconds = 0.0f;
	int32						RemainingFrames	 = 0;
	int32						InvocationCount	 = 1;
	FString						Detail;

	double GetLastTimestamp() const
	{
		return FinishedAt > 0.0 ? FinishedAt : (StartedAt > 0.0 ? StartedAt : QueuedAt);
	}
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FRedUdonBreakpointHit, URedUdonBehaviourComponent*, int32);
DECLARE_MULTICAST_DELEGATE_OneParam(FRedUdonRuntimeReady, URedUdonBehaviourComponent*);
DECLARE_MULTICAST_DELEGATE_TwoParams(FRedUdonEventStarted, URedUdonBehaviourComponent*, FName);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FRedUdonEventFinished,URedUdonBehaviourComponent*,FName,ERedUdonStepResult);
DECLARE_MULTICAST_DELEGATE_ThreeParams(FRedUdonRuntimeError,URedUdonBehaviourComponent*,FName,const FString&);

UCLASS(ClassGroup = (Udon), meta = (BlueprintSpawnableComponent))
class REDUNITYGAME_API URedUdonBehaviourComponent : public UActorComponent
{
	GENERATED_BODY()

public:
											URedUdonBehaviourComponent		();
	static	void							AddReferencedObjects			(UObject* InThis, FReferenceCollector& Collector);


			bool							RunEvent						(FName EventName);
			bool							GetProgramVariable				(FName VariableName, FRedUdonValue& OutValue) const;
			bool							SetProgramVariable				(FName VariableName, const FRedUdonValue& Value);
			bool							BeginDebugEvent					(FName EventName);
			ERedUdonStepResult				DebugStep						();
			ERedUdonStepResult				DebugContinue					(const TSet<int32>& Breakpoints);
			void							StopDebugging					();
			const FRedUdonVM&				GetVM							() const { return VM; }
			bool							IsDebugging						() const { return bDebugging; }
			bool							HasRuntimeError					() const { return bHasRuntimeError; }
			int32							GetPendingDelayedEventCount		() const { return DelayedEvents.Num(); }
			const TArray<FRedUdonEventTraceEntry>& GetEventHistory			() const { return EventHistory; }
			void							GetEventHistorySnapshot			(TArray<FRedUdonEventTraceEntry>& OutHistory) const;
			void							ClearEventHistory				();
			URedUdonVideoPlayer*			GetOrCreateVideoPlayer			(UObject* SourceObject);

			const TMap<TObjectPtr<UObject>, TObjectPtr<URedUdonVideoPlayer>>& GetVideoPlayers() const { return VideoPlayers;}

			void							SetMediaBackendFactory			(TFunction<TSharedPtr<IRedUdonMediaBackend>(URedUdonVideoPlayer*)> InFactory);
	static	FRedUdonBreakpointHit&			OnBreakpointHit					();
	static	FRedUdonRuntimeReady&			OnRuntimeReady					();
	static	FRedUdonEventStarted&			OnEventStarted					();
	static	FRedUdonEventFinished&			OnEventFinished					();
	static	FRedUdonRuntimeError&			OnRuntimeError					();

#if WITH_DEV_AUTOMATION_TESTS
	/** Advances the component tick in transient automation worlds without a GameMode tick pipeline. */
	void TickForAutomation(float DeltaTime)
	{
		TickUdon(DeltaTime);
	}
#endif

	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Udon")
	TObjectPtr<URedUdonProgram> Program;

	UPROPERTY(EditAnywhere, Category = "Udon")
	TMap<FName, FRedUdonValue> PublicVariables;

	UPROPERTY(EditAnywhere, Category = "Udon|Runtime", meta = (ClampMin = "1"))
	int32 MaxInstructionsPerEvent = 100000;

	UPROPERTY(EditAnywhere, Category = "Udon|Runtime", meta = (ClampMin = "0.001"))
	float FixedUpdateInterval = 0.02f;

	UFUNCTION(BlueprintCallable, Category = "Udon")
	bool SendCustomEvent(FName EventName);

	UFUNCTION(BlueprintCallable, Category = "Udon")
	void SendCustomEventDelayedSeconds(FName EventName, float DelaySeconds);

	UFUNCTION(BlueprintCallable, Category = "Udon")
	void SendCustomEventDelayedFrames(FName EventName, int32 DelayFrames);

	UFUNCTION(BlueprintCallable, Category = "Udon")
	bool Interact();

	UFUNCTION(BlueprintCallable, Category = "Udon")
	void NotifyPlayerJoined(class URedUdonPlayerApi* Player);

	UFUNCTION(BlueprintCallable, Category = "Udon")
	void NotifyPlayerLeft(class URedUdonPlayerApi* Player);
	
protected:
	virtual	void							BeginPlay						() override;
	virtual	void							EndPlay							(const EEndPlayReason::Type EndPlayReason) override;
	virtual	void							TickComponent					(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual	void							Activate						(bool bReset = false) override;
	virtual	void							Deactivate						() override;

	UFUNCTION()
	void HandleActorBeginOverlap(AActor* OverlappedActor, AActor* OtherActor);

	UFUNCTION()
	void HandleActorEndOverlap(AActor* OverlappedActor, AActor* OtherActor);

private:
	
	struct FPendingUdonEvent
	{
		FName  Name;
		uint64 TraceId			= 0;
		float  RemainingSeconds = 0.0f;
		int32  RemainingFrames	= 0;
		bool   bUseFrames		= false;
	};

	struct FQueuedUdonEvent
	{
		FName  Name;
		uint64 TraceId = 0;
	};

	struct FScopedExecutingUdonComponent;

			bool							RunEventTracked					(FName EventName, ERedUdonEventDispatchSource Source, uint64 ExistingTraceId = 0);
			bool							ExecuteEvent					(FName EventName, uint64 TraceId);
			uint64							AddEventTrace					(FName EventName, ERedUdonEventDispatchSource Source, ERedUdonEventTraceState State);
			FRedUdonEventTraceEntry*		FindEventTrace					(uint64 TraceId);
			void							FinishEventTrace				(uint64 TraceId, ERedUdonStepResult Result, const FString& Detail = FString());
			void							TrimEventHistory				();
			double							GetEventTraceTime				() const;
			void							TickUdon						(float DeltaTime);
			void							StartUdon						();
			void							DrainEventQueue					();
			void							UpdateTickState					();
			void							HandleRuntimeError				(FName EventName, ERedUdonStepResult Result);

	static	const	FName					NAME_UdonOnEnable;
	static	const	FName					NAME_UdonStart;
	static	const	FName					NAME_UdonUpdate;
	static	const	FName					NAME_UdonLateUpdate;
	static	const	FName					NAME_UdonFixedUpdate;
	static	const	FName					NAME_UdonOnDisable;
	static	const	FName					NAME_UdonInteract;
	static	const	FName					NAME_UdonTriggerEnter;
	static	const	FName					NAME_UdonTriggerExit;
	static	const	FName					NAME_UdonPlayerTriggerEnter;
	static	const	FName					NAME_UdonPlayerTriggerExit;
	static	const	FName					NAME_UdonPlayerJoined;
	static	const	FName					NAME_UdonPlayerLeft;
	static	FRedUdonBreakpointHit			BreakpointHit;
	static	FRedUdonRuntimeReady			RuntimeReady;
	static	FRedUdonEventStarted			EventStarted;
	static	FRedUdonEventFinished			EventFinished;
	static	FRedUdonRuntimeError			RuntimeError;
	static	URedUdonBehaviourComponent*&	ExecutingUdonComponentStorage	();

			FRedUdonVM						VM;
			TArray<FQueuedUdonEvent>		EventQueue;
			TArray<FPendingUdonEvent>		DelayedEvents;
			TArray<FRedUdonEventTraceEntry>	EventHistory;
			TArray<uint64>					ActiveTraceStack;
			uint64							NextEventTraceId				= 1;
			uint64							ActiveDebugTraceId				= 0;
			FName							ActiveDebugEventName;
			bool							bUdonStarted					= false;
			bool							bStartPending					= false;
			bool							bDebugging						= false;
			bool							bExecutingEvent					= false;
			bool							bHasRuntimeError					= false;
			float							FixedUpdateAccumulator			= 0.0f;


			TFunction<TSharedPtr<IRedUdonMediaBackend>(URedUdonVideoPlayer*)>	MediaBackendFactory;
	
	UPROPERTY(Transient)
	TMap<TObjectPtr<UObject>, TObjectPtr<URedUdonVideoPlayer>> VideoPlayers;
};
