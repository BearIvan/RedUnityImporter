#pragma once

#include "Components/AudioComponent.h"
#include "Udon/RedUdonObject.h"
#include "Curves/CurveFloat.h"
#include "RedUdonAudioComponent.generated.h"

class UMediaSoundComponent;

UCLASS(BlueprintType)
class REDUNITYGAME_API URedUdonAudioCurve : public URedUdonObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Udon|Audio")
	FRuntimeFloatCurve Curve;
};

UCLASS(ClassGroup = Audio, meta = (BlueprintSpawnableComponent))
class REDUNITYGAME_API URedUdonAudioComponent : public UAudioComponent
{
	GENERATED_BODY()

public:
	virtual void				BeginPlay				() override;
			void				SetUnityVolume			(float InVolume);
			float				GetUnityVolume			() const { return UnityVolume; }
			void				SetUnityMuted			(bool bInMuted);
			bool				IsUnityMuted			() const { return bUnityMuted; }
			void				SetUnitySpatialBlend	(float InSpatialBlend);
			float				GetUnitySpatialBlend	() const { return UnitySpatialBlend; }
			void				SetUnityPitch			(float InPitch);
			void				SetUnityEnabled			(bool bInEnabled);
			void				SetUnityGameObjectActive(bool bInActive);
			void				SetUnityPlayOnAwake		(bool bInPlayOnAwake) { bUnityPlayOnAwake = bInPlayOnAwake; }
			void				SetUnityDistances		(float InMinDistance, float InMaxDistance);
			void				SetUnityRolloffMode		(int32 InRolloffMode);
			void				SetUnitySpatialize		(bool bInSpatialize);
			void				SetUnitySpread			(float InSpread);
			void				SetUnityReverbZoneMix	(float InReverbZoneMix);
			void				SetUnityDopplerLevel	(float InDopplerLevel);
			void				SetUnityLooping			(bool bInLooping);
			void				PlayUnity				();
			void				StopUnity				();
			bool				IsUnityPlaying			() const;

			void				SetMediaSoundComponent	(UMediaSoundComponent* InMediaSoundComponent);
			URedUdonAudioCurve*	GetUnityCurve			(int32 CurveType);
			void				SetUnityCurve			(int32 CurveType, URedUdonAudioCurve* Curve);

	UPROPERTY(Transient)
	TObjectPtr<UMediaSoundComponent> MediaSoundComponent;

	UPROPERTY(Transient)
	TArray<TObjectPtr<URedUdonAudioCurve>> UnityCurves;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	float UnityVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	float UnitySpatialBlend = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	float UnityMinDistance = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	float UnityMaxDistance = 500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	float UnitySpread = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	float UnityReverbZoneMix = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	float UnityDopplerLevel = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	int32 UnityRolloffMode = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	bool bUnityMuted = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	bool bUnitySpatialize = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	bool bUnityLooping = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	bool bUnityEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	bool bUnityGameObjectActive = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unity|AudioSource")
	bool bUnityPlayOnAwake = false;

private:
	void ApplyUnityVolume();
	void ApplyUnityAttenuation();

	bool bAllowLoopRestart = true;
	
	UFUNCTION()
	void HandleAudioFinished();

};
