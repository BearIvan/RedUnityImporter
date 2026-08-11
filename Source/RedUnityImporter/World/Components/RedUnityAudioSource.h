#pragma once

#include "RedUnityComponent.h"
#include "RedUnityAudioSource.generated.h"

class URedUnityGameObject;
class URedUdonAudioCurve;
class URedUdonAudioComponent;

USTRUCT()
struct FRedUnityAudioCurveKey
{
	GENERATED_BODY()

	UPROPERTY(Transient, meta = (Unity))
	float time = 0.0f;

	UPROPERTY(Transient, meta = (Unity))
	float value = 0.0f;

	UPROPERTY(Transient, meta = (Unity))
	float inSlope = 0.0f;

	UPROPERTY(Transient, meta = (Unity))
	float outSlope = 0.0f;
};

USTRUCT()
struct FRedUnityAudioCurve
{
	GENERATED_BODY()

	UPROPERTY(Transient, meta = (Unity))
	TArray<FRedUnityAudioCurveKey> m_Curve;

	float GetFirstValue(float DefaultValue) const
	{
		return m_Curve.IsEmpty() ? DefaultValue : m_Curve[0].value;
	}

	float GetMaxValue(float DefaultValue) const
	{
		float MaxValue = DefaultValue;
		for (const FRedUnityAudioCurveKey& Key : m_Curve)
		{
			MaxValue = FMath::Max(MaxValue, Key.value);
		}
		return MaxValue;
	}
};

UCLASS(meta = (UnityClassId = 82))
class REDUNITYIMPORTER_API URedUnityAudioSource : public URedUnityComponent
{
	GENERATED_BODY()

public:
	virtual void ImportComponent(AActor* Parent) override;

	UPROPERTY(Transient, meta = (Unity))
	TObjectPtr<URedUnityGameObject> m_GameObject;

	UPROPERTY(Transient, meta = (Unity))
	bool m_Enabled = true;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityAssetReference m_audioClip;

	UPROPERTY(Transient, meta = (Unity))
	bool m_PlayOnAwake = true;

	UPROPERTY(Transient, meta = (Unity))
	float m_Volume = 1.0f;

	UPROPERTY(Transient, meta = (Unity))
	float m_Pitch = 1.0f;

	UPROPERTY(Transient, meta = (Unity))
	bool Loop = false;

	UPROPERTY(Transient, meta = (Unity))
	bool Mute = false;

	UPROPERTY(Transient, meta = (Unity))
	bool Spatialize = false;

	UPROPERTY(Transient, meta = (Unity))
	int32 Priority = 128;

	UPROPERTY(Transient, meta = (Unity))
	float DopplerLevel = 1.0f;

	UPROPERTY(Transient, meta = (Unity))
	float MinDistance = 1.0f;

	UPROPERTY(Transient, meta = (Unity))
	float MaxDistance = 500.0f;

	UPROPERTY(Transient, meta = (Unity))
	int32 rolloffMode = 0;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityAudioCurve rolloffCustomCurve;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityAudioCurve panLevelCustomCurve;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityAudioCurve spreadCustomCurve;

	UPROPERTY(Transient, meta = (Unity))
	FRedUnityAudioCurve reverbZoneMixCustomCurve;

	UPROPERTY(Transient)
	TObjectPtr<URedUdonAudioComponent> ImportedComponent;

private:
	static void CopyCurve(const FRedUnityAudioCurve& Source, URedUdonAudioCurve* Destination);
};
