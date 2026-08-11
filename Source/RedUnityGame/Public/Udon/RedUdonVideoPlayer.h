#pragma once

#include "CoreMinimal.h"
#include "Udon/RedUdonObject.h"
#include "RedUdonVideoPlayer.generated.h"

class UMediaPlayer;
class UMediaSoundComponent;
class UMediaTexture;
class URedUdonAudioComponent;
class URedUdonBehaviourComponent;
class URedUdonVideoPlayer;

class REDUNITYGAME_API IRedUdonMediaBackend
{
public:
	virtual			~IRedUdonMediaBackend	() = default;

	virtual	bool	OpenUrl					(const FString& Url) = 0;
	virtual	bool	Play					() = 0;
	virtual	bool	Pause					() = 0;
	virtual	void	Stop					() = 0;
	virtual	bool	IsPlaying				() const = 0;
	virtual	bool	IsReady					() const = 0;
	virtual	float	GetDuration				() const = 0;
	virtual	float	GetTime					() const = 0;
	virtual	bool	SetTime					(float TimeSeconds) = 0;
	virtual	void	SetLooping				(bool bLooping) = 0;
};

UCLASS(BlueprintType, EditInlineNew, DefaultToInstanced)
class REDUNITYGAME_API URedUdonUrl : public URedUdonObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Udon|URL")
	FString Url;
};

UCLASS(BlueprintType)
class REDUNITYGAME_API URedUdonVideoPlayer : public URedUdonObject
{
	GENERATED_BODY()

public:
			void					Initialize					(URedUdonBehaviourComponent* InEventReceiver);
			UMediaPlayer*			GetOrCreateMediaPlayer		();
			UMediaPlayer*			GetMediaPlayer				() const { return MediaPlayer; }
			UMediaTexture*			GetMediaTexture				() const { return MediaTexture; }
			void					SetMediaBackend				(TSharedPtr<IRedUdonMediaBackend> InBackend);
			bool					OpenUrl						(const FString& Url);
			bool					Play						();
			bool					Pause						();
			void					Stop						();
			bool					IsPlaying					();
			bool					IsReady						();
			float					GetDuration					();
			float					GetTime						();
			bool					SetTime						(float TimeSeconds);
			void					SetLooping					(bool bLooping);

			void					RegisterAudioOutput		(URedUdonAudioComponent* AudioSource, int32 ChannelMode);

	// Media backends use these to report asynchronous state changes. Keeping the
	// callback boundary here lets automation tests drive the real Udon event
	// chain without opening a network URL.
			void					NotifyMediaOpened			();
			void					NotifyMediaOpenFailed		(int64 VideoError = 0);
			void					NotifyPlaybackResumed		();
			void					NotifyPlaybackSuspended		();
			void					NotifyEndReached			();

private:
	class FUnrealMediaBackend;
	
			void					DispatchEvent				(FName EventName);
			void					RequestInitialAutomaticResync	();
			IRedUdonMediaBackend&	GetOrCreateMediaBackend		();

			void					CreateAudioOutput			(URedUdonAudioComponent* AudioSource, int32 ChannelMode);

	static	const	FName			NAME_UdonVideoReady;
	static	const	FName			NAME_UdonVideoStart;
	static	const	FName			NAME_UdonVideoEnd;
	static	const	FName			NAME_UdonVideoError;
	static	const	FName			NAME_UdonVideoLoop;
	static	const	FName			NAME_UdonVideoPlay;
	static	const	FName			NAME_UdonVideoPause;

			TSharedPtr<IRedUdonMediaBackend>	MediaBackend;

			bool					bStartedCurrentMedia		= false;
			bool					bInitialAutomaticResyncRequested = false;
	
	
public:
	UFUNCTION()
	void HandleMediaOpened(FString OpenedUrl);
	
	UFUNCTION()
	void HandleMediaOpenFailed(FString FailedUrl);
	
	UFUNCTION()
	void HandlePlaybackResumed();
	
	UFUNCTION()
	void HandlePlaybackSuspended();
	
	UFUNCTION()
	void HandleEndReached();

	UPROPERTY(Transient)
	TObjectPtr<UMediaPlayer> MediaPlayer;

	UPROPERTY(Transient)
	TObjectPtr<UMediaTexture> MediaTexture;

	UPROPERTY(Transient)
	TObjectPtr<UMediaSoundComponent> MediaSoundComponent;

	UPROPERTY(Transient)
	TMap<TObjectPtr<URedUdonAudioComponent>, int32> PendingAudioOutputs;

	UPROPERTY(Transient)
	TMap<TObjectPtr<URedUdonAudioComponent>, TObjectPtr<UMediaSoundComponent>> AudioOutputs;

	UPROPERTY(Transient)
	TObjectPtr<URedUdonBehaviourComponent> EventReceiver;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Udon|Video")
	bool bEnableAutomaticResync = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Udon|Video")
	bool bLoop = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category = "Udon|Video")
	FString LastLoadedUrl;
};
