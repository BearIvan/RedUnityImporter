#include "RedUnityAudioSource.h"

#include "Core/RedUnityImporterSubsystem.h"
#include "Sound/SoundBase.h"
#include "Udon/RedUdonAudioComponent.h"

void URedUnityAudioSource::CopyCurve(const FRedUnityAudioCurve& Source, URedUdonAudioCurve* Destination)
{
	if (!Destination)
	{
		return;
	}
	FRichCurve* RichCurve = Destination->Curve.GetRichCurve();
	RichCurve->Reset();
	for (const FRedUnityAudioCurveKey& SourceKey : Source.m_Curve)
	{
		const FKeyHandle KeyHandle = RichCurve->AddKey(SourceKey.time, SourceKey.value);
		FRichCurveKey& Key = RichCurve->GetKey(KeyHandle);
		Key.InterpMode = RCIM_Cubic;
		Key.ArriveTangent = SourceKey.inSlope;
		Key.LeaveTangent = SourceKey.outSlope;
	}
}

void URedUnityAudioSource::ImportComponent(AActor* Parent)
{
	if (!Parent)
	{
		return;
	}

	const FName ComponentName = MakeUniqueObjectName(
		Parent,
		URedUdonAudioComponent::StaticClass(),
		*FString::Printf(TEXT("AudioSource_%lld"), FiledId));
	ImportedComponent = NewObject<URedUdonAudioComponent>(Parent, ComponentName, RF_Transactional);
	SetImportedObject(ImportedComponent);

	if (URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>())
	{
		ImportedComponent->SetSound(Cast<USoundBase>(ImporterSubsystem->LoadOrImport(m_audioClip)));
	}
	CopyCurve(rolloffCustomCurve, ImportedComponent->GetUnityCurve(0));
	CopyCurve(panLevelCustomCurve, ImportedComponent->GetUnityCurve(1));
	CopyCurve(reverbZoneMixCustomCurve, ImportedComponent->GetUnityCurve(2));
	CopyCurve(spreadCustomCurve, ImportedComponent->GetUnityCurve(3));

	ImportedComponent->SetUnityVolume(m_Volume);
	ImportedComponent->SetUnityMuted(Mute);
	ImportedComponent->SetUnityPitch(m_Pitch);
	ImportedComponent->SetUnitySpatialize(Spatialize);
	// Unity serializes spatial blend as a distance curve. A source whose curve
	// starts at 2D can still become fully 3D away from its origin; using only
	// the first key incorrectly makes such ambient sources global in Unreal.
	ImportedComponent->SetUnitySpatialBlend(panLevelCustomCurve.GetMaxValue(0.0f));
	ImportedComponent->SetUnityDistances(MinDistance, MaxDistance);
	ImportedComponent->SetUnityRolloffMode(rolloffMode);
	ImportedComponent->SetUnitySpread(spreadCustomCurve.GetFirstValue(0.0f));
	ImportedComponent->SetUnityReverbZoneMix(reverbZoneMixCustomCurve.GetFirstValue(1.0f));
	ImportedComponent->SetUnityDopplerLevel(DopplerLevel);
	ImportedComponent->SetUnityLooping(Loop);
	ImportedComponent->SetUnityPlayOnAwake(m_PlayOnAwake);
	ImportedComponent->bOverridePriority = true;
	ImportedComponent->Priority = 256.0f - FMath::Clamp(static_cast<float>(Priority), 0.0f, 256.0f);

	ImportedComponent->SetupAttachment(Parent->GetRootComponent());
	ImportedComponent->SetAutoActivate(false);
	Parent->AddInstanceComponent(ImportedComponent);
	ImportedComponent->RegisterComponent();
	ImportedComponent->SetUnityEnabled(m_Enabled);
}
