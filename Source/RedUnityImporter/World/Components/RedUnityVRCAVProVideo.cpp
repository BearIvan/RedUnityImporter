#include "RedUnityVRCAVProVideo.h"

#include "Kismet2/ComponentEditorUtils.h"
#include "Udon/RedUdonAVProVideoComponents.h"
#include "Udon/RedUdonAudioComponent.h"

void URedUnityVRCAVProVideoPlayer::ImportComponent(AActor* Parent)
{
	if (!Parent)
	{
		return;
	}

	ImportedComponent = NewObject<URedUdonAVProVideoPlayerComponent>(Parent, NAME_None, RF_Transactional);
	ImportedComponent->VideoUrl			 = videoURL.url;
	ImportedComponent->bAutoPlay			 = autoPlay;
	ImportedComponent->bLoop				 = loop;
	ImportedComponent->MaximumResolution = maximumResolution;
	ImportedComponent->bUseLowLatency	 = useLowLatency;
	ImportedComponent->SetAutoActivate(m_Enabled);
	Parent->AddInstanceComponent(ImportedComponent);
	ImportedComponent->RegisterComponent();
	ImportedComponent->SetActive(m_Enabled, true);
	SetImportedObject(ImportedComponent);
}

void URedUnityVRCAVProVideoSpeaker::ImportComponent(AActor* Parent)
{
	if (!Parent)
	{
		return;
	}

	URedUdonAVProVideoPlayerComponent* RuntimeVideoPlayer = videoPlayer
		? videoPlayer->ImportedComponent.Get()
		: nullptr;
	if (!RuntimeVideoPlayer)
	{
		for (AActor* Actor = Parent; Actor && !RuntimeVideoPlayer; Actor = Actor->GetAttachParentActor())
		{
			RuntimeVideoPlayer = Actor->FindComponentByClass<URedUdonAVProVideoPlayerComponent>();
		}
	}

	URedUdonAudioComponent* AudioSource = Parent->FindComponentByClass<URedUdonAudioComponent>();
	ImportedComponent = NewObject<URedUdonAVProVideoSpeakerComponent>(Parent, NAME_None, RF_Transactional);
	ImportedComponent->SetAutoActivate(m_Enabled);
	Parent->AddInstanceComponent(ImportedComponent);
	ImportedComponent->Initialize(
		FComponentEditorUtils::MakeComponentReference(Parent, RuntimeVideoPlayer),
		AudioSource,
		static_cast<ERedUdonAVProChannelMode>(FMath::Clamp(mode, 0, 8)));
	ImportedComponent->RegisterComponent();
	ImportedComponent->SetActive(m_Enabled, true);
	SetImportedObject(ImportedComponent);
}
