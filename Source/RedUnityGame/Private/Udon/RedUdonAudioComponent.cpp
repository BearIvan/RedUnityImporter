#include "Udon/RedUdonAudioComponent.h"

#include "MediaSoundComponent.h"
#include "MediaPlayer.h"
#include "Sound/SoundAttenuation.h"

void URedUdonAudioComponent::BeginPlay()
{
	Super::BeginPlay();
	ApplyUnityAttenuation();
	if (!bUnityGameObjectActive || !bUnityEnabled)
	{
		StopUnity();
	}
	else if (bUnityPlayOnAwake && Sound)
	{
		PlayUnity();
	}
}

void URedUdonAudioComponent::SetUnityVolume(float InVolume)
{
	UnityVolume = FMath::Max(0.0f, InVolume);
	ApplyUnityVolume();
}

void URedUdonAudioComponent::SetUnityMuted(bool bInMuted)
{
	bUnityMuted = bInMuted;
	ApplyUnityVolume();
	if (MediaSoundComponent)
	{
		if (bUnityGameObjectActive && bUnityEnabled && !bUnityMuted)
			MediaSoundComponent->Activate(true);
		else
			MediaSoundComponent->Deactivate();
	}
}

void URedUdonAudioComponent::SetUnitySpatialBlend(float InSpatialBlend)
{
	UnitySpatialBlend = FMath::Clamp(InSpatialBlend, 0.0f, 1.0f);
	ApplyUnityAttenuation();
}

void URedUdonAudioComponent::SetUnityPitch(float InPitch)
{
	const float ClampedPitch = FMath::Max(0.01f, InPitch);
	SetPitchMultiplier(ClampedPitch);
}

void URedUdonAudioComponent::SetUnityEnabled(bool bInEnabled)
{
	bUnityEnabled = bInEnabled;
	SetComponentTickEnabled(bInEnabled);
	if (!bInEnabled)
	{
		StopUnity();
	}
	else if (bUnityGameObjectActive && bUnityPlayOnAwake && HasBegunPlay() && Sound)
	{
		PlayUnity();
	}
	if (MediaSoundComponent)
	{
		if (bUnityGameObjectActive && bInEnabled && !bUnityMuted)
			MediaSoundComponent->Activate(true);
		else
			MediaSoundComponent->Deactivate();
	}
}

void URedUdonAudioComponent::SetUnityGameObjectActive(bool bInActive)
{
	bUnityGameObjectActive = bInActive;
	if (!bUnityGameObjectActive)
	{
		StopUnity();
		if (MediaSoundComponent)
		{
			MediaSoundComponent->Deactivate();
		}
		return;
	}

	if (HasBegunPlay() && bUnityEnabled && bUnityPlayOnAwake && Sound)
	{
		PlayUnity();
	}
	if (HasBegunPlay() && MediaSoundComponent && bUnityEnabled && !bUnityMuted)
	{
		MediaSoundComponent->Activate(true);
	}
}

void URedUdonAudioComponent::SetUnityDistances(float InMinDistance, float InMaxDistance)
{
	UnityMinDistance = FMath::Max(0.0f, InMinDistance);
	UnityMaxDistance = FMath::Max(UnityMinDistance, InMaxDistance);
	ApplyUnityAttenuation();
}

void URedUdonAudioComponent::SetUnityRolloffMode(int32 InRolloffMode)
{
	UnityRolloffMode = InRolloffMode;
	ApplyUnityAttenuation();
}

void URedUdonAudioComponent::SetUnitySpatialize(bool bInSpatialize)
{
	bUnitySpatialize = bInSpatialize;
	ApplyUnityAttenuation();
}

void URedUdonAudioComponent::SetUnitySpread(float InSpread)
{
	UnitySpread = FMath::Clamp(InSpread, 0.0f, 360.0f);
	ApplyUnityAttenuation();
}

void URedUdonAudioComponent::SetUnityReverbZoneMix(float InReverbZoneMix)
{
	UnityReverbZoneMix = FMath::Clamp(InReverbZoneMix, 0.0f, 1.1f);
	ApplyUnityAttenuation();
}

void URedUdonAudioComponent::SetUnityDopplerLevel(float InDopplerLevel)
{
	UnityDopplerLevel = FMath::Max(0.0f, InDopplerLevel);
}

void URedUdonAudioComponent::SetUnityLooping(bool bInLooping)
{
	bUnityLooping = bInLooping;
	OnAudioFinished.AddUniqueDynamic(this, &URedUdonAudioComponent::HandleAudioFinished);
}

void URedUdonAudioComponent::PlayUnity()
{
	if (!bUnityGameObjectActive || !bUnityEnabled)
	{
		return;
	}
	bAllowLoopRestart = true;
	Play();
}

void URedUdonAudioComponent::StopUnity()
{
	bAllowLoopRestart = false;
	Stop();
}

bool URedUdonAudioComponent::IsUnityPlaying() const
{
	const UMediaPlayer* MediaPlayer = MediaSoundComponent ? MediaSoundComponent->GetMediaPlayer() : nullptr;
	return IsPlaying() || (MediaPlayer && MediaPlayer->IsPlaying());
}

void URedUdonAudioComponent::HandleAudioFinished()
{
	if (bUnityLooping && bAllowLoopRestart && Sound)
	{
		PlayUnity();
	}
}

void URedUdonAudioComponent::SetMediaSoundComponent(UMediaSoundComponent* InMediaSoundComponent)
{
	MediaSoundComponent = InMediaSoundComponent;
	ApplyUnityVolume();
	ApplyUnityAttenuation();
	if (MediaSoundComponent)
	{
		if (!bUnityGameObjectActive || !bUnityEnabled || bUnityMuted)
		{
			MediaSoundComponent->Deactivate();
		}
		else
		{
			// Dynamically registered synth components are not guaranteed to have
			// crossed their auto-activation path before the Unity AudioSource is
			// bound. Start the media output explicitly for an enabled source.
			MediaSoundComponent->Activate(true);
		}
	}
}

URedUdonAudioCurve* URedUdonAudioComponent::GetUnityCurve(int32 CurveType)
{
	if (CurveType < 0 || CurveType > 3)
	{
		return nullptr;
	}
	UnityCurves.SetNum(4);
	if (!UnityCurves[CurveType])
	{
		UnityCurves[CurveType] = NewObject<URedUdonAudioCurve>(this);
	}
	return UnityCurves[CurveType];
}

void URedUdonAudioComponent::SetUnityCurve(int32 CurveType, URedUdonAudioCurve* Curve)
{
	if (CurveType < 0 || CurveType > 3)
	{
		return;
	}
	UnityCurves.SetNum(4);
	UnityCurves[CurveType] = Curve;
	if (Curve)
	{
		const float InitialValue = Curve->Curve.GetRichCurveConst()->Eval(0.0f);
		switch (CurveType)
		{
		case 1:
			UnitySpatialBlend = FMath::Clamp(InitialValue, 0.0f, 1.0f);
			break;
		case 2:
			UnityReverbZoneMix = FMath::Clamp(InitialValue, 0.0f, 1.1f);
			break;
		case 3:
			UnitySpread = FMath::Clamp(InitialValue, 0.0f, 360.0f);
			break;
		default:
			break;
		}
	}
	ApplyUnityAttenuation();
}

void URedUdonAudioComponent::ApplyUnityVolume()
{
	const float EffectiveVolume = bUnityMuted ? 0.0f : UnityVolume;
	SetVolumeMultiplier(EffectiveVolume);
	if (MediaSoundComponent)
	{
		MediaSoundComponent->SetVolumeMultiplier(EffectiveVolume);
	}
}

void URedUdonAudioComponent::ApplyUnityAttenuation()
{
	const bool bShouldSpatialize = bUnitySpatialize || UnitySpatialBlend > 0.0f;
	bAllowSpatialization = bShouldSpatialize;
	bOverrideAttenuation = bShouldSpatialize;

	FSoundAttenuationSettings Settings = AttenuationOverrides;
	Settings.bAttenuate = bShouldSpatialize;
	Settings.bSpatialize = bShouldSpatialize;
	Settings.AttenuationShape = EAttenuationShape::Sphere;
	Settings.AttenuationShapeExtents = FVector(UnityMinDistance * 100.0f, 0.0f, 0.0f);
	Settings.FalloffDistance = FMath::Max(0.0f, UnityMaxDistance - UnityMinDistance) * 100.0f;
	Settings.StereoSpread = UnitySpread;
	Settings.bEnableReverbSend = UnityReverbZoneMix > 0.0f;
	Settings.ReverbSendMethod = EReverbSendMethod::Manual;
	Settings.ManualReverbSendLevel = UnityReverbZoneMix;

	switch (UnityRolloffMode)
	{
	case 1:
		Settings.DistanceAlgorithm = EAttenuationDistanceModel::Linear;
		break;
	case 2:
		Settings.DistanceAlgorithm = EAttenuationDistanceModel::Custom;
		if (UnityCurves.IsValidIndex(0) && UnityCurves[0])
		{
			Settings.CustomAttenuationCurve = UnityCurves[0]->Curve;
		}
		break;
	default:
		Settings.DistanceAlgorithm = EAttenuationDistanceModel::Logarithmic;
		break;
	}

	SetAttenuationOverrides(Settings);
	if (MediaSoundComponent)
	{
		MediaSoundComponent->bAllowSpatialization = bShouldSpatialize;
		MediaSoundComponent->bOverrideAttenuation = bShouldSpatialize;
		MediaSoundComponent->AttenuationOverrides = Settings;
	}
}
