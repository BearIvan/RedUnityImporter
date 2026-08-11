#include "Udon/RedUdonMCPToolLibrary.h"
#include "Udon/RedUdonProgramEditor.h"

#include "Editor.h"
#include "LevelEditorSubsystem.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Udon/RedUdonAudioComponent.h"
#include "Udon/RedUdonAVProVideoComponents.h"
#include "Udon/RedUdonBehaviourComponent.h"
#include "Udon/RedUdonProgram.h"
#include "Udon/RedUdonVideoPlayer.h"
#include "UObject/UObjectIterator.h"

FString URedUdonMCPToolLibrary::WorldTypeName(const UWorld* World)
{
	if (!World)
		return TEXT("None");
	switch (World->WorldType)
	{
	case EWorldType::PIE:
		return TEXT("PIE");
	case EWorldType::Game:
		return TEXT("Game");
	case EWorldType::Editor:
		return TEXT("Editor");
	case EWorldType::EditorPreview:
		return TEXT("EditorPreview");
	case EWorldType::GamePreview:
		return TEXT("GamePreview");
	default:
		return TEXT("Other");
	}
}

FString URedUdonMCPToolLibrary::JsonString(const TSharedRef<FJsonObject>& Object)
{
	FString							Result;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Result);
	FJsonSerializer::Serialize(Object, Writer);
	return Result;
}

FString URedUdonMCPToolLibrary::ErrorResult(const FString& Error)
{
	const TSharedRef<FJsonObject> Object = MakeShared<FJsonObject>();
	Object->SetBoolField(TEXT("ok"), false);
	Object->SetStringField(TEXT("error"), Error);
	return JsonString(Object);
}

FString URedUdonMCPToolLibrary::StepResultName(ERedUdonStepResult Result)
{
	switch (Result)
	{
	case ERedUdonStepResult::Executed:
		return TEXT("Executed");
	case ERedUdonStepResult::Breakpoint:
		return TEXT("Breakpoint");
	case ERedUdonStepResult::InstructionLimit:
		return TEXT("InstructionLimit");
	case ERedUdonStepResult::Extern:
		return TEXT("Extern");
	case ERedUdonStepResult::Halted:
		return TEXT("Halted");
	case ERedUdonStepResult::Error:
		return TEXT("Error");
	default:
		return TEXT("Unknown");
	}
}

const FRedUdonValue& URedUdonMCPToolLibrary::ResolveValue(const FRedUdonValue& Value)
{
	const FRedUdonValue*			Resolved = &Value;
	TSet<const URedUdonBoxedValue*> Visited;
	while (Resolved->SharedArray && !Visited.Contains(Resolved->SharedArray))
	{
		Visited.Add(Resolved->SharedArray);
		Resolved = &Resolved->SharedArray->Value;
	}
	return *Resolved;
}

FString URedUdonMCPToolLibrary::FormatValue(const FRedUdonValue& UnresolvedValue)
{
	const FRedUdonValue& Value = ResolveValue(UnresolvedValue);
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
	{
		if (const URedUdonUrl* Url = Cast<URedUdonUrl>(Value.Object))
		{
			return FString::Printf(TEXT("%s = \"%s\""), *Url->GetPathName(), *Url->Url);
		}
		return GetPathNameSafe(Value.Object);
	}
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
		return FString::Printf(TEXT("String[%d]: [%s]"), Value.Strings.Num(), *FString::Join(Value.Strings, TEXT(", ")));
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
	{
		TArray<FString> Paths;
		for (UObject* Item : Value.Objects)
			Paths.Add(GetPathNameSafe(Item));
		return FString::Printf(TEXT("Object[%d]: [%s]"), Value.Objects.Num(), *FString::Join(Paths, TEXT(", ")));
	}
	default:
		return TEXT("<unknown>");
	}
}

FString URedUdonMCPToolLibrary::ValueTypeName(const FRedUdonValue& Value)
{
	const UEnum* Enum = StaticEnum<ERedUdonValueType>();
	return Enum ? Enum->GetNameStringByValue(static_cast<int64>(ResolveValue(Value).Type)) : TEXT("Unknown");
}

bool URedUdonMCPToolLibrary::IsUsableComponent(const URedUdonBehaviourComponent* Component)
{
	return Component && !Component->IsTemplate() && !Component->HasAnyFlags(RF_BeginDestroyed | RF_FinishDestroyed) && Component->GetWorld();
}

URedUdonBehaviourComponent* URedUdonMCPToolLibrary::ResolveComponent(const FString& Query, FString& OutError)
{
	TArray<URedUdonBehaviourComponent*> PartialMatches;
	for (TObjectIterator<URedUdonBehaviourComponent> It; It; ++It)
	{
		URedUdonBehaviourComponent* Component = *It;
		if (!IsUsableComponent(Component))
			continue;
		const FString Path		 = Component->GetPathName();
		const FString OwnerLabel = Component->GetOwner()
									   ? Component->GetOwner()->GetActorNameOrLabel()
									   : FString();
		if (Path.Equals(Query, ESearchCase::CaseSensitive))
			return Component;
		if (OwnerLabel.Equals(Query, ESearchCase::IgnoreCase) || Component->GetName().Equals(Query, ESearchCase::IgnoreCase))
		{
			PartialMatches.AddUnique(Component);
			continue;
		}
		if (Path.Contains(Query, ESearchCase::IgnoreCase) || OwnerLabel.Contains(Query, ESearchCase::IgnoreCase))
		{
			PartialMatches.AddUnique(Component);
		}
	}
	if (PartialMatches.Num() == 1)
		return PartialMatches[0];
	if (PartialMatches.IsEmpty())
	{
		OutError = FString::Printf(TEXT("No live Udon component matches '%s'. Call RedUdonListInstances first."), *Query);
	}
	else
	{
		TArray<FString> Paths;
		for (const URedUdonBehaviourComponent* Match : PartialMatches)
			Paths.Add(Match->GetPathName());
		OutError = FString::Printf(TEXT("Component query '%s' is ambiguous: %s"), *Query, *FString::Join(Paths, TEXT(", ")));
	}
	return nullptr;
}

TSharedRef<FJsonObject> URedUdonMCPToolLibrary::ComponentState(URedUdonBehaviourComponent* Component, bool bIncludeHeap, const FString& HeapFilter, int32 MaxHeapEntries)
{
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetBoolField(TEXT("ok"), true);
	Root->SetStringField(TEXT("componentPath"), Component->GetPathName());
	Root->SetStringField(TEXT("owner"), Component->GetOwner() ? Component->GetOwner()->GetActorNameOrLabel() : TEXT(""));
	Root->SetStringField(TEXT("worldType"), WorldTypeName(Component->GetWorld()));
	Root->SetStringField(TEXT("program"), GetPathNameSafe(Component->Program));
	Root->SetBoolField(TEXT("begunPlay"), Component->HasBegunPlay());
	Root->SetBoolField(TEXT("initialized"), Component->GetVM().IsInitialized());
	Root->SetBoolField(TEXT("debugging"), Component->IsDebugging());
	Root->SetBoolField(TEXT("running"), Component->GetVM().IsRunning());
	Root->SetBoolField(TEXT("tickEnabled"), Component->IsComponentTickEnabled());
	Root->SetNumberField(TEXT("pendingDelayedEvents"), Component->GetPendingDelayedEventCount());
	Root->SetNumberField(TEXT("instructionPointer"), Component->GetVM().GetInstructionPointer());
	Root->SetStringField(TEXT("instructionPointerHex"), FString::Printf(TEXT("0x%08X"), Component->GetVM().GetInstructionPointer()));
	Root->SetStringField(TEXT("status"), Component->GetVM().GetStatus());

	TArray<TSharedPtr<FJsonValue>> Breakpoints;
	if (Component->Program)
	{
		TArray<int32> SortedBreakpoints = Component->Program->GetDebugBreakpoints().Array();
		SortedBreakpoints.Sort();
		for (int32 Address : SortedBreakpoints)
			Breakpoints.Add(MakeShared<FJsonValueNumber>(Address));
	}
	Root->SetArrayField(TEXT("breakpoints"), Breakpoints);

	TMap<int32, FName> SymbolsByAddress;
	if (Component->Program)
	{
		for (const TPair<FName, int32>& Symbol : Component->Program->Symbols)
		{
			SymbolsByAddress.FindOrAdd(Symbol.Value, Symbol.Key);
		}
	}
	TArray<TSharedPtr<FJsonValue>> Stack;
	for (uint32 Address : Component->GetVM().GetStack())
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("address"), Address);
		Entry->SetStringField(TEXT("addressHex"), FString::Printf(TEXT("0x%08X"), Address));
		if (const FName* Symbol = SymbolsByAddress.Find(static_cast<int32>(Address)))
			Entry->SetStringField(TEXT("symbol"), Symbol->ToString());
		const TArray<FRedUdonValue>& Heap = Component->GetVM().GetHeap();
		if (Heap.IsValidIndex(static_cast<int32>(Address)))
			Entry->SetStringField(TEXT("value"), FormatValue(Heap[Address]));
		Stack.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Root->SetArrayField(TEXT("stackTopFirst"), Stack);

	TArray<FRedUdonEventTraceEntry> EventHistory;
	Component->GetEventHistorySnapshot(EventHistory);
	TArray<TSharedPtr<FJsonValue>> RecentEvents;
	const int32 FirstEventIndex = FMath::Max(0, EventHistory.Num() - 32);
	for (int32 EventIndex = FirstEventIndex; EventIndex < EventHistory.Num(); ++EventIndex)
	{
		const FRedUdonEventTraceEntry& Trace = EventHistory[EventIndex];
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("id"), Trace.Id);
		Entry->SetNumberField(TEXT("parentId"), Trace.ParentId);
		Entry->SetStringField(TEXT("event"), Trace.EventName.ToString());
		Entry->SetNumberField(TEXT("source"), static_cast<uint8>(Trace.Source));
		Entry->SetNumberField(TEXT("state"), static_cast<uint8>(Trace.State));
		Entry->SetStringField(TEXT("dispatcher"), Trace.DispatcherPath);
		Entry->SetStringField(TEXT("detail"), Trace.Detail);
		Entry->SetNumberField(TEXT("invocations"), Trace.InvocationCount);
		RecentEvents.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Root->SetArrayField(TEXT("recentEvents"), RecentEvents);

	if (bIncludeHeap && Component->Program)
	{
		TArray<TPair<FName, int32>> Symbols = Component->Program->Symbols.Array();
		Symbols.Sort([](const TPair<FName, int32>& A, const TPair<FName, int32>& B)
					 { return A.Value == B.Value ? A.Key.LexicalLess(B.Key) : A.Value < B.Value; });
		TArray<TSharedPtr<FJsonValue>> HeapEntries;
		const TArray<FRedUdonValue>&   Heap	 = Component->GetVM().GetHeap();
		const int32					   Limit = FMath::Clamp(MaxHeapEntries, 1, 2000);
		for (const TPair<FName, int32>& Symbol : Symbols)
		{
			if (!Heap.IsValidIndex(Symbol.Value))
				continue;
			const FString ValueText	 = FormatValue(Heap[Symbol.Value]);
			const FString SearchText = Symbol.Key.ToString() + TEXT(" ") + ValueText;
			if (!HeapFilter.IsEmpty() && !SearchText.Contains(HeapFilter, ESearchCase::IgnoreCase))
				continue;
			const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetNumberField(TEXT("address"), Symbol.Value);
			Entry->SetStringField(TEXT("addressHex"), FString::Printf(TEXT("0x%08X"), Symbol.Value));
			Entry->SetStringField(TEXT("symbol"), Symbol.Key.ToString());
			Entry->SetStringField(TEXT("type"), ValueTypeName(Heap[Symbol.Value]));
			Entry->SetStringField(TEXT("value"), ValueText);
			HeapEntries.Add(MakeShared<FJsonValueObject>(Entry));
			if (HeapEntries.Num() >= Limit)
				break;
		}
		Root->SetArrayField(TEXT("heap"), HeapEntries);
		Root->SetBoolField(TEXT("heapTruncated"), HeapEntries.Num() >= Limit);
	}
	return Root;
}

FString URedUdonMCPToolLibrary::RedUdonListInstances(const FString& NameFilter, bool bGameWorldOnly)
{
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetBoolField(TEXT("ok"), true);
	TArray<TSharedPtr<FJsonValue>> Instances;
	for (TObjectIterator<URedUdonBehaviourComponent> It; It; ++It)
	{
		URedUdonBehaviourComponent* Component = *It;
		if (!IsUsableComponent(Component))
			continue;
		if (bGameWorldOnly && !Component->GetWorld()->IsGameWorld())
			continue;
		const FString OwnerLabel = Component->GetOwner() ? Component->GetOwner()->GetActorNameOrLabel() : TEXT("");
		const FString SearchText = Component->GetPathName() + TEXT(" ") + OwnerLabel;
		if (!NameFilter.IsEmpty() && !SearchText.Contains(NameFilter, ESearchCase::IgnoreCase))
			continue;
		Instances.Add(MakeShared<FJsonValueObject>(ComponentState(Component, false, FString(), 1)));
	}
	Root->SetNumberField(TEXT("count"), Instances.Num());
	Root->SetArrayField(TEXT("instances"), Instances);
	return JsonString(Root);
}

FString URedUdonMCPToolLibrary::RedUdonGetState(const FString& ComponentPath, const FString& HeapFilter, int32 MaxHeapEntries)
{
	FString						Error;
	URedUdonBehaviourComponent* Component = ResolveComponent(ComponentPath, Error);
	return Component ? JsonString(ComponentState(Component, true, HeapFilter, MaxHeapEntries)) : ErrorResult(Error);
}

FString URedUdonMCPToolLibrary::RedUdonGetMediaPlayers(const FString& ComponentPath)
{
	FString						Error;
	URedUdonBehaviourComponent* Component = ResolveComponent(ComponentPath, Error);
	if (!Component)
		return ErrorResult(Error);

	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetBoolField(TEXT("ok"), true);
	Root->SetStringField(TEXT("componentPath"), Component->GetPathName());
	TArray<TSharedPtr<FJsonValue>> Players;
	for (const TPair<TObjectPtr<UObject>, TObjectPtr<URedUdonVideoPlayer>>& Pair : Component->GetVideoPlayers())
	{
		URedUdonVideoPlayer* Player = Pair.Value.Get();
		if (!Player)
			continue;
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("sourceObject"), GetPathNameSafe(Pair.Key.Get()));
		Entry->SetStringField(TEXT("playerObject"), Player->GetPathName());
		Entry->SetStringField(TEXT("lastLoadedUrl"), Player->LastLoadedUrl);
		Entry->SetBoolField(TEXT("ready"), Player->IsReady());
		Entry->SetBoolField(TEXT("playing"), Player->IsPlaying());
		Entry->SetBoolField(TEXT("loop"), Player->bLoop);
		Entry->SetBoolField(TEXT("automaticResync"), Player->bEnableAutomaticResync);
		Entry->SetNumberField(TEXT("time"), Player->GetTime());
		Entry->SetNumberField(TEXT("duration"), Player->GetDuration());
		UMediaPlayer* MediaPlayer = Player->GetMediaPlayer();
		Entry->SetNumberField(TEXT("audioTrackCount"),
			MediaPlayer ? MediaPlayer->GetNumTracks(EMediaPlayerTrack::Audio) : 0);
		Entry->SetNumberField(TEXT("selectedAudioTrack"),
			MediaPlayer ? MediaPlayer->GetSelectedTrack(EMediaPlayerTrack::Audio) : INDEX_NONE);
		const int32 SelectedAudioTrack = MediaPlayer
			? MediaPlayer->GetSelectedTrack(EMediaPlayerTrack::Audio)
			: INDEX_NONE;
		const int32 SelectedAudioFormat = MediaPlayer && SelectedAudioTrack != INDEX_NONE
			? MediaPlayer->GetTrackFormat(EMediaPlayerTrack::Audio, SelectedAudioTrack)
			: INDEX_NONE;
		Entry->SetNumberField(TEXT("audioChannels"),
			MediaPlayer && SelectedAudioTrack != INDEX_NONE && SelectedAudioFormat != INDEX_NONE
				? MediaPlayer->GetAudioTrackChannels(SelectedAudioTrack, SelectedAudioFormat)
				: 0);
		Entry->SetNumberField(TEXT("audioSampleRate"),
			MediaPlayer && SelectedAudioTrack != INDEX_NONE && SelectedAudioFormat != INDEX_NONE
				? MediaPlayer->GetAudioTrackSampleRate(SelectedAudioTrack, SelectedAudioFormat)
				: 0);
		Entry->SetStringField(TEXT("audioCodec"),
			MediaPlayer && SelectedAudioTrack != INDEX_NONE && SelectedAudioFormat != INDEX_NONE
				? MediaPlayer->GetAudioTrackType(SelectedAudioTrack, SelectedAudioFormat)
				: TEXT(""));
		TArray<TSharedPtr<FJsonValue>> AudioOutputs;
		for (const TPair<TObjectPtr<URedUdonAudioComponent>, TObjectPtr<UMediaSoundComponent>>& OutputPair : Player->AudioOutputs)
		{
			URedUdonAudioComponent* AudioSource = OutputPair.Key.Get();
			UMediaSoundComponent* MediaSound = OutputPair.Value.Get();
			const TSharedRef<FJsonObject> AudioEntry = MakeShared<FJsonObject>();
			AudioEntry->SetStringField(TEXT("audioSource"), GetPathNameSafe(AudioSource));
			AudioEntry->SetStringField(TEXT("owner"),
				AudioSource && AudioSource->GetOwner() ? AudioSource->GetOwner()->GetActorNameOrLabel() : TEXT(""));
			AudioEntry->SetBoolField(TEXT("unityEnabled"), AudioSource && AudioSource->bUnityEnabled);
			AudioEntry->SetBoolField(TEXT("unityMuted"), AudioSource && AudioSource->IsUnityMuted());
			AudioEntry->SetNumberField(TEXT("unityVolume"), AudioSource ? AudioSource->GetUnityVolume() : 0.0f);
			AudioEntry->SetNumberField(TEXT("effectiveVolume"),
				AudioSource && !AudioSource->IsUnityMuted() ? AudioSource->GetUnityVolume() : 0.0f);
			AudioEntry->SetStringField(TEXT("mediaSound"), GetPathNameSafe(MediaSound));
			if (const URedUdonAVProMediaSoundComponent* AVProSound = Cast<URedUdonAVProMediaSoundComponent>(MediaSound))
				AudioEntry->SetNumberField(TEXT("channelMode"), static_cast<int32>(AVProSound->ChannelMode));
			AudioEntry->SetBoolField(TEXT("registered"), MediaSound && MediaSound->IsRegistered());
			AudioEntry->SetBoolField(TEXT("active"), MediaSound && MediaSound->IsActive());
			AudioEntry->SetBoolField(TEXT("generatingAudio"), MediaSound && MediaSound->IsPlaying());
			AudioEntry->SetBoolField(TEXT("mediaPlayerMatches"),
				MediaSound && MediaSound->GetMediaPlayer() == MediaPlayer);
			AudioEntry->SetNumberField(TEXT("envelope"), MediaSound ? MediaSound->GetEnvelopeValue() : 0.0f);
			AudioOutputs.Add(MakeShared<FJsonValueObject>(AudioEntry));
		}
		Entry->SetNumberField(TEXT("audioOutputCount"), AudioOutputs.Num());
		Entry->SetArrayField(TEXT("audioOutputs"), AudioOutputs);
		Players.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Root->SetNumberField(TEXT("count"), Players.Num());
	Root->SetArrayField(TEXT("players"), Players);
	TArray<TSharedPtr<FJsonValue>> FireplaceSources;
	for (TObjectIterator<URedUdonAudioComponent> It; It; ++It)
	{
		URedUdonAudioComponent* AudioSource = *It;
		if (!AudioSource || AudioSource->GetWorld() != Component->GetWorld() ||
			!GetNameSafe(AudioSource->Sound).Contains(TEXT("Fireplace"), ESearchCase::IgnoreCase))
		{
			continue;
		}
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("audioSource"), AudioSource->GetPathName());
		Entry->SetStringField(TEXT("owner"), AudioSource->GetOwner() ? AudioSource->GetOwner()->GetActorNameOrLabel() : TEXT(""));
		Entry->SetBoolField(TEXT("playing"), AudioSource->IsPlaying());
		Entry->SetBoolField(TEXT("spatialized"), AudioSource->bAllowSpatialization);
		Entry->SetNumberField(TEXT("spatialBlend"), AudioSource->GetUnitySpatialBlend());
		Entry->SetNumberField(TEXT("maxDistance"), AudioSource->UnityMaxDistance);
		FireplaceSources.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Root->SetArrayField(TEXT("fireplaceSources"), FireplaceSources);
	return JsonString(Root);
}

FString URedUdonMCPToolLibrary::RedUdonSetBreakpoints(const FString& ComponentPath, const FString& Addresses)
{
	FString						Error;
	URedUdonBehaviourComponent* Component = ResolveComponent(ComponentPath, Error);
	if (!Component)
		return ErrorResult(Error);
	if (!Component->Program)
		return ErrorResult(TEXT("The component has no Udon program."));
	TSet<int32> Breakpoints;
	FString		NormalizedAddresses = Addresses;
	NormalizedAddresses.ReplaceInline(TEXT(","), TEXT(" "));
	NormalizedAddresses.ReplaceInline(TEXT(";"), TEXT(" "));
	TArray<FString> AddressTokens;
	NormalizedAddresses.ParseIntoArrayWS(AddressTokens);
	for (const FString& AddressToken : AddressTokens)
	{
		TCHAR*		ParseEnd	  = nullptr;
		const int64 ParsedAddress = FCString::Strtoi64(*AddressToken, &ParseEnd, 0);
		if (ParseEnd == *AddressToken || (ParseEnd && *ParseEnd != 0) || ParsedAddress < 0 || ParsedAddress > MAX_int32)
		{
			return ErrorResult(FString::Printf(TEXT("'%s' is not a valid non-negative instruction address."), *AddressToken));
		}
		const int32 Address = static_cast<int32>(ParsedAddress);
		if (!Component->Program->Instructions.ContainsByPredicate([Address](const FRedUdonInstruction& Instruction)
																  { return Instruction.Address == Address; }))
		{
			return ErrorResult(FString::Printf(TEXT("0x%08X is not an instruction address in this program."), Address));
		}
		Breakpoints.Add(Address);
	}
	Component->Program->SetMCPDebugBreakpoints(Breakpoints);
	FRedUdonProgramEditor::RefreshOpenEditorsForProgram(Component->Program);
	return JsonString(ComponentState(Component, false, FString(), 1));
}

FString URedUdonMCPToolLibrary::RedUdonBeginEvent(const FString& ComponentPath, const FString& EventName)
{
	FString						Error;
	URedUdonBehaviourComponent* Component = ResolveComponent(ComponentPath, Error);
	if (!Component)
		return ErrorResult(Error);
	if (!Component->BeginDebugEvent(FName(EventName)))
		return ErrorResult(FString::Printf(TEXT("Failed to begin Udon event '%s'."), *EventName));
	if (GEditor && GEditor->SetPIEWorldsPaused(true))
		GEditor->PlaySessionPaused();
	return JsonString(ComponentState(Component, false, FString(), 1));
}

FString URedUdonMCPToolLibrary::RedUdonStep(const FString& ComponentPath)
{
	FString						Error;
	URedUdonBehaviourComponent* Component = ResolveComponent(ComponentPath, Error);
	if (!Component)
		return ErrorResult(Error);
	const ERedUdonStepResult	  Result = Component->DebugStep();
	const TSharedRef<FJsonObject> State	 = ComponentState(Component, false, FString(), 1);
	State->SetStringField(TEXT("stepResult"), StepResultName(Result));
	return JsonString(State);
}

FString URedUdonMCPToolLibrary::RedUdonContinue(const FString& ComponentPath)
{
	FString						Error;
	URedUdonBehaviourComponent* Component = ResolveComponent(ComponentPath, Error);
	if (!Component)
		return ErrorResult(Error);
	const TSet<int32>		 EmptyBreakpoints;
	const TSet<int32>&		 Breakpoints = Component->Program ? Component->Program->GetDebugBreakpoints() : EmptyBreakpoints;
	const ERedUdonStepResult Result		 = Component->DebugContinue(Breakpoints);
	if ((Result == ERedUdonStepResult::Halted || Result == ERedUdonStepResult::Error) && GEditor)
	{
		if (GEditor->SetPIEWorldsPaused(false))
			GEditor->PlaySessionResumed();
	}
	const TSharedRef<FJsonObject> State = ComponentState(Component, false, FString(), 1);
	State->SetStringField(TEXT("stepResult"), StepResultName(Result));
	return JsonString(State);
}

FString URedUdonMCPToolLibrary::RedUdonStopDebugging(const FString& ComponentPath)
{
	FString						Error;
	URedUdonBehaviourComponent* Component = ResolveComponent(ComponentPath, Error);
	if (!Component)
		return ErrorResult(Error);
	Component->StopDebugging();
	if (GEditor && GEditor->SetPIEWorldsPaused(false))
		GEditor->PlaySessionResumed();
	return JsonString(ComponentState(Component, false, FString(), 1));
}

FString URedUdonMCPToolLibrary::RedUdonSendCustomEvent(const FString& ComponentPath, const FString& EventName)
{
	FString						Error;
	URedUdonBehaviourComponent* Component = ResolveComponent(ComponentPath, Error);
	if (!Component)
		return ErrorResult(Error);
	const bool					  bSent = Component->SendCustomEvent(FName(EventName));
	const TSharedRef<FJsonObject> State = ComponentState(Component, false, FString(), 1);
	State->SetBoolField(TEXT("sent"), bSent);
	return JsonString(State);
}

FString URedUdonMCPToolLibrary::RedUdonStartPIE()
{
	if (!GEditor)
		return ErrorResult(TEXT("GEditor is not available."));
	ULevelEditorSubsystem* LevelEditor = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>();
	if (!LevelEditor)
		return ErrorResult(TEXT("LevelEditorSubsystem is not available."));
	if (LevelEditor->IsInPlayInEditor())
		return ErrorResult(TEXT("A PIE session is already running."));
	LevelEditor->EditorRequestBeginPlay();
	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetBoolField(TEXT("ok"), true);
	Result->SetStringField(TEXT("status"), TEXT("PIE start requested"));
	return JsonString(Result);
}

FString URedUdonMCPToolLibrary::RedUdonStopPIE()
{
	if (!GEditor)
		return ErrorResult(TEXT("GEditor is not available."));
	ULevelEditorSubsystem* LevelEditor = GEditor->GetEditorSubsystem<ULevelEditorSubsystem>();
	if (!LevelEditor || !LevelEditor->IsInPlayInEditor())
		return ErrorResult(TEXT("No PIE session is running."));
	LevelEditor->EditorRequestEndPlay();
	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetBoolField(TEXT("ok"), true);
	Result->SetStringField(TEXT("status"), TEXT("PIE stop requested"));
	return JsonString(Result);
}

FString URedUdonMCPToolLibrary::RedUdonSetPIEPaused(bool bPaused)
{
	if (!GEditor || !GEditor->PlayWorld)
		return ErrorResult(TEXT("No PIE session is running."));
	if (GEditor->SetPIEWorldsPaused(bPaused))
	{
		if (bPaused)
			GEditor->PlaySessionPaused();
		else
			GEditor->PlaySessionResumed();
	}
	const TSharedRef<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetBoolField(TEXT("ok"), true);
	Result->SetBoolField(TEXT("paused"), bPaused);
	return JsonString(Result);
}
