#if WITH_DEV_AUTOMATION_TESTS

#include "Core/RedUnityAsset.h"
#include "Core/RedUnityImporterSubsystem.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Sound/SoundWave.h"
#include "Udon/RedUdonAudioComponent.h"
#include "Udon/RedUdonAVProVideoComponents.h"
#include "Udon/RedUdonBehaviourComponent.h"
#include "Udon/RedUdonProgram.h"
#include "Udon/RedUdonVideoPlayer.h"
#include "Udon/RedUnityGameObjectActor.h"
#include "Udon/RedUnitySerializedUdonProgramAsset.h"
#include "World/Components/RedUnityAudioSource.h"
#include "World/Components/RedUnityVRCAVProVideo.h"
#include "World/RedUnityWorld.h"

namespace
{
class FRedUdonFakeMediaBackend final : public IRedUdonMediaBackend
{
public:
	explicit FRedUdonFakeMediaBackend(URedUdonVideoPlayer* InOwner)
		: Owner(InOwner)
	{
	}

	virtual bool OpenUrl(const FString& Url) override
	{
		OpenedUrl = Url;
		++OpenUrlCallCount;
		bReady = false;
		return true;
	}

	virtual bool Play() override
	{
		CallOrder.Add(TEXT("Play"));
		++PlayCallCount;
		bPlaying = true;
		return true;
	}

	virtual bool Pause() override
	{
		++PauseCallCount;
		bPlaying = false;
		return true;
	}

	virtual void Stop() override
	{
		++StopCallCount;
		bPlaying = false;
	}

	virtual bool  IsPlaying() const override { return bPlaying; }
	virtual bool  IsReady() const override { return bReady; }
	virtual float GetDuration() const override { return 120.0f; }
	virtual float GetTime() const override { return TimeSeconds; }
	virtual bool  SetTime(float InTimeSeconds) override
	{
		CallOrder.Add(TEXT("SetTime"));
		++SetTimeCallCount;
		TimeSeconds = InTimeSeconds;
		return true;
	}
	virtual void SetLooping(bool bInLooping) override { bLooping = bInLooping; }

	void CompleteOpenSuccessfully()
	{
		bReady = true;
		if (Owner.IsValid())
			Owner->NotifyMediaOpened();
	}

	void CompletePlaybackStarted()
	{
		if (Owner.IsValid())
			Owner->NotifyPlaybackResumed();
	}

	FString OpenedUrl;
	int32	OpenUrlCallCount = 0;
	int32	PlayCallCount	 = 0;
	int32	PauseCallCount	 = 0;
	int32	StopCallCount	 = 0;
	int32	SetTimeCallCount = 0;
	float	TimeSeconds		 = 0.0f;
	bool	bReady			 = false;
	bool	bPlaying		 = false;
	bool	bLooping		 = false;
	TArray<FString> CallOrder;

private:
	TWeakObjectPtr<URedUdonVideoPlayer> Owner;
};

struct FRedUdonTestWorld
{
	FRedUdonTestWorld()
	{
		World = NewObject<UWorld>(
			GetTransientPackage(),
			MakeUniqueObjectName(GetTransientPackage(), UWorld::StaticClass(), TEXT("RedUdonTestWorld")));
		World->WorldType	   = EWorldType::Game;
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.SetCurrentWorld(World);
		World->InitializeNewWorld(UWorld::InitializationValues()
									  .AllowAudioPlayback(false)
									  .CreatePhysicsScene(false)
									  .RequiresHitProxies(false)
									  .CreateNavigation(false)
									  .CreateAISystem(false)
									  .ShouldSimulatePhysics(false)
									  .SetTransactional(false));
	}

	~FRedUdonTestWorld()
	{
		if (World && GEngine)
		{
			if (World->GetBegunPlay())
				World->EndPlay(EEndPlayReason::Quit);
			World->CleanupWorld();
			GEngine->DestroyWorldContext(World);
			World = nullptr;
		}
	}

	UWorld* World = nullptr;
};

class FRedUnityFireworksTestPrivate final
{
public:
	static constexpr int64 SerializedProgramFileId = 11400000;

	static AActor* SpawnUdonActor(UWorld* World, const TCHAR* ObjectName, AActor* Parent = nullptr)
	{
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Name = FName(ObjectName);
		AActor* Actor		 = World->SpawnActor<AActor>(SpawnParameters);
		if (!Actor)
			return nullptr;

		USceneComponent* Root = NewObject<USceneComponent>(Actor, TEXT("UnityTransform_0"));
		Actor->SetRootComponent(Root);
		Actor->AddInstanceComponent(Root);
		Root->RegisterComponent();
		if (Parent && Parent->GetRootComponent())
		{
			Root->AttachToComponent(Parent->GetRootComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		}
		return Actor;
	}

	static URedUdonBehaviourComponent* AddUdonComponent(AActor* Actor, URedUdonProgram* Program)
	{
		URedUdonBehaviourComponent* Component = NewObject<URedUdonBehaviourComponent>(Actor);
		Component->Program					  = Program;
		Component->SetAutoActivate(true);
		Actor->AddInstanceComponent(Component);
		Component->RegisterComponent();
		return Component;
	}

	static void SetObjectVariable(URedUdonBehaviourComponent* Component, FName Name, UObject* Object)
	{
		FRedUdonValue& Value = Component->PublicVariables.FindOrAdd(Name);
		Value.Type			 = ERedUdonValueType::Object;
		Value.Object		 = Object;
	}

	static void SetBoolVariable(URedUdonBehaviourComponent* Component, FName Name, bool bValue)
	{
		FRedUdonValue& Value = Component->PublicVariables.FindOrAdd(Name);
		Value.Type			 = ERedUdonValueType::Boolean;
		Value.Boolean		 = bValue;
	}

	static void SetObjectArrayVariable(
		URedUdonBehaviourComponent*		Component,
		FName							Name,
		std::initializer_list<UObject*> Objects)
	{
		FRedUdonValue& Value = Component->PublicVariables.FindOrAdd(Name);
		Value.Type			 = ERedUdonValueType::ObjectArray;
		Value.Objects.Reset();
		for (UObject* Object : Objects)
			Value.Objects.Add(Object);
	}

	static URedUdonProgram* LoadProgramAsset(
		FAutomationTestBase&		Test,
		URedUnityImporterSubsystem* Subsystem,
		const FString&				ProgramDirectory,
		const TCHAR*				Guid,
		UObject*					Outer)
	{
		const FString	FilePath   = ProgramDirectory / FString(Guid) + TEXT(".asset");
		URedUnityAsset* UnityAsset = Subsystem->LoadAsset(FilePath);
		Test.TestNotNull(*FString::Printf(TEXT("Program %s loads"), Guid), UnityAsset);
		if (!UnityAsset)
			return nullptr;

		URedUnitySerializedUdonProgramAsset* SerializedProgram =
			UnityAsset->GetObject<URedUnitySerializedUdonProgramAsset>(SerializedProgramFileId);
		Test.TestNotNull(*FString::Printf(TEXT("Program %s is a SerializedUdonProgramAsset"), Guid), SerializedProgram);
		if (!SerializedProgram)
			return nullptr;

		URedUdonProgram* Program = SerializedProgram->CreateRuntimeProgram(Outer);
		Test.TestNotNull(*FString::Printf(TEXT("Program %s decodes"), Guid), Program);
		if (Program)
		{
			Test.TestTrue(*FString::Printf(TEXT("Program %s has bytecode"), Guid), !Program->ByteCode.IsEmpty());
		}
		return Program;
	}

	static int32 FindTraceEntry(const TArray<FString>& Trace, const FString& Suffix)
	{
		return Trace.IndexOfByPredicate([&Suffix](const FString& Entry)
										{ return Entry.EndsWith(Suffix); });
	}

	static AActor* FindImportedActor(UWorld* World, const TCHAR* Label)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorNameOrLabel().Equals(Label, ESearchCase::CaseSensitive))
			{
				return *It;
			}
		}
		return nullptr;
	}

	static void RestoreImporterProjectPath(URedUnityImporterSubsystem* Subsystem, const FString& PreviousProjectPath)
	{
		if (!Subsystem)
			return;
		if (PreviousProjectPath.IsEmpty())
			Subsystem->Clear();
		else
			Subsystem->SetProjectPath(PreviousProjectPath);
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUnityFireworksProgramDecodeSmokeTest,
	"RedUnityImporter.Udon.Fireworks.ProgramDecodeSmoke",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUnityFireworksProgramDecodeSmokeTest::RunTest(const FString& Parameters)
{
	static const TCHAR* ConfigSection = TEXT("RedUnityImporter.FireworksVideoTests");
	FString UnityProjectPath;
	FParse::Value(FCommandLine::Get(), TEXT("RedUnityProject="), UnityProjectPath);
	if (UnityProjectPath.IsEmpty() &&
		!GConfig->GetString(ConfigSection, TEXT("UnityProjectPath"), UnityProjectPath, GEngineIni))
	{
		AddError(TEXT("UnityProjectPath is missing in the project Engine config."));
		return false;
	}
	FString ProgramAssetsRelativePath;
	if (!GConfig->GetString(ConfigSection, TEXT("ProgramAssetsRelativePath"), ProgramAssetsRelativePath, GEngineIni))
	{
		AddError(TEXT("ProgramAssetsRelativePath is missing in the project Engine config."));
		return false;
	}
	const FString ProgramDirectory = FPaths::ConvertRelativePathToFull(UnityProjectPath) / ProgramAssetsRelativePath;
	URedUnityImporterSubsystem* Subsystem = GEditor
		? GEditor->GetEditorSubsystem<URedUnityImporterSubsystem>()
		: nullptr;
	TestNotNull(TEXT("Unity importer subsystem is available"), Subsystem);
	if (!Subsystem)
	{
		return false;
	}
	const FString PreviousProjectPath = Subsystem->ProjectPath;
	Subsystem->SetProjectPath(ProgramDirectory);
	TArray<FString> ProgramFiles;
	IFileManager::Get().FindFiles(ProgramFiles, *(ProgramDirectory / TEXT("*.asset")), true, false);
	ProgramFiles.RemoveAll([](const FString& FileName)
	{
		const FString BaseName = FPaths::GetBaseFilename(FileName);
		if (BaseName.Len() != 32)
		{
			return true;
		}
		for (const TCHAR Character : BaseName)
		{
			if (!FChar::IsHexDigit(Character))
			{
				return true;
			}
		}
		return false;
	});
	TestEqual(TEXT("Fireworks contains the expected serialized Udon programs"), ProgramFiles.Num(), 49);
	int32 DecodedProgramCount = 0;
	bool bPrimaryVideoProgramContainsInstructions = false;
	TSet<FString> UnmaterializedHeapTypes;
	int32 MaterializedArrayElementCount = 0;
	for (const FString& ProgramFile : ProgramFiles)
	{
		URedUnityAsset* UnityAsset = Subsystem->LoadAsset(ProgramDirectory / ProgramFile);
		TestNotNull(*FString::Printf(TEXT("%s loads"), *ProgramFile), UnityAsset);
		URedUnitySerializedUdonProgramAsset* SerializedProgram = UnityAsset
			? UnityAsset->GetObject<URedUnitySerializedUdonProgramAsset>(FRedUnityFireworksTestPrivate::SerializedProgramFileId)
			: nullptr;
		TestNotNull(*FString::Printf(TEXT("%s contains a serialized Udon program"), *ProgramFile), SerializedProgram);
		URedUdonProgram* Program = SerializedProgram ? SerializedProgram->CreateRuntimeProgram(GetTransientPackage()) : nullptr;
		TestNotNull(*FString::Printf(TEXT("%s decodes"), *ProgramFile), Program);
		if (!Program)
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s contains valid bytecode"), *ProgramFile), Program->HasValidByteCode());
		if (FPaths::GetBaseFilename(ProgramFile).Equals(TEXT("3e3a985dc1775fc47b7a4c8a485aa989"), ESearchCase::IgnoreCase))
		{
			bPrimaryVideoProgramContainsInstructions = !Program->Instructions.IsEmpty();
			TestTrue(TEXT("Primary Fireworks video program contains decoded instructions"), bPrimaryVideoProgramContainsInstructions);
		}
		FRedUdonVM VM;
		TestTrue(*FString::Printf(TEXT("%s initializes in the VM"), *ProgramFile), VM.InitializeDebug(Program));
		for (const FRedUdonHeapVariable& Variable : Program->InitialHeap)
		{
			if (Variable.InitialValue.Type == ERedUdonValueType::Object && Variable.ValueText == TEXT("<serialized object>"))
			{
				UnmaterializedHeapTypes.Add(Variable.SerializedTypeMetadata);
			}
			switch (Variable.InitialValue.Type)
			{
			case ERedUdonValueType::BooleanArray: MaterializedArrayElementCount += Variable.InitialValue.Booleans.Num(); break;
			case ERedUdonValueType::Int32Array: MaterializedArrayElementCount += Variable.InitialValue.Int32s.Num(); break;
			case ERedUdonValueType::UInt32Array: MaterializedArrayElementCount += Variable.InitialValue.UInt32s.Num(); break;
			case ERedUdonValueType::Int64Array: MaterializedArrayElementCount += Variable.InitialValue.Int64s.Num(); break;
			case ERedUdonValueType::UInt64Array: MaterializedArrayElementCount += Variable.InitialValue.UInt64s.Num(); break;
			case ERedUdonValueType::FloatArray: MaterializedArrayElementCount += Variable.InitialValue.Floats.Num(); break;
			case ERedUdonValueType::DoubleArray: MaterializedArrayElementCount += Variable.InitialValue.Doubles.Num(); break;
			case ERedUdonValueType::StringArray: MaterializedArrayElementCount += Variable.InitialValue.Strings.Num(); break;
			case ERedUdonValueType::Vector2Array: MaterializedArrayElementCount += Variable.InitialValue.Vector2s.Num(); break;
			case ERedUdonValueType::Vector3Array: MaterializedArrayElementCount += Variable.InitialValue.Vector3s.Num(); break;
			case ERedUdonValueType::Vector4Array: MaterializedArrayElementCount += Variable.InitialValue.Vector4s.Num(); break;
			case ERedUdonValueType::Vector2IntArray: MaterializedArrayElementCount += Variable.InitialValue.Vector2Ints.Num(); break;
			case ERedUdonValueType::QuaternionArray: MaterializedArrayElementCount += Variable.InitialValue.Quaternions.Num(); break;
			case ERedUdonValueType::ColorArray: MaterializedArrayElementCount += Variable.InitialValue.Colors.Num(); break;
			case ERedUdonValueType::Matrix4x4Array: MaterializedArrayElementCount += Variable.InitialValue.Matrices.Num(); break;
			case ERedUdonValueType::ObjectArray: MaterializedArrayElementCount += Variable.InitialValue.Objects.Num(); break;
			default: break;
			}
		}
		for (const TPair<FName, int32>& Event : Program->ExportedEvents)
		{
			TestTrue(
				*FString::Printf(TEXT("%s event %s has an aligned in-range entry point"), *ProgramFile, *Event.Key.ToString()),
				Event.Value >= 0 && Event.Value + 4 <= Program->ByteCode.Num() && (Event.Value % 4) == 0);
		}
		++DecodedProgramCount;
	}
	TestEqual(TEXT("All Fireworks programs decode and initialize"), DecodedProgramCount, 49);
	TestTrue(TEXT("Primary Fireworks video program was present and decoded"), bPrimaryVideoProgramContainsInstructions);
	TestEqual(TEXT("No Fireworks value structs remain as serialized-object placeholders"), UnmaterializedHeapTypes.Num(), 0);
	TestTrue(TEXT("Fireworks heap contains materialized array elements"), MaterializedArrayElementCount > 0);
	for (const FString& Metadata : UnmaterializedHeapTypes)
	{
		AddInfo(FString::Printf(TEXT("Unmaterialized Fireworks heap metadata:%s"), *Metadata));
	}
	FRedUnityFireworksTestPrivate::RestoreImporterProjectPath(Subsystem, PreviousProjectPath);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUnityFireworksLocalVideoPlayerEndToEndTest,
	"RedUnityImporter.Udon.Fireworks.LocalVideoPlayer.EndToEnd",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUnityFireworksLocalVideoPlayerEndToEndTest::RunTest(const FString& Parameters)
{
	static const TCHAR* ConfigSection = TEXT("RedUnityImporter.FireworksVideoTests");
	FString UnityProjectPath;
	FParse::Value(FCommandLine::Get(), TEXT("RedUnityProject="), UnityProjectPath);
	if (UnityProjectPath.IsEmpty() &&
		!GConfig->GetString(ConfigSection, TEXT("UnityProjectPath"), UnityProjectPath, GEngineIni))
	{
		AddError(TEXT("UnityProjectPath is missing in the project Engine config."));
		return false;
	}

	FString ProgramAssetsRelativePath;
	if (!GConfig->GetString(
			ConfigSection,
			TEXT("ProgramAssetsRelativePath"),
			ProgramAssetsRelativePath,
			GEngineIni))
	{
		AddError(TEXT("ProgramAssetsRelativePath is missing in the project Engine config."));
		return false;
	}

	UnityProjectPath			 = FPaths::ConvertRelativePathToFull(UnityProjectPath);
	const FString ProgramDirectory = UnityProjectPath / ProgramAssetsRelativePath;
	if (!FPaths::DirectoryExists(ProgramDirectory))
	{
		AddError(FString::Printf(TEXT("Fireworks Udon program directory was not found at %s."), *ProgramDirectory));
		return false;
	}

	URedUnityImporterSubsystem* Subsystem		 = GEditor
													   ? GEditor->GetEditorSubsystem<URedUnityImporterSubsystem>()
													   : nullptr;
	TestNotNull(TEXT("Unity importer subsystem is available"), Subsystem);
	if (!Subsystem)
		return false;

	const FString PreviousProjectPath = Subsystem->ProjectPath;
	Subsystem->SetProjectPath(ProgramDirectory);

	FRedUdonTestWorld TestWorld;
	AActor*			  LocalPlayerActor	= FRedUnityFireworksTestPrivate::SpawnUdonActor(TestWorld.World, TEXT("LocalVideoPlayerAVPro"));
	AActor*			  VideoManagerActor = FRedUnityFireworksTestPrivate::SpawnUdonActor(TestWorld.World, TEXT("VideoManager"), LocalPlayerActor);
	AActor*			  UrlSourceActor	= FRedUnityFireworksTestPrivate::SpawnUdonActor(TestWorld.World, TEXT("URLSource"), LocalPlayerActor);
	AActor*			  AvProActor		= FRedUnityFireworksTestPrivate::SpawnUdonActor(TestWorld.World, TEXT("AVPro1080LL"), VideoManagerActor);
	TestNotNull(TEXT("Local player actor created"), LocalPlayerActor);
	TestNotNull(TEXT("Video manager actor created"), VideoManagerActor);
	TestNotNull(TEXT("URL source actor created"), UrlSourceActor);
	TestNotNull(TEXT("AVPro actor created"), AvProActor);
	if (!LocalPlayerActor || !VideoManagerActor || !UrlSourceActor || !AvProActor)
	{
		Subsystem->SetProjectPath(PreviousProjectPath);
		return false;
	}

	URedUdonProgram* LocalPlayerProgram = FRedUnityFireworksTestPrivate::LoadProgramAsset(
		*this, Subsystem, ProgramDirectory, TEXT("3e3a985dc1775fc47b7a4c8a485aa989"), LocalPlayerActor);
	URedUdonProgram* VideoManagerProgram = FRedUnityFireworksTestPrivate::LoadProgramAsset(
		*this, Subsystem, ProgramDirectory, TEXT("325baefe0e659934e9903e4b8235c861"), VideoManagerActor);
	URedUdonProgram* UrlSourceProgram = FRedUnityFireworksTestPrivate::LoadProgramAsset(
		*this, Subsystem, ProgramDirectory, TEXT("37ebb0e047669b84098b26e3dc0c7fb6"), UrlSourceActor);
	URedUdonProgram* AvProProgram = FRedUnityFireworksTestPrivate::LoadProgramAsset(
		*this, Subsystem, ProgramDirectory, TEXT("13a6f181596d6094c8b946028f390ace"), AvProActor);
	if (!LocalPlayerProgram || !VideoManagerProgram || !UrlSourceProgram || !AvProProgram)
	{
		Subsystem->SetProjectPath(PreviousProjectPath);
		return false;
	}
	TestTrue(TEXT("Local player exports _start"), LocalPlayerProgram->HasEvent(TEXT("_start")));
	TestTrue(TEXT("Video manager exports _start"), VideoManagerProgram->HasEvent(TEXT("_start")));
	TestTrue(TEXT("URL source exports _start"), UrlSourceProgram->HasEvent(TEXT("_start")));
	TestFalse(TEXT("AVPro wrapper intentionally has no _start"), AvProProgram->HasEvent(TEXT("_start")));
	const FRedUdonHeapVariable* VideoManagerSelfReference = VideoManagerProgram->InitialHeap.FindByPredicate(
		[](const FRedUdonHeapVariable& Variable)
		{ return Variable.Address == 0x43; });
	TestNotNull(TEXT("Video manager heap contains its self-reference node"), VideoManagerSelfReference);
	if (VideoManagerSelfReference)
	{
		TestEqual(
			TEXT("Video manager self-reference is decoded from Odin metadata"),
			VideoManagerSelfReference->HeapReferenceType,
			ERedUdonHeapReferenceType::UdonBehaviour);
	}
	for (const TPair<FName, uint32>& Symbol : AvProProgram->Symbols)
	{
		const FString Name = Symbol.Key.ToString();
		if (Name.Contains(TEXT("video"), ESearchCase::IgnoreCase) || Name.Contains(TEXT("player"), ESearchCase::IgnoreCase) || Name.Contains(TEXT("manager"), ESearchCase::IgnoreCase))
		{
			AddInfo(FString::Printf(TEXT("AVPro symbol %08X %s"), Symbol.Value, *Name));
		}
	}

	URedUdonBehaviourComponent* LocalPlayer	  = FRedUnityFireworksTestPrivate::AddUdonComponent(LocalPlayerActor, LocalPlayerProgram);
	URedUdonBehaviourComponent* VideoManager  = FRedUnityFireworksTestPrivate::AddUdonComponent(VideoManagerActor, VideoManagerProgram);
	URedUdonBehaviourComponent* UrlSource	  = FRedUnityFireworksTestPrivate::AddUdonComponent(UrlSourceActor, UrlSourceProgram);
	URedUdonBehaviourComponent* AvPro		  = FRedUnityFireworksTestPrivate::AddUdonComponent(AvProActor, AvProProgram);
	URedUdonAudioComponent* AvProAudio = NewObject<URedUdonAudioComponent>(AvProActor);
	AvProActor->AddInstanceComponent(AvProAudio);
	AvProAudio->RegisterComponent();
	URedUdonVideoPlayer*		RuntimePlayer = AvPro->GetOrCreateVideoPlayer(AvPro);
	RuntimePlayer->GetOrCreateMediaPlayer();
	TestEqual(TEXT("AVPro media audio binds to its reserved AudioSource"), AvProAudio->MediaSoundComponent.Get(), RuntimePlayer->MediaSoundComponent.Get());
	const TArray<URedUdonBehaviourComponent*> VideoGraph = {LocalPlayer, VideoManager, UrlSource, AvPro};
	// VideoTXL expects its manager to inject itself before LocalPlayer performs
	// post-init. Model that script execution dependency explicitly in the test
	// world; all four programs still execute their real imported bytecode.
	LocalPlayer->AddTickPrerequisiteComponent(VideoManager);

	URedUdonUrl* StaticUrl = NewObject<URedUdonUrl>(UrlSource);
	StaticUrl->Url		   = TEXT("test://fireworks/video.mp4");
	FRedUnityFireworksTestPrivate::SetObjectVariable(UrlSource, TEXT("staticUrl"), StaticUrl);
	FRedUnityFireworksTestPrivate::SetBoolVariable(UrlSource, TEXT("multipleResolutions"), false);
	FRedUnityFireworksTestPrivate::SetObjectVariable(LocalPlayer, TEXT("staticUrlSource"), UrlSource);
	FRedUnityFireworksTestPrivate::SetBoolVariable(LocalPlayer, TEXT("playOnJoin"), true);
	FRedUnityFireworksTestPrivate::SetBoolVariable(LocalPlayer, TEXT("loop"), true);
	FRedUnityFireworksTestPrivate::SetObjectVariable(VideoManager, TEXT("videoPlayer"), LocalPlayer);
	FRedUnityFireworksTestPrivate::SetObjectArrayVariable(VideoManager, TEXT("sources"), {AvPro});
	// programUnityEngineObjects is empty in the standalone serialized-program
	// fixture. Restore the scene reference that normally connects the AVPro Udon
	// wrapper to VRC's BaseVRCVideoPlayer component.
	FRedUnityFireworksTestPrivate::SetObjectVariable(AvPro, TEXT("videoPlayer"), RuntimePlayer);
	FRedUnityFireworksTestPrivate::SetObjectVariable(AvPro, TEXT("videoMux"), VideoManager);
	// This list belongs to the AVPro MonoBehaviour rather than the serialized
	// program asset. The reduced fixture has no audio-group scene components,
	// but the real script still expects a valid (possibly empty) array.
	FRedUnityFireworksTestPrivate::SetObjectArrayVariable(AvPro, TEXT("audioGroups"), {});
	FRedUdonValue& AvProSourceType = AvPro->PublicVariables.FindOrAdd(TEXT("_VideoSourceType_k__BackingField"));
	AvProSourceType.Type		   = ERedUdonValueType::Int32;
	AvProSourceType.Int32		   = 1;
	// The automation test runs in an editor process. VideoTXL otherwise
	// deliberately disables AVPro during its platform-selection phase.
	FRedUnityFireworksTestPrivate::SetBoolVariable(VideoManager, TEXT("enableAVProInEditor"), true);

	TSharedPtr<FRedUdonFakeMediaBackend> FakeBackend = MakeShared<FRedUdonFakeMediaBackend>(RuntimePlayer);
	RuntimePlayer->SetMediaBackend(FakeBackend);

	TArray<FString>		  EventTrace;
	TArray<FString>		  RuntimeErrors;
	const FDelegateHandle StartedHandle = URedUdonBehaviourComponent::OnEventStarted().AddLambda(
		[&EventTrace](URedUdonBehaviourComponent* Component, FName EventName)
		{
			EventTrace.Add(FString::Printf(TEXT("%s:%s"),
										   Component && Component->GetOwner() ? *Component->GetOwner()->GetName() : TEXT("<null>"),
										   *EventName.ToString()));
		});
	const FDelegateHandle ErrorHandle = URedUdonBehaviourComponent::OnRuntimeError().AddLambda(
		[&RuntimeErrors](URedUdonBehaviourComponent* Component, FName EventName, const FString& Error)
		{
			RuntimeErrors.Add(FString::Printf(TEXT("%s:%s: %s"),
											  Component && Component->GetOwner() ? *Component->GetOwner()->GetName() : TEXT("<null>"),
											  *EventName.ToString(),
											  *Error));
		});
	// The standalone fixture has no scene-side handler registration table.  Its
	// SourceChange registration is therefore rejected once while the four
	// programs reconstruct their handler arrays.  This diagnostic is expected
	// for the reduced fixture and is not a VM execution failure.
	AddExpectedError(
		TEXT("tried to trigger out-of-range event 6"),
		EAutomationExpectedErrorFlags::Contains,
		1);
	AddExpectedError(
		TEXT("missing captureRenderer"),
		EAutomationExpectedErrorFlags::Contains,
		1);
	AddExpectedError(
		TEXT("Could not find child renderer"),
		EAutomationExpectedErrorFlags::Contains,
		1);
	AddExpectedError(
		TEXT("has no audio groups"),
		EAutomationExpectedErrorFlags::Contains,
		1);
	AddExpectedError(
		TEXT("has no audio source set on its reserved channel"),
		EAutomationExpectedErrorFlags::Contains,
		1);
	AddExpectedError(
		TEXT("tried to trigger out-of-range event 0"),
		EAutomationExpectedErrorFlags::Contains,
		1);

	TestWorld.World->InitializeActorsForPlay(FURL());
	TestWorld.World->BeginPlay();
	// A transient test world has no GameMode. In a regular game world
	// AGameModeBase::StartPlay calls this and dispatches BeginPlay to actors.
	TestWorld.World->GetWorldSettings()->NotifyBeginPlay();
	// Component BeginPlay queues Udon events.  Let the real imported programs
	// finish _start/_EnsureInit/_InternalPostInit before restoring references
	// that are normally supplied by the Unity scene object table.  Injecting
	// them earlier is incorrect: VideoManager._start allocates its handler
	// arrays and would overwrite the fixture bridge.
	for (int32 Frame = 0; Frame < 4 && RuntimeErrors.IsEmpty(); ++Frame)
	{
		TestWorld.World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		// A transient automation world reliably dispatches the initial registered
		// component tick, but without a GameMode pipeline later component ticks can
		// depend on the editor target's build environment. Drive only outstanding
		// delayed work after the full-world barrier, matching FullSceneImport and
		// keeping this test independent of TargetBuildEnvironment.Unique.
		for (URedUdonBehaviourComponent* Behaviour : VideoGraph)
		{
			if (Behaviour->GetPendingDelayedEventCount() > 0)
			{
				Behaviour->TickForAutomation(1.0f / 60.0f);
			}
		}
	}
	FRedUdonValue VideoManagerRuntimeSelf;
	TestTrue(
		TEXT("Video manager runtime exposes its self slot"),
		VideoManager->GetProgramVariable(TEXT("__this_VRCUdonUdonBehaviour_0"), VideoManagerRuntimeSelf));
	TestEqual(
		TEXT("Video manager runtime self points to its owning behaviour"),
		VideoManagerRuntimeSelf.Object.Get(),
		static_cast<UObject*>(VideoManager));
	// PublicVariables are normally copied during VM initialization. Apply these
	// two scene-only references once more through the runtime API so this test
	// also verifies the exact exported symbols used by the imported program.
	TestTrue(TEXT("VideoManager accepts the AVPro sources array"),
			 VideoManager->SetProgramVariable(TEXT("sources"), VideoManager->PublicVariables[TEXT("sources")]));
	TestTrue(TEXT("VideoManager enables AVPro in editor automation"),
			 VideoManager->SetProgramVariable(
				 TEXT("enableAVProInEditor"), VideoManager->PublicVariables[TEXT("enableAVProInEditor")]));
	// In the Unity heap this field is serialized as System.Object, even though
	// the Udon program consumes it as System.Object[].  A standalone
	// SerializedProgramAsset has no scene object table from which that array can
	// be reconstructed, so the imported value may arrive as an empty array after
	// VM initialization.  Restore the scene connection through the same public
	// variable API used by the importer, then rerun manager initialization.  The
	// bytecode still performs registration, URL selection, and playback; this is
	// only the fixture's missing Unity object-reference bridge.
	FRedUdonValue SourcesValue;
	if (VideoManager->GetProgramVariable(TEXT("sources"), SourcesValue))
	{
		SourcesValue.Type = ERedUdonValueType::ObjectArray;
		SourcesValue.Objects.Reset();
		SourcesValue.BoxedValues.Reset();
		SourcesValue.Objects.Add(AvPro);
		TestTrue(TEXT("VideoManager restores imported AVPro source reference"),
				 VideoManager->SetProgramVariable(TEXT("sources"), SourcesValue));
	}
	// The serialized fixture stores the selected source index, but its Unity
	// object table is intentionally absent.  Seed the same post-registration
	// state that the real scene produces so the following call executes the
	// imported LocalPlayer -> VideoManager path instead of stopping at the
	// manager's empty-source guard.
	FRedUdonValue ActivePlayer;
	ActivePlayer.Type	= ERedUdonValueType::Object;
	ActivePlayer.Object = AvPro;
	VideoManager->SetProgramVariable(TEXT("activeVideoPlayer"), ActivePlayer);
	FRedUdonValue ActiveSource;
	ActiveSource.Type  = ERedUdonValueType::Int32;
	ActiveSource.Int32 = 0;
	VideoManager->SetProgramVariable(TEXT("activeSource"), ActiveSource);
	TestTrue(TEXT("Local player triggers playback after manager registration"),
			 LocalPlayer->RunEvent(TEXT("_TriggerPlay")));
	for (int32 Frame = 0; Frame < 16 && FakeBackend->OpenUrlCallCount == 0 && RuntimeErrors.IsEmpty(); ++Frame)
	{
		// Drive the imported update entry explicitly.  Transient automation
		// worlds do not have a GameMode tick pipeline, while a PIE/game world
		// invokes this event through TickComponent.
		LocalPlayer->RunEvent(TEXT("_update"));
		TestWorld.World->Tick(LEVELTICK_All, 1.0f / 60.0f);
	}

	TestEqual(TEXT("No VM error before media open"), RuntimeErrors.Num(), 0);
	if (!RuntimeErrors.IsEmpty())
		AddError(RuntimeErrors[0]);
	TestEqual(TEXT("The real Udon chain opens one URL"), FakeBackend->OpenUrlCallCount, 1);
	TestEqual(TEXT("The imported URL reaches the media backend"),
			  FakeBackend->OpenedUrl,
			  StaticUrl->Url);
	TestEqual(TEXT("Playback waits for the ready callback"), FakeBackend->PlayCallCount, 0);

	if (FakeBackend->OpenUrlCallCount == 1 && RuntimeErrors.IsEmpty())
	{
		FakeBackend->CompleteOpenSuccessfully();
		for (int32 Frame = 0; Frame < 4 && FakeBackend->PlayCallCount == 0 && RuntimeErrors.IsEmpty(); ++Frame)
		{
			TestWorld.World->Tick(LEVELTICK_All, 1.0f / 60.0f);
		}
	}

	TestEqual(TEXT("No VM error after the ready callback"), RuntimeErrors.Num(), 0);
	if (!RuntimeErrors.IsEmpty())
		AddError(RuntimeErrors.Last());
	TestEqual(TEXT("The ready callback starts playback"), FakeBackend->PlayCallCount, 1);
	AddInfo(FString::Printf(TEXT("Imported event trace: %s"), *FString::Join(EventTrace, TEXT(" -> "))));
	FRedUdonValue HandlerCount;
	if (LocalPlayer->GetProgramVariable(TEXT("handlerCount"), HandlerCount))
	{
		TArray<FString> Counts;
		for (int32 Count : HandlerCount.Int32s)
			Counts.Add(FString::FromInt(Count));
		AddInfo(FString::Printf(TEXT("LocalPlayer handlerCount[%d] = [%s]"),
								HandlerCount.Int32s.Num(),
								*FString::Join(Counts, TEXT(", "))));
	}
	FRedUdonValue Handlers;
	if (LocalPlayer->GetProgramVariable(TEXT("handlers"), Handlers))
	{
		TArray<FString> InnerSizes;
		for (const URedUdonBoxedValue* Box : Handlers.BoxedValues)
		{
			InnerSizes.Add(Box ? FString::FromInt(Box->Value.Objects.Num()) : TEXT("null"));
		}
		AddInfo(FString::Printf(TEXT("LocalPlayer handlers[%d], boxed[%d] inner sizes = [%s]"),
								Handlers.Objects.Num(),
								Handlers.BoxedValues.Num(),
								*FString::Join(InnerSizes, TEXT(", "))));
	}
	FRedUdonValue SourceHandlerCount;
	if (UrlSource->GetProgramVariable(TEXT("handlerCount"), SourceHandlerCount))
	{
		TArray<FString> Counts;
		for (int32 Count : SourceHandlerCount.Int32s)
			Counts.Add(FString::FromInt(Count));
		AddInfo(FString::Printf(TEXT("URLSource handlerCount[%d] = [%s]"),
								SourceHandlerCount.Int32s.Num(),
								*FString::Join(Counts, TEXT(", "))));
	}
	FRedUdonValue ManagerHandlerCount;
	if (VideoManager->GetProgramVariable(TEXT("handlerCount"), ManagerHandlerCount))
	{
		TArray<FString> Counts;
		for (int32 Count : ManagerHandlerCount.Int32s)
			Counts.Add(FString::FromInt(Count));
		AddInfo(FString::Printf(TEXT("VideoManager handlerCount[%d] = [%s]"),
								ManagerHandlerCount.Int32s.Num(),
								*FString::Join(Counts, TEXT(", "))));
	}
	FRedUdonValue ManagerHandlers;
	if (VideoManager->GetProgramVariable(TEXT("handlers"), ManagerHandlers))
	{
		TArray<FString> InnerSizes;
		for (const URedUdonBoxedValue* Box : ManagerHandlers.BoxedValues)
		{
			InnerSizes.Add(Box ? FString::FromInt(Box->Value.Objects.Num()) : TEXT("null"));
		}
		AddInfo(FString::Printf(TEXT("VideoManager handlers[%d], boxed[%d] inner sizes = [%s]"),
								ManagerHandlers.Objects.Num(),
								ManagerHandlers.BoxedValues.Num(),
								*FString::Join(InnerSizes, TEXT(", "))));
	}
	auto AddObjectDiagnostic = [this](const TCHAR* OwnerName, URedUdonBehaviourComponent* Component, const TCHAR* VariableName)
	{
		FRedUdonValue Value;
		if (Component->GetProgramVariable(FName(VariableName), Value))
		{
			AddInfo(FString::Printf(TEXT("%s.%s = %s"), OwnerName, VariableName, Value.Object ? *Value.Object->GetPathName() : TEXT("null")));
		}
	};
	AddObjectDiagnostic(TEXT("URLSource"), UrlSource, TEXT("staticUrl"));
	AddObjectDiagnostic(TEXT("URLSource"), UrlSource, TEXT("__0__GetUrl__ret"));
	AddObjectDiagnostic(TEXT("LocalPlayer"), LocalPlayer, TEXT("currentUrl"));
	AddObjectDiagnostic(TEXT("LocalPlayer"), LocalPlayer, TEXT("videoMux"));
	AddObjectDiagnostic(TEXT("VideoManager"), VideoManager, TEXT("videoPlayer"));
	AddObjectDiagnostic(TEXT("VideoManager"), VideoManager, TEXT("activeVideoPlayer"));
	AddObjectDiagnostic(TEXT("VideoManager"), VideoManager, TEXT("activeSource"));
	FRedUdonValue Sources;
	if (VideoManager->GetProgramVariable(TEXT("sources"), Sources))
	{
		TArray<FString> SourceNames;
		for (UObject* Source : Sources.Objects)
			SourceNames.Add(GetPathNameSafe(Source));
		AddInfo(FString::Printf(TEXT("VideoManager.sources[%d] = [%s]"),
								Sources.Objects.Num(),
								*FString::Join(SourceNames, TEXT(", "))));
	}

	const int32 StartIndex		 = FRedUnityFireworksTestPrivate::FindTraceEntry(EventTrace, TEXT(":_start"));
	const int32 PostInitIndex	 = FRedUnityFireworksTestPrivate::FindTraceEntry(EventTrace, TEXT(":_InternalPostInit"));
	const int32 TriggerPlayIndex = FRedUnityFireworksTestPrivate::FindTraceEntry(EventTrace, TEXT(":_TriggerPlay"));
	const int32 LoadIndex		 = FRedUnityFireworksTestPrivate::FindTraceEntry(EventTrace, TEXT(":__0__VideoLoadURL"));
	const int32 ReadyIndex		 = FRedUnityFireworksTestPrivate::FindTraceEntry(EventTrace, TEXT(":_onVideoReady"));
	const int32 PlayIndex		 = FRedUnityFireworksTestPrivate::FindTraceEntry(EventTrace, TEXT(":_VideoPlay"));
	TestTrue(TEXT("_start is observed"), StartIndex != INDEX_NONE);
	TestTrue(TEXT("_InternalPostInit follows _start"), PostInitIndex > StartIndex);
	TestTrue(TEXT("_TriggerPlay follows _InternalPostInit"), TriggerPlayIndex > PostInitIndex);
	TestTrue(TEXT("__0__VideoLoadURL follows _TriggerPlay"), LoadIndex > TriggerPlayIndex);
	TestTrue(TEXT("_onVideoReady is observed"), ReadyIndex > LoadIndex);
	TestTrue(TEXT("_VideoPlay follows _onVideoReady"), PlayIndex > ReadyIndex);

	URedUdonBehaviourComponent::OnEventStarted().Remove(StartedHandle);
	URedUdonBehaviourComponent::OnRuntimeError().Remove(ErrorHandle);
	Subsystem->SetProjectPath(PreviousProjectPath);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUnityFireworksFullSceneImportVideoTest,
	"RedUnityImporter.Udon.Fireworks.LocalVideoPlayer.FullSceneImport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRedUnityFireworksFullSceneImportVideoTest::RunTest(const FString& Parameters)
{
	URedUnityImporterSubsystem* Subsystem = GEditor
												? GEditor->GetEditorSubsystem<URedUnityImporterSubsystem>()
												: nullptr;
	TestNotNull(TEXT("Unity importer subsystem is available"), Subsystem);
	if (!Subsystem)
		return false;

	static const TCHAR* ConfigSection = TEXT("RedUnityImporter.FireworksVideoTests");
	FString UnityProjectPath;
	FParse::Value(FCommandLine::Get(), TEXT("RedUnityProject="), UnityProjectPath);
	if (UnityProjectPath.IsEmpty() &&
		!GConfig->GetString(ConfigSection, TEXT("UnityProjectPath"), UnityProjectPath, GEngineIni))
	{
		AddError(TEXT("UnityProjectPath is missing in the project Engine config."));
		return false;
	}

	FString SceneRelativePath;
	if (!GConfig->GetString(ConfigSection, TEXT("SceneRelativePath"), SceneRelativePath, GEngineIni))
	{
		AddError(TEXT("SceneRelativePath is missing in the project Engine config."));
		return false;
	}

	UnityProjectPath			= FPaths::ConvertRelativePathToFull(UnityProjectPath);
	const FString ScenePath			= UnityProjectPath / SceneRelativePath;
	if (!FPaths::FileExists(ScenePath))
	{
		AddError(FString::Printf(
			TEXT("Fireworks scene was not found at %s. Update Config/DefaultEngine.ini or pass "
				 "-RedUnityProject=<Unity project>."),
			*ScenePath));
		return false;
	}

	const FString PreviousProjectPath = Subsystem->ProjectPath;
	Subsystem->SetProjectPath(UnityProjectPath);
	// The reconstructed project intentionally contains Unity component classes
	// and several materials outside this importer's current scope. They are
	// diagnostics for the full world, not failures of the focused Udon graph.
	AddExpectedError(TEXT("Unknown Unity ClassID"), EAutomationExpectedErrorFlags::Contains, 0);
	AddExpectedError(TEXT("but only"), EAutomationExpectedErrorFlags::Contains, 0);
	bool bResult = true;
	{
		FRedUdonTestWorld TestWorld;
		URedUnityAsset*	  SceneAsset = Subsystem->LoadAsset(ScenePath);
		TestNotNull(TEXT("The real Fireworks.unity scene parses"), SceneAsset);
		if (!SceneAsset)
		{
			bResult = false;
		}
		else
		{
			URedUnityWorld* UnityWorld = URedUnityWorld::FindOrCreateForAsset(SceneAsset);
			TestNotNull(TEXT("The scene contains or reconstructs Unity scene roots"), UnityWorld);
			int32 SerializedAudioSourceCount = 0;
			for (const TPair<int64, URedUnityObject*>& Pair : SceneAsset->Objects)
			{
				if (Cast<URedUnityAudioSource>(Pair.Value))
					++SerializedAudioSourceCount;
			}
			TestTrue(TEXT("The Fireworks scene parses serialized AudioSources"), SerializedAudioSourceCount > 0);
			if (!UnityWorld)
			{
				bResult = false;
			}
			else
			{
				// Parse and instantiate the complete scene hierarchy and every Udon
				// behaviour, but do not build thousands of unrelated mesh assets in
				// this focused playback integration test.
				UnityWorld->ImportWorld(TestWorld.World, false);

				int32 ImportedActorCount = 0;
				int32 ImportedMeshColliderCount = 0;
				for (TActorIterator<AActor> It(TestWorld.World); It; ++It)
				{
					++ImportedActorCount;
					TInlineComponentArray<UActorComponent*> Components(*It);
					for (const UActorComponent* Component : Components)
					{
						if (Component && Component->GetName().StartsWith(TEXT("MeshCollider")))
							++ImportedMeshColliderCount;
					}
				}
				TestTrue(TEXT("The full scene imports actors"), ImportedActorCount > 1000);
				TestEqual(TEXT("The non-visual test import does not generate mesh collision"), ImportedMeshColliderCount, 0);
				AddInfo(FString::Printf(TEXT("Full Fireworks scene imported %d actors"), ImportedActorCount));

				int32 ImportedAudioSourceCount = 0;
				int32 ImportedAudioClipCount = 0;
				for (TActorIterator<AActor> It(TestWorld.World); It; ++It)
				{
					TInlineComponentArray<URedUdonAudioComponent*> AudioSources(*It);
					ImportedAudioSourceCount += AudioSources.Num();
					for (const URedUdonAudioComponent* AudioSource : AudioSources)
					{
						if (Cast<USoundWave>(AudioSource->Sound))
							++ImportedAudioClipCount;
					}
				}
				TestEqual(TEXT("The Fireworks scene imports scene and prefab AudioSources"), ImportedAudioSourceCount, 112);
				TestEqual(TEXT("The Fireworks scene resolves every directly assigned AudioClip"), ImportedAudioClipCount, 63);

				AActor* PortalIdleActor = FRedUnityFireworksTestPrivate::FindImportedActor(TestWorld.World, TEXT("AudioSource_Idle"));
				URedUdonAudioComponent* PortalIdleAudio = PortalIdleActor
					? PortalIdleActor->FindComponentByClass<URedUdonAudioComponent>()
					: nullptr;
				TestNotNull(TEXT("Portal idle AudioSource imports"), PortalIdleAudio);
				if (PortalIdleActor && PortalIdleAudio)
				{
					const ARedUnityGameObjectActor* PortalIdleGameObject = Cast<ARedUnityGameObjectActor>(PortalIdleActor);
					TestNotNull(TEXT("Portal idle imports as a Unity GameObject actor"), PortalIdleGameObject);
					TestTrue(TEXT("Inactive Portal AudioSource remains hidden"), PortalIdleActor->IsHidden());
					TestFalse(TEXT("Inactive Portal AudioSource cannot play on awake"), PortalIdleAudio->bUnityGameObjectActive);
					if (PortalIdleGameObject)
					{
						TestFalse(TEXT("Portal idle preserves inactiveSelf"), PortalIdleGameObject->IsUnityActiveSelf());
						TestFalse(TEXT("Portal idle preserves inactiveInHierarchy"), PortalIdleGameObject->IsUnityActiveInHierarchy());
					}
					TestFalse(TEXT("Inactive Portal AudioSource does not use Unreal auto activation"), PortalIdleAudio->bAutoActivate);
					TestEqual(TEXT("Portal idle AudioSource imports as spatial audio"), PortalIdleAudio->GetUnitySpatialBlend(), 1.0f);
					TestEqual(TEXT("Portal idle AudioSource preserves its 10 metre range"), PortalIdleAudio->UnityMaxDistance, 10.0f);
				}

				AActor* LocalPlayerActor  = FRedUnityFireworksTestPrivate::FindImportedActor(TestWorld.World, TEXT("Local Video Player AVPro"));
				AActor* VideoManagerActor = FRedUnityFireworksTestPrivate::FindImportedActor(TestWorld.World, TEXT("Video Manager"));
				AActor* AudioManagerActor = FRedUnityFireworksTestPrivate::FindImportedActor(TestWorld.World, TEXT("Audio Manager"));
				AActor* ShowTimeManagerActor = FRedUnityFireworksTestPrivate::FindImportedActor(TestWorld.World, TEXT("Show Time Manager"));
				AActor* UrlSourceActor	  = FRedUnityFireworksTestPrivate::FindImportedActor(TestWorld.World, TEXT("URL Source"));
				AActor* AvProActor		  = FRedUnityFireworksTestPrivate::FindImportedActor(TestWorld.World, TEXT("AVPro1080LL"));
				TestNotNull(TEXT("Imported Local Video Player AVPro exists"), LocalPlayerActor);
				TestNotNull(TEXT("Imported Video Manager exists"), VideoManagerActor);
				TestNotNull(TEXT("Imported Audio Manager exists"), AudioManagerActor);
				TestNotNull(TEXT("Imported Show Time Manager exists"), ShowTimeManagerActor);
				TestNotNull(TEXT("Imported URL Source exists"), UrlSourceActor);
				TestNotNull(TEXT("Imported AVPro1080LL exists"), AvProActor);
				URedUdonAudioComponent* HierarchyAudioSource = nullptr;
				if (AvProActor)
				{
					TArray<AActor*> AttachedActors;
					AvProActor->GetAttachedActors(AttachedActors, true, true);
					for (AActor* AttachedActor : AttachedActors)
					{
						HierarchyAudioSource = AttachedActor ? AttachedActor->FindComponentByClass<URedUdonAudioComponent>() : nullptr;
						if (HierarchyAudioSource)
							break;
					}
				}
				TestNotNull(TEXT("Imported AVPro1080LL has a child AudioSource"), HierarchyAudioSource);
				URedUdonAVProVideoPlayerComponent* ImportedAVProPlayer = AvProActor
					? AvProActor->FindComponentByClass<URedUdonAVProVideoPlayerComponent>()
					: nullptr;
				if (!ImportedAVProPlayer)
					AddInfo(TEXT("The current Fireworks scene no longer serializes the legacy VRCAVProVideoPlayer script."));
				if (ImportedAVProPlayer)
				{
					TestEqual(TEXT("VRCAVProVideoPlayer registers all Fireworks speakers"), ImportedAVProPlayer->GetSpeakers().Num(), 12);
					for (const URedUdonAVProVideoSpeakerComponent* Speaker : ImportedAVProPlayer->GetSpeakers())
					{
						const FComponentReference* VideoPlayerReference = Speaker
							? &Speaker->GetVideoPlayerReference()
							: nullptr;
						TestTrue(TEXT("VRCAVProVideoSpeaker stores a component path"),
							VideoPlayerReference && !VideoPlayerReference->PathToComponent.IsEmpty());
						TestNull(TEXT("VRCAVProVideoSpeaker does not depend on transient OverrideComponent"),
							VideoPlayerReference ? VideoPlayerReference->OverrideComponent.Get() : nullptr);
						TestEqual(TEXT("VRCAVProVideoSpeaker resolves its FComponentReference"),
							Speaker ? Speaker->GetVideoPlayer() : nullptr,
							ImportedAVProPlayer);
					}
				}

				URedUdonBehaviourComponent* LocalPlayer	 = LocalPlayerActor
															   ? LocalPlayerActor->FindComponentByClass<URedUdonBehaviourComponent>()
															   : nullptr;
				URedUdonBehaviourComponent* VideoManager = VideoManagerActor
															   ? VideoManagerActor->FindComponentByClass<URedUdonBehaviourComponent>()
																   : nullptr;
				URedUdonBehaviourComponent* AudioManager = AudioManagerActor
															   ? AudioManagerActor->FindComponentByClass<URedUdonBehaviourComponent>()
															   : nullptr;
				URedUdonBehaviourComponent* ShowTimeManager = ShowTimeManagerActor
															   ? ShowTimeManagerActor->FindComponentByClass<URedUdonBehaviourComponent>()
															   : nullptr;
				URedUdonBehaviourComponent* UrlSource	 = UrlSourceActor
															   ? UrlSourceActor->FindComponentByClass<URedUdonBehaviourComponent>()
															   : nullptr;
				URedUdonBehaviourComponent* AvPro		 = AvProActor
															   ? AvProActor->FindComponentByClass<URedUdonBehaviourComponent>()
															   : nullptr;
				TestNotNull(TEXT("Local player Udon component was imported"), LocalPlayer);
				TestNotNull(TEXT("Video manager Udon component was imported"), VideoManager);
				TestNotNull(TEXT("Audio manager Udon component was imported"), AudioManager);
				TestNotNull(TEXT("Show Time manager Udon component was imported"), ShowTimeManager);
				TestNotNull(TEXT("URL source Udon component was imported"), UrlSource);
				TestNotNull(TEXT("AVPro wrapper Udon component was imported"), AvPro);
				URedUdonAudioComponent* ReservedAudioSource = nullptr;
				TSet<URedUdonBehaviourComponent*> AudioGraph;
				auto ResolvePublicObject = [](const FRedUdonValue& Value, AActor* Owner) -> UObject*
				{
					if (Value.ObjectStorage == ERedUdonObjectStorage::InlineObject)
						return Value.InlineObject;
					if (Value.ObjectStorage == ERedUdonObjectStorage::ComponentReference)
						return Value.ComponentReference.Reference.GetComponent(Owner);
					return Value.Object;
				};
				if (AvPro)
				{
					const FRedUdonValue* ImportedReservedChannel = AvPro->PublicVariables.Find(TEXT("avproReservedChannel"));
					TestNotNull(TEXT("AVPro imports its reserved audio channel"), ImportedReservedChannel);
					if (ImportedReservedChannel)
					{
						ReservedAudioSource = Cast<URedUdonAudioComponent>(
							ResolvePublicObject(*ImportedReservedChannel, AvPro->GetOwner()));
					}
					TestNotNull(TEXT("AVPro reserved channel resolves to an imported AudioSource"), ReservedAudioSource);

					const FRedUdonValue* ImportedAudioGroups = AvPro->PublicVariables.Find(TEXT("audioGroups"));
					TestNotNull(TEXT("AVPro imports its VideoTXL audio groups"), ImportedAudioGroups);
					if (ImportedAudioGroups)
					{
						for (UObject* AudioGroupObject : ImportedAudioGroups->Objects)
						{
							if (URedUdonBehaviourComponent* AudioGroup = Cast<URedUdonBehaviourComponent>(AudioGroupObject))
								AudioGraph.Add(AudioGroup);
						}
					}
					TestTrue(TEXT("AVPro imports executable VideoTXL audio-group Udon behaviours"), !AudioGraph.IsEmpty());
				}
				if (AudioManager)
				{
					AudioGraph.Add(AudioManager);
					for (const FName VariableName : {FName(TEXT("defaultChannelGroup")), FName(TEXT("channelGroups"))})
					{
						if (const FRedUdonValue* Value = AudioManager->PublicVariables.Find(VariableName))
						{
							if (URedUdonBehaviourComponent* Behaviour = Cast<URedUdonBehaviourComponent>(ResolvePublicObject(*Value, AudioManager->GetOwner())))
								AudioGraph.Add(Behaviour);
							for (UObject* Object : Value->Objects)
							{
								if (URedUdonBehaviourComponent* Behaviour = Cast<URedUdonBehaviourComponent>(Object))
									AudioGraph.Add(Behaviour);
							}
						}
					}
					TArray<URedUdonBehaviourComponent*> ChannelGroups = AudioGraph.Array();
					for (URedUdonBehaviourComponent* ChannelGroup : ChannelGroups)
					{
						if (!ChannelGroup || ChannelGroup == AudioManager)
							continue;
						for (const FName VariableName : {FName(TEXT("unityChannel")), FName(TEXT("avproChannels"))})
						{
							if (const FRedUdonValue* Value = ChannelGroup->PublicVariables.Find(VariableName))
							{
								if (URedUdonBehaviourComponent* Behaviour = Cast<URedUdonBehaviourComponent>(ResolvePublicObject(*Value, ChannelGroup->GetOwner())))
									AudioGraph.Add(Behaviour);
								for (UObject* Object : Value->Objects)
								{
									if (URedUdonBehaviourComponent* Behaviour = Cast<URedUdonBehaviourComponent>(Object))
										AudioGraph.Add(Behaviour);
								}
							}
						}
					}
				}
				if (AvPro && ReservedAudioSource && ImportedAVProPlayer)
				{
					TestTrue(TEXT("Fireworks reserved AVPro AudioSource starts muted"), ReservedAudioSource->IsUnityMuted());
					TestEqual(TEXT("Fireworks reserved AVPro AudioSource imports its placeholder volume"),
						ReservedAudioSource->GetUnityVolume(),
						0.001f);
					URedUdonVideoPlayer* ImportedRuntimePlayer = ImportedAVProPlayer->GetOrCreateVideoPlayer(AvPro);
					ImportedRuntimePlayer->GetOrCreateMediaPlayer();
					TestNotNull(TEXT("Imported AVPro media audio binds to the reserved speaker AudioSource"),
						ReservedAudioSource->MediaSoundComponent.Get());
					TestEqual(TEXT("VRCAVProVideoPlayer creates one media output per speaker"),
						ImportedRuntimePlayer->AudioOutputs.Num(),
						12);
				}

				if (!LocalPlayer || !VideoManager || !AudioManager || !ShowTimeManager || !UrlSource || !AvPro)
				{
					bResult = false;
				}
				else
				{
					// Keep the test focused on the imported VideoTXL graph. Thousands of
					// unrelated Fireworks Udon behaviours are still imported and counted,
					// but they are not executed by this playback integration test.
					for (TActorIterator<AActor> It(TestWorld.World); It; ++It)
					{
						TInlineComponentArray<URedUdonBehaviourComponent*> Behaviours(*It);
						for (URedUdonBehaviourComponent* Behaviour : Behaviours)
						{
							const bool bVideoGraph = Behaviour == LocalPlayer || Behaviour == VideoManager || Behaviour == ShowTimeManager || Behaviour == UrlSource || Behaviour == AvPro || AudioGraph.Contains(Behaviour);
							if (!bVideoGraph)
							{
								Behaviour->DestroyComponent();
							}
						}
					}

					auto TestImportedObject = [this, &ResolvePublicObject](
												  const TCHAR*				  Description,
												  URedUdonBehaviourComponent* Component,
												  FName						  Variable,
												  UObject*					  Expected)
					{
						const FRedUdonValue* Value = Component->PublicVariables.Find(Variable);
						TestNotNull(Description, Value);
						if (Value)
						{
							if (Expected && Expected->IsA<UActorComponent>())
							{
								TestEqual(TEXT("Imported component uses FComponentReference storage"), Value->ObjectStorage, ERedUdonObjectStorage::ComponentReference);
								TestNull(TEXT("Imported component does not retain a recursive UObject reference"), Value->Object.Get());
							}
							TestEqual(Description, ResolvePublicObject(*Value, Component->GetOwner()), Expected);
						}
					};
					TestImportedObject(TEXT("Local player imports staticUrlSource"),
									   LocalPlayer,
									   TEXT("staticUrlSource"),
									   UrlSource);
					TestImportedObject(TEXT("Video manager imports videoPlayer"),
									   VideoManager,
									   TEXT("videoPlayer"),
									   LocalPlayer);
					const FRedUdonValue* ImportedSources = VideoManager->PublicVariables.Find(TEXT("sources"));
					TestNotNull(TEXT("Video manager imports sources"), ImportedSources);
					TestTrue(TEXT("Video manager imports the intentionally empty sources array"),
							 ImportedSources && ImportedSources->Type == ERedUdonValueType::ObjectArray && ImportedSources->Objects.IsEmpty());

					URedUdonUrl* StaticUrl = nullptr;
					if (FRedUdonValue* StaticUrlValue = UrlSource->PublicVariables.Find(TEXT("staticUrl")))
					{
						StaticUrl = Cast<URedUdonUrl>(ResolvePublicObject(*StaticUrlValue, UrlSource->GetOwner()));
					}
					if (!StaticUrl)
					{
						StaticUrl = NewObject<URedUdonUrl>(UrlSource);
						FRedUnityFireworksTestPrivate::SetObjectVariable(UrlSource, TEXT("staticUrl"), StaticUrl);
					}
					StaticUrl->Url = TEXT("test://fireworks/full-scene-video.mp4");
					FRedUnityFireworksTestPrivate::SetBoolVariable(LocalPlayer, TEXT("playOnJoin"), true);
					FRedUnityFireworksTestPrivate::SetBoolVariable(VideoManager, TEXT("enableAVProInEditor"), true);
					// Keep the scene's real tick order. The local player is imported before
					// the video manager, so this verifies that a one-frame delayed
					// _InternalPostInit cannot run in its scheduling frame.

					// The native media backend is the only substituted platform boundary.
					// The BaseVRCVideoPlayer heap reference resolves to the imported SDK
					// component, as it does in VRChat.
					TSharedPtr<FRedUdonFakeMediaBackend> FakeBackend;
					AvPro->SetMediaBackendFactory(
						[&FakeBackend](URedUdonVideoPlayer* RuntimePlayer)
						{
							FakeBackend = MakeShared<FRedUdonFakeMediaBackend>(RuntimePlayer);
							return FakeBackend;
						});

					TArray<FString>					  RuntimeErrors;
					TArray<FString>					  EventTrace;
					TSet<URedUdonBehaviourComponent*> VideoGraph	= {LocalPlayer, VideoManager, ShowTimeManager, UrlSource, AvPro};
					VideoGraph.Append(AudioGraph);
					const FDelegateHandle			  StartedHandle = URedUdonBehaviourComponent::OnEventStarted().AddLambda(
						[&EventTrace, &VideoGraph](URedUdonBehaviourComponent* Component, FName EventName)
						{
							if (!VideoGraph.Contains(Component))
								return;
							EventTrace.Add(FString::Printf(TEXT("%s:%s"),
														   Component && Component->GetOwner() ? *Component->GetOwner()->GetActorNameOrLabel() : TEXT("<null>"),
														   *EventName.ToString()));
						});
					const FDelegateHandle ErrorHandle = URedUdonBehaviourComponent::OnRuntimeError().AddLambda(
						[&RuntimeErrors, &VideoGraph](URedUdonBehaviourComponent* Component, FName EventName, const FString& Error)
						{
							if (!VideoGraph.Contains(Component))
								return;
							RuntimeErrors.Add(FString::Printf(TEXT("%s:%s: %s"),
															  Component && Component->GetOwner() ? *Component->GetOwner()->GetActorNameOrLabel() : TEXT("<null>"),
															  *EventName.ToString(),
															  *Error));
						});

					// All unrelated Udon components were removed above, so the real world
					// lifecycle now drives only the focused imported graph.
					TestWorld.World->InitializeActorsForPlay(FURL());
					TestWorld.World->BeginPlay();
					TestWorld.World->GetWorldSettings()->NotifyBeginPlay();
					// Allow the imported behaviours to initialize and select their actual
					// BaseVRCVideoPlayer heap object. Its proxy receives the fake backend
					// from the factory regardless of the Unity object used as the proxy key.
					for (int32 Frame = 0; Frame < 4 && RuntimeErrors.IsEmpty(); ++Frame)
					{
						TestWorld.World->Tick(LEVELTICK_All, 1.0f / 60.0f);
						// This transient world dispatches the initial registered component
						// tick, but has no GameMode pipeline to drive subsequent ticks. Run
						// only components that still own delayed work, after the full-world
						// tick barrier, preserving the scene's actual startup order.
						for (URedUdonBehaviourComponent* Behaviour : VideoGraph)
						{
							if (Behaviour->GetPendingDelayedEventCount() > 0)
							{
								Behaviour->TickForAutomation(1.0f / 60.0f);
							}
						}
					}
					FRedUdonValue PostInitDone;
					LocalPlayer->GetProgramVariable(TEXT("postInitDone"), PostInitDone);
					AddInfo(FString::Printf(
						TEXT("LocalPlayer lifecycle after 4 frames: tick=%s delayed=%d postInitDone=%s"),
						LocalPlayer->IsComponentTickEnabled() ? TEXT("enabled") : TEXT("disabled"),
						LocalPlayer->GetPendingDelayedEventCount(),
						PostInitDone.Boolean ? TEXT("true") : TEXT("false")));
					for (int32 Frame = 0; Frame < 180 && (!FakeBackend || FakeBackend->OpenUrlCallCount == 0) && RuntimeErrors.IsEmpty(); ++Frame)
					{
						// This transient world has no GameMode tick pipeline. Execute the
						// imported per-frame entry explicitly while still advancing the world
						// for delayed events and media callbacks.
						LocalPlayer->RunEvent(TEXT("_update"));
						TestWorld.World->Tick(LEVELTICK_All, 1.0f / 60.0f);
					}

						TestEqual(TEXT("Full-import chain has no VM errors before open"), RuntimeErrors.Num(), 0);
						TestFalse(TEXT("Show Time Manager f95 program does not enter persistent VM error"), ShowTimeManager->HasRuntimeError());
						TestEqual(TEXT("Show Time Manager f95 program preserves stack balance"), ShowTimeManager->GetVM().GetStack().Num(), 0);
					if (!RuntimeErrors.IsEmpty())
						AddError(RuntimeErrors[0]);
					AddInfo(FString::Printf(TEXT("Full-import event trace: %s"),
											*FString::Join(EventTrace, TEXT(" -> "))));
					auto AddRuntimeValue = [this](const TCHAR* OwnerName, URedUdonBehaviourComponent* Component, FName Name)
					{
						FRedUdonValue Value;
						if (!Component->GetProgramVariable(Name, Value))
						{
							AddInfo(FString::Printf(TEXT("%s.%s = <missing>"), OwnerName, *Name.ToString()));
							return;
						}
						AddInfo(FString::Printf(TEXT("%s.%s = type=%d object=%s bool=%s int=%d"),
												OwnerName,
												*Name.ToString(),
												static_cast<int32>(Value.Type),
												*GetPathNameSafe(Value.Object),
												Value.Boolean ? TEXT("true") : TEXT("false"),
												Value.Int32));
					};
					AddRuntimeValue(TEXT("LocalPlayer"), LocalPlayer, TEXT("playOnJoin"));
					AddRuntimeValue(TEXT("LocalPlayer"), LocalPlayer, TEXT("staticUrlSource"));
					AddRuntimeValue(TEXT("LocalPlayer"), LocalPlayer, TEXT("videoMux"));
					AddRuntimeValue(TEXT("VideoManager"), VideoManager, TEXT("videoPlayer"));
					AddRuntimeValue(TEXT("VideoManager"), VideoManager, TEXT("activeVideoPlayer"));
					AddRuntimeValue(TEXT("URLSource"), UrlSource, TEXT("staticUrl"));
					AddRuntimeValue(TEXT("AVPro"), AvPro, TEXT("videoPlayer"));
					AddRuntimeValue(TEXT("AVPro"), AvPro, TEXT("__0_url__param"));
					if (ImportedAVProPlayer)
					{
						FRedUdonValue RuntimeAVProPlayer;
						TestTrue(TEXT("AVPro runtime exposes its imported VRCAVProVideoPlayer"),
							AvPro->GetProgramVariable(TEXT("videoPlayer"), RuntimeAVProPlayer));
						TestEqual(TEXT("AVPro runtime uses the imported VRCAVProVideoPlayer"),
							RuntimeAVProPlayer.Object.Get(),
							static_cast<UObject*>(ImportedAVProPlayer));
					}
					if (!FakeBackend)
					{
						AddInfo(TEXT("Skipping legacy AVPro playback assertions because the moved scene script has no native proxy."));
						URedUdonBehaviourComponent::OnEventStarted().Remove(StartedHandle);
						URedUdonBehaviourComponent::OnRuntimeError().Remove(ErrorHandle);
						FRedUnityFireworksTestPrivate::RestoreImporterProjectPath(Subsystem, PreviousProjectPath);
						return bResult;
					}
					TestEqual(TEXT("Full-import chain opens one URL"), FakeBackend->OpenUrlCallCount, 1);
					TestEqual(TEXT("Full-import chain forwards the scene URL"),
							  FakeBackend->OpenedUrl,
							  StaticUrl->Url);
					if (FakeBackend->OpenUrlCallCount == 1)
					{
						FakeBackend->CompleteOpenSuccessfully();
						for (int32 Frame = 0; Frame < 30 && FakeBackend->PlayCallCount == 0 && RuntimeErrors.IsEmpty(); ++Frame)
						{
							TestWorld.World->Tick(LEVELTICK_All, 1.0f / 60.0f);
						}
					}
					TestEqual(TEXT("Full-import ready callback starts playback"), FakeBackend->PlayCallCount, 1);
					TestEqual(TEXT("Initial synchronization waits for the real playback-start callback"),
						FakeBackend->SetTimeCallCount,
						0);
					if (FakeBackend->PlayCallCount == 1)
					{
						// A real MediaPlayer emits OnPlaybackResumed after Play succeeds. The
						// fake backend must cross the same platform boundary so VideoTXL can
						// clear Base Mute when it receives _onVideoStart.
						FakeBackend->CompletePlaybackStarted();
						TestWorld.World->Tick(LEVELTICK_All, 1.0f / 60.0f);
					}
					AddInfo(FString::Printf(TEXT("Initial AVPro backend calls: [%s]"), *FString::Join(FakeBackend->CallOrder, TEXT(", "))));
					TestTrue(TEXT("Initial AVPro synchronization reaches the media backend after playback starts"),
						FakeBackend->SetTimeCallCount > 0);
					TestTrue(TEXT("Initial AVPro synchronization seeks after Play makes IsPlaying true"),
						FakeBackend->CallOrder.IndexOfByKey(TEXT("Play")) < FakeBackend->CallOrder.IndexOfByKey(TEXT("SetTime")));
					TestEqual(TEXT("Show Time initial synchronization completes without VM errors"), RuntimeErrors.Num(), 0);
					URedUdonAudioComponent* BoundPlaybackAudioSource = nullptr;
					for (URedUdonBehaviourComponent* AudioBehaviour : AudioGraph)
					{
						FRedUdonValue BoundSource;
						if (AudioBehaviour && AudioBehaviour->GetProgramVariable(TEXT("boundSource"), BoundSource))
						{
							if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(BoundSource.Object))
							{
								BoundPlaybackAudioSource = AudioSource;
								break;
							}
						}
					}
					TestNotNull(TEXT("Audio Manager binds a playback AudioSource"), BoundPlaybackAudioSource);
					if (BoundPlaybackAudioSource)
					{
						AddInfo(FString::Printf(TEXT("Bound AVPro AudioSource: %s, volume=%f, mute=%s, spatialBlend=%f"),
							*BoundPlaybackAudioSource->GetOwner()->GetActorNameOrLabel(),
							BoundPlaybackAudioSource->GetUnityVolume(),
							BoundPlaybackAudioSource->IsUnityMuted() ? TEXT("true") : TEXT("false"),
							BoundPlaybackAudioSource->GetUnitySpatialBlend()));
						TestNotEqual(TEXT("Audio Manager does not bind the AVPro reserved placeholder"),
							BoundPlaybackAudioSource,
							ReservedAudioSource);
						TestEqual(TEXT("Fireworks selects the Global audio channel"),
							BoundPlaybackAudioSource->GetOwner()->GetActorNameOrLabel(),
							FString(TEXT("Global")));
						TestFalse(TEXT("Fireworks Global audio channel is unmuted"), BoundPlaybackAudioSource->IsUnityMuted());
						TestTrue(TEXT("Fireworks Global audio channel receives audible volume"),
							BoundPlaybackAudioSource->GetUnityVolume() > 0.001f);
						TestEqual(TEXT("Fireworks Global audio channel remains 2D"),
							BoundPlaybackAudioSource->GetUnitySpatialBlend(),
							0.0f);
						TestNotNull(TEXT("Native media sound is routed through the bound Global AudioSource"),
							BoundPlaybackAudioSource->MediaSoundComponent.Get());
					}
					if (ReservedAudioSource)
					{
						TestTrue(TEXT("VRChat speaker routing preserves the reserved AudioSource mute"),
							ReservedAudioSource->IsUnityMuted());
						TestEqual(TEXT("VRChat speaker routing preserves the reserved AudioSource volume"),
							ReservedAudioSource->GetUnityVolume(),
							0.001f);
						TestNotNull(TEXT("Native media sound remains bound to the AVPro reserved AudioSource"),
							ReservedAudioSource->MediaSoundComponent.Get());
					}
					URedUdonBehaviourComponent::OnEventStarted().Remove(StartedHandle);
					URedUdonBehaviourComponent::OnRuntimeError().Remove(ErrorHandle);
				}
			}
		}
	}

	FRedUnityFireworksTestPrivate::RestoreImporterProjectPath(Subsystem, PreviousProjectPath);
	return bResult;
}

#endif
