#include "Udon/RedUdonVideoPlayer.h"

#include "MediaSoundComponent.h"
#include "GameFramework/Actor.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "Udon/RedUdonAVProVideoComponents.h"
#include "Udon/RedUdonAudioComponent.h"
#include "Udon/RedUdonBehaviourComponent.h"
#include "Udon/RedUdonProgram.h"
#include "UObject/UObjectIterator.h"

const FName URedUdonVideoPlayer::NAME_UdonVideoReady = TEXT("_onVideoReady");
const FName URedUdonVideoPlayer::NAME_UdonVideoStart = TEXT("_onVideoStart");
const FName URedUdonVideoPlayer::NAME_UdonVideoEnd	 = TEXT("_onVideoEnd");
const FName URedUdonVideoPlayer::NAME_UdonVideoError = TEXT("_onVideoError");
const FName URedUdonVideoPlayer::NAME_UdonVideoLoop	 = TEXT("_onVideoLoop");
const FName URedUdonVideoPlayer::NAME_UdonVideoPlay	 = TEXT("OnVideoPlay");
const FName URedUdonVideoPlayer::NAME_UdonVideoPause = TEXT("OnVideoPause");

class URedUdonVideoPlayer::FUnrealMediaBackend final : public IRedUdonMediaBackend
{
public:
	explicit FUnrealMediaBackend(URedUdonVideoPlayer* InOwner)
		: Owner(InOwner)
	{
	}

	virtual bool OpenUrl(const FString& Url) override
	{
		return Owner.IsValid() && Owner->GetOrCreateMediaPlayer()->OpenUrl(Url);
	}

	virtual bool Play() override
	{
		return Owner.IsValid() && Owner->GetOrCreateMediaPlayer()->Play();
	}

	virtual bool Pause() override
	{
		return Owner.IsValid() && Owner->GetOrCreateMediaPlayer()->Pause();
	}

	virtual void Stop() override
	{
		if (Owner.IsValid())
		{
			UMediaPlayer* Player = Owner->GetOrCreateMediaPlayer();
			Player->Rewind();
			Player->Pause();
		}
	}

	virtual bool IsPlaying() const override
	{
		return Owner.IsValid() && Owner->GetMediaPlayer() && Owner->GetMediaPlayer()->IsPlaying();
	}

	virtual bool IsReady() const override
	{
		return Owner.IsValid() && Owner->GetMediaPlayer() && Owner->GetMediaPlayer()->IsReady();
	}

	virtual float GetDuration() const override
	{
		return Owner.IsValid() && Owner->GetMediaPlayer()
				   ? static_cast<float>(Owner->GetMediaPlayer()->GetDuration().GetTotalSeconds())
				   : 0.0f;
	}

	virtual float GetTime() const override
	{
		return Owner.IsValid() && Owner->GetMediaPlayer()
				   ? static_cast<float>(Owner->GetMediaPlayer()->GetTime().GetTotalSeconds())
				   : 0.0f;
	}

	virtual bool SetTime(float TimeSeconds) override
	{
		return Owner.IsValid() && Owner->GetOrCreateMediaPlayer()->Seek(FTimespan::FromSeconds(FMath::Max(0.0f, TimeSeconds)));
	}

	virtual void SetLooping(bool bLooping) override
	{
		if (Owner.IsValid())
			Owner->GetOrCreateMediaPlayer()->SetLooping(bLooping);
	}

private:
	TWeakObjectPtr<URedUdonVideoPlayer> Owner;
};

void URedUdonVideoPlayer::Initialize(URedUdonBehaviourComponent* InEventReceiver)
{
	EventReceiver = InEventReceiver;
}

void URedUdonVideoPlayer::SetMediaBackend(TSharedPtr<IRedUdonMediaBackend> InBackend)
{
	MediaBackend = MoveTemp(InBackend);
	if (MediaBackend)
		MediaBackend->SetLooping(bLoop);
}

IRedUdonMediaBackend& URedUdonVideoPlayer::GetOrCreateMediaBackend()
{
	if (!MediaBackend)
	{
		MediaBackend = MakeShared<FUnrealMediaBackend>(this);
	}
	return *MediaBackend;
}

bool URedUdonVideoPlayer::OpenUrl(const FString& Url)
{
	LastLoadedUrl		 = Url;
	bStartedCurrentMedia = false;
	bInitialAutomaticResyncRequested = false;
	return GetOrCreateMediaBackend().OpenUrl(Url);
}

bool URedUdonVideoPlayer::Play()
{
	return GetOrCreateMediaBackend().Play();
}
bool  URedUdonVideoPlayer::Pause() { return GetOrCreateMediaBackend().Pause(); }
void  URedUdonVideoPlayer::Stop() { GetOrCreateMediaBackend().Stop(); }
bool  URedUdonVideoPlayer::IsPlaying() { return GetOrCreateMediaBackend().IsPlaying(); }
bool  URedUdonVideoPlayer::IsReady() { return GetOrCreateMediaBackend().IsReady(); }
float URedUdonVideoPlayer::GetDuration() { return GetOrCreateMediaBackend().GetDuration(); }
float URedUdonVideoPlayer::GetTime() { return GetOrCreateMediaBackend().GetTime(); }
bool URedUdonVideoPlayer::SetTime(float TimeSeconds)
{
	return GetOrCreateMediaBackend().SetTime(TimeSeconds);
}
void  URedUdonVideoPlayer::SetLooping(bool bLooping)
{
	bLoop = bLooping;
	GetOrCreateMediaBackend().SetLooping(bLooping);
}

void URedUdonVideoPlayer::RegisterAudioOutput(URedUdonAudioComponent* AudioSource, int32 ChannelMode)
{
	if (!AudioSource)
	{
		return;
	}
	PendingAudioOutputs.FindOrAdd(AudioSource) = FMath::Clamp(ChannelMode, 0, 8);
	if (MediaPlayer)
	{
		CreateAudioOutput(AudioSource, ChannelMode);
	}
}

void URedUdonVideoPlayer::CreateAudioOutput(URedUdonAudioComponent* AudioSource, int32 ChannelMode)
{
	if (!AudioSource || AudioOutputs.Contains(AudioSource) || !MediaPlayer)
	{
		return;
	}
	AActor* OwnerActor = AudioSource->GetOwner();
	if (!OwnerActor)
	{
		return;
	}

	URedUdonAVProMediaSoundComponent* Output = NewObject<URedUdonAVProMediaSoundComponent>(OwnerActor);
	OwnerActor->AddInstanceComponent(Output);
	Output->SetMediaPlayer(MediaPlayer);
	Output->ChannelMode = static_cast<ERedUdonAVProChannelMode>(FMath::Clamp(ChannelMode, 0, 8));
	Output->Channels = ChannelMode == 0 ? EMediaSoundChannels::Stereo : EMediaSoundChannels::Mono;
	Output->SetEnableEnvelopeFollowing(true);
	Output->SetAutoActivate(false);
	Output->SetupAttachment(AudioSource);
	Output->RegisterComponent();
	AudioSource->SetMediaSoundComponent(Output);
	AudioOutputs.Add(AudioSource, Output);
	if (!MediaSoundComponent)
	{
		MediaSoundComponent = Output;
	}
}

UMediaPlayer* URedUdonVideoPlayer::GetOrCreateMediaPlayer()
{
	if (!MediaPlayer)
	{
		MediaPlayer				= NewObject<UMediaPlayer>(this);
		MediaPlayer->PlayOnOpen = false;
		MediaPlayer->OnMediaOpened.AddUniqueDynamic(this, &URedUdonVideoPlayer::HandleMediaOpened);
		MediaPlayer->OnMediaOpenFailed.AddUniqueDynamic(this, &URedUdonVideoPlayer::HandleMediaOpenFailed);
		MediaPlayer->OnPlaybackResumed.AddUniqueDynamic(this, &URedUdonVideoPlayer::HandlePlaybackResumed);
		MediaPlayer->OnPlaybackSuspended.AddUniqueDynamic(this, &URedUdonVideoPlayer::HandlePlaybackSuspended);
		MediaPlayer->OnEndReached.AddUniqueDynamic(this, &URedUdonVideoPlayer::HandleEndReached);
		MediaPlayer->SetLooping(bLoop);

		MediaTexture = NewObject<UMediaTexture>(this);
		MediaTexture->SetMediaPlayer(MediaPlayer);
		MediaTexture->UpdateResource();

		for (const TPair<TObjectPtr<URedUdonAudioComponent>, int32>& Output : PendingAudioOutputs)
		{
			CreateAudioOutput(Output.Key, Output.Value);
		}

		// Non-AVPro fixtures may expose only a Unity AudioSource on the Udon
		// wrapper. Preserve that generic path without consulting VideoTXL fields.
		if (AudioOutputs.IsEmpty())
		{
			AActor* OwnerActor = EventReceiver ? EventReceiver->GetOwner() : nullptr;
			URedUdonAudioComponent* AudioSource = OwnerActor
				? OwnerActor->FindComponentByClass<URedUdonAudioComponent>()
				: nullptr;
			if (AudioSource)
			{
				RegisterAudioOutput(AudioSource, 0);
			}
		}
	}
	return MediaPlayer;
}

void URedUdonVideoPlayer::DispatchEvent(FName EventName)
{
	if (EventReceiver)
	{
		EventReceiver->RunEvent(EventName);
	}
}

void URedUdonVideoPlayer::RequestInitialAutomaticResync()
{
	if (!EventReceiver || !EventReceiver->GetWorld())
	{
		return;
	}

	static const FName InitialResyncEvent = TEXT("CheckTime");
	for (TObjectIterator<URedUdonBehaviourComponent> It; It; ++It)
	{
		URedUdonBehaviourComponent* Behaviour = *It;
		if (!Behaviour || Behaviour->GetWorld() != EventReceiver->GetWorld() ||
			!Behaviour->IsActive() || !Behaviour->Program ||
			!Behaviour->Program->HasEvent(InitialResyncEvent))
		{
			continue;
		}

		// Let VideoTXL finish its authored _onVideoStart chain first. That chain
		// initializes the local playback position, so the wall-clock controller's
		// first check must run afterwards and become the final position applied at
		// the media-start boundary. Subsequent checks keep the authored schedule.
		Behaviour->SendCustomEvent(InitialResyncEvent);
	}
}

void URedUdonVideoPlayer::HandleMediaOpened(FString OpenedUrl)
{
	NotifyMediaOpened();
}

void URedUdonVideoPlayer::NotifyMediaOpened()
{
	bStartedCurrentMedia = false;
	if (MediaPlayer)
	{
		MediaPlayer->SetLooping(bLoop);
	}
	DispatchEvent(NAME_UdonVideoReady);
}

void URedUdonVideoPlayer::HandleMediaOpenFailed(FString FailedUrl)
{
	NotifyMediaOpenFailed();
}

void URedUdonVideoPlayer::NotifyMediaOpenFailed(int64 VideoError)
{
	bStartedCurrentMedia = false;
	if (EventReceiver)
	{
		FRedUdonValue ErrorValue;
		ErrorValue.Type	  = ERedUdonValueType::UInt64;
		ErrorValue.UInt64 = static_cast<uint64>(VideoError);
		EventReceiver->SetProgramVariable(TEXT("onVideoErrorVideoError"), ErrorValue);
	}
	DispatchEvent(NAME_UdonVideoError);
}

void URedUdonVideoPlayer::HandlePlaybackResumed()
{
	NotifyPlaybackResumed();
}

void URedUdonVideoPlayer::NotifyPlaybackResumed()
{
	if (!bStartedCurrentMedia)
	{
		bStartedCurrentMedia = true;
		DispatchEvent(NAME_UdonVideoStart);
		if (!bInitialAutomaticResyncRequested)
		{
			bInitialAutomaticResyncRequested = true;
			RequestInitialAutomaticResync();
		}
	}
	else
	{
		DispatchEvent(NAME_UdonVideoPlay);
	}
}

void URedUdonVideoPlayer::HandlePlaybackSuspended()
{
	NotifyPlaybackSuspended();
}

void URedUdonVideoPlayer::NotifyPlaybackSuspended()
{
	if (bStartedCurrentMedia)
	{
		DispatchEvent(NAME_UdonVideoPause);
	}
}

void URedUdonVideoPlayer::HandleEndReached()
{
	NotifyEndReached();
}

void URedUdonVideoPlayer::NotifyEndReached()
{
	DispatchEvent(bLoop ? NAME_UdonVideoLoop : NAME_UdonVideoEnd);
}
