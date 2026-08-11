#include "Udon/RedUdonAVProVideoComponents.h"

#include "Udon/RedUdonAudioComponent.h"
#include "Udon/RedUdonBehaviourComponent.h"
#include "Udon/RedUdonVideoPlayer.h"

class FRedUdonAVProChannelGenerator final : public ISoundGenerator
{
public:
	FRedUdonAVProChannelGenerator(ISoundGeneratorPtr InGenerator, int32 InChannelIndex)
		: Generator(MoveTemp(InGenerator)), ChannelIndex(FMath::Clamp(InChannelIndex, 0, 7))
	{
	}

	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override
	{
		if (!Generator || NumSamples <= 0)
		{
			return 0;
		}
		Scratch.SetNumUninitialized(NumSamples * 8);
		Generator->GetNextBuffer(Scratch.GetData(), Scratch.Num(), true);
		for (int32 FrameIndex = 0; FrameIndex < NumSamples; ++FrameIndex)
		{
			OutAudio[FrameIndex] = Scratch[FrameIndex * 8 + ChannelIndex];
		}
		return NumSamples;
	}

	virtual int32 GetDesiredNumSamplesToRenderPerCallback() const override
	{
		return Generator ? Generator->GetDesiredNumSamplesToRenderPerCallback() : 1024;
	}

	virtual void OnBeginGenerate() override
	{
		if (Generator)
		{
			Generator->OnBeginGenerate();
		}
	}

	virtual void OnEndGenerate() override
	{
		if (Generator)
		{
			Generator->OnEndGenerate();
		}
	}

	virtual bool IsFinished() const override
	{
		return !Generator || Generator->IsFinished();
	}

	virtual float GetRelativeRenderCost() const override
	{
		return Generator ? Generator->GetRelativeRenderCost() : 1.0f;
	}

	virtual int32 GetNumChannels() const override
	{
		return 1;
	}

private:
	ISoundGeneratorPtr Generator;
	TArray<float> Scratch;
	int32 ChannelIndex = 0;
};

ISoundGeneratorPtr URedUdonAVProMediaSoundComponent::CreateSoundGenerator(
	const FSoundGeneratorInitParams& InParams)
{
	if (ChannelMode == ERedUdonAVProChannelMode::StereoMix)
	{
		return Super::CreateSoundGenerator(InParams);
	}

	FSoundGeneratorInitParams SurroundParams = InParams;
	SurroundParams.NumChannels = 8;
	ISoundGeneratorPtr SurroundGenerator = Super::CreateSoundGenerator(SurroundParams);
	return MakeShared<FRedUdonAVProChannelGenerator, ESPMode::ThreadSafe>(
		MoveTemp(SurroundGenerator),
		static_cast<int32>(ChannelMode) - 1);
}

void URedUdonAVProVideoSpeakerComponent::Initialize(
	const FComponentReference& InVideoPlayerReference,
	URedUdonAudioComponent* InAudioSource,
	ERedUdonAVProChannelMode InMode)
{
	VideoPlayerReference = InVideoPlayerReference;
	AudioSource = InAudioSource;
	Mode		= InMode;
	if (IsRegistered())
	{
		AudioSource = GetOwner() ? GetOwner()->FindComponentByClass<URedUdonAudioComponent>() : InAudioSource;
		if (URedUdonAVProVideoPlayerComponent* VideoPlayer = GetVideoPlayer())
		{
			VideoPlayer->RegisterSpeaker(this);
		}
	}
}

URedUdonAVProVideoPlayerComponent* URedUdonAVProVideoSpeakerComponent::GetVideoPlayer() const
{
	return Cast<URedUdonAVProVideoPlayerComponent>(VideoPlayerReference.GetComponent(GetOwner()));
}

void URedUdonAVProVideoSpeakerComponent::OnRegister()
{
	Super::OnRegister();
	AudioSource = GetOwner() ? GetOwner()->FindComponentByClass<URedUdonAudioComponent>() : nullptr;
	if (URedUdonAVProVideoPlayerComponent* VideoPlayer = GetVideoPlayer())
	{
		VideoPlayer->RegisterSpeaker(this);
	}
}

void URedUdonAVProVideoSpeakerComponent::OnUnregister()
{
	if (URedUdonAVProVideoPlayerComponent* VideoPlayer = GetVideoPlayer())
	{
		VideoPlayer->UnregisterSpeaker(this);
	}
	AudioSource = nullptr;
	Super::OnUnregister();
}

URedUdonVideoPlayer* URedUdonAVProVideoPlayerComponent::GetOrCreateVideoPlayer(
	URedUdonBehaviourComponent* EventReceiver)
{
	if (RuntimePlayer)
	{
		RuntimePlayer->bLoop = bLoop;
		return RuntimePlayer;
	}
	if (!EventReceiver)
	{
		return nullptr;
	}

	RuntimePlayer = EventReceiver->GetOrCreateVideoPlayer(this);
	RuntimePlayer->bLoop = bLoop;
	for (URedUdonAVProVideoSpeakerComponent* Speaker : Speakers)
	{
		if (Speaker && Speaker->GetAudioSource())
		{
			RuntimePlayer->RegisterAudioOutput(Speaker->GetAudioSource(), static_cast<int32>(Speaker->Mode));
		}
	}
	return RuntimePlayer;
}

void URedUdonAVProVideoPlayerComponent::RegisterSpeaker(URedUdonAVProVideoSpeakerComponent* Speaker)
{
	if (!Speaker)
	{
		return;
	}
	Speakers.AddUnique(Speaker);
	if (RuntimePlayer && Speaker->GetAudioSource())
	{
		RuntimePlayer->RegisterAudioOutput(Speaker->GetAudioSource(), static_cast<int32>(Speaker->Mode));
	}
}

void URedUdonAVProVideoPlayerComponent::UnregisterSpeaker(URedUdonAVProVideoSpeakerComponent* Speaker)
{
	Speakers.Remove(Speaker);
}
