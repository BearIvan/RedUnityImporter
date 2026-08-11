#pragma once

#include "RedUnityComponent.h"
#include "RedUnityVRCAVProVideo.generated.h"

class URedUdonAVProVideoPlayerComponent;
class URedUdonAVProVideoSpeakerComponent;
class URedUnityGameObject;

USTRUCT()
struct FRedUnityVRCUrl
{
	GENERATED_BODY()

	UPROPERTY(Transient, meta = (Unity))
	FString url;
};

UCLASS(meta = (UnityScriptGuid = "06dce9103b621c3dac8313534dc5b6d8"))
class REDUNITYIMPORTER_API URedUnityVRCAVProVideoPlayer : public URedUnityComponent
{
	GENERATED_BODY()

public:
	virtual void ImportComponent(AActor* Parent) override;

	UPROPERTY(Transient, meta = (Unity))
	TObjectPtr<URedUnityGameObject> m_GameObject;

	UPROPERTY(Transient, meta = (Unity))
	bool m_Enabled = true;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityVRCUrl videoURL;

	UPROPERTY(Transient, meta = (Unity))
	bool autoPlay = false;

	UPROPERTY(Transient, meta = (Unity))
	bool loop = false;

	UPROPERTY(Transient, meta = (Unity))
	int32 maximumResolution = 1080;

	UPROPERTY(Transient, meta = (Unity))
	bool useLowLatency = false;

	UPROPERTY(Transient)
	TObjectPtr<URedUdonAVProVideoPlayerComponent> ImportedComponent;
};

UCLASS(meta = (UnityScriptGuid = "f03030291861617bc4bbf4e8339842c9"))
class REDUNITYIMPORTER_API URedUnityVRCAVProVideoSpeaker : public URedUnityComponent
{
	GENERATED_BODY()

public:
	virtual void ImportComponent(AActor* Parent) override;

	UPROPERTY(Transient, meta = (Unity))
	TObjectPtr<URedUnityGameObject> m_GameObject;

	UPROPERTY(Transient, meta = (Unity))
	bool m_Enabled = true;

	UPROPERTY(Transient, meta = (Unity))
	TObjectPtr<URedUnityVRCAVProVideoPlayer> videoPlayer;

	UPROPERTY(Transient, meta = (Unity))
	int32 mode = 0;

	UPROPERTY(Transient)
	TObjectPtr<URedUdonAVProVideoSpeakerComponent> ImportedComponent;
};
