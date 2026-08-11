#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "MediaSoundComponent.h"
#include "RedUdonAVProVideoComponents.generated.h"

class URedUdonAudioComponent;
class URedUdonBehaviourComponent;
class URedUdonVideoPlayer;

UENUM(BlueprintType)
enum class ERedUdonAVProChannelMode : uint8
{
	StereoMix = 0,
	MonoLeft  = 1,
	MonoRight = 2,
	Three     = 3,
	Four      = 4,
	Five      = 5,
	Six       = 6,
	Seven     = 7,
	Eight     = 8
};

UCLASS(ClassGroup = Media)
class REDUNITYGAME_API URedUdonAVProMediaSoundComponent : public UMediaSoundComponent
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VRChat|AVPro")
	ERedUdonAVProChannelMode ChannelMode = ERedUdonAVProChannelMode::StereoMix;

protected:
	virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& InParams) override;
};

UCLASS(ClassGroup = Video, meta = (BlueprintSpawnableComponent))
class REDUNITYGAME_API URedUdonAVProVideoSpeakerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void Initialize(const FComponentReference& InVideoPlayerReference, URedUdonAudioComponent* InAudioSource, ERedUdonAVProChannelMode InMode);
	virtual void OnRegister() override;
	virtual void OnUnregister() override;

	class URedUdonAVProVideoPlayerComponent* GetVideoPlayer() const;
	const FComponentReference& GetVideoPlayerReference() const { return VideoPlayerReference; }
	URedUdonAudioComponent* GetAudioSource() const { return AudioSource; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VRChat|AVPro")
	ERedUdonAVProChannelMode Mode = ERedUdonAVProChannelMode::StereoMix;

private:
	// UE component reference keeps actor + component path and uses the standard
	// component picker instead of recursively exposing the referenced object.
	UPROPERTY(EditInstanceOnly, Category = "VRChat|AVPro", meta = (UseComponentPicker, AllowAnyActor, AllowedClasses = "/Script/RedUnityGame.RedUdonAVProVideoPlayerComponent"))
	FComponentReference VideoPlayerReference;

	UPROPERTY(Transient)
	TObjectPtr<URedUdonAudioComponent> AudioSource;
};

UCLASS(ClassGroup = Video, meta = (BlueprintSpawnableComponent))
class REDUNITYGAME_API URedUdonAVProVideoPlayerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URedUdonVideoPlayer*											GetOrCreateVideoPlayer	(URedUdonBehaviourComponent* EventReceiver);
	void															RegisterSpeaker			(URedUdonAVProVideoSpeakerComponent* Speaker);
	void															UnregisterSpeaker		(URedUdonAVProVideoSpeakerComponent* Speaker);
	const TArray<TObjectPtr<URedUdonAVProVideoSpeakerComponent>>&	GetSpeakers				() const { return Speakers; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VRChat|AVPro")
	FString VideoUrl;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VRChat|AVPro")
	bool bAutoPlay = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VRChat|AVPro")
	bool bLoop = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VRChat|AVPro")
	int32 MaximumResolution = 1080;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VRChat|AVPro")
	bool bUseLowLatency = false;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<URedUdonAVProVideoSpeakerComponent>> Speakers;

	UPROPERTY(Transient)
	TObjectPtr<URedUdonVideoPlayer> RuntimePlayer;
};
