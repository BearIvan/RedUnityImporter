#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RedUdonExternLibrary.generated.h"

class AActor;
class USceneComponent;
class UAudioComponent;
class URedUdonAudioCurve;
class UActorComponent;
class USoundBase;
class USlider;
class UCheckBox;
class UTextBlock;
class URedUdonBehaviourComponent;
class URedUdonPlayerApi;
class URedUdonDataToken;
class URedUdonDataList;
class URedUdonDataDictionary;
class URedUdonUrl;
class URedUdonVideoPlayer;
class URedUdonTrackingData;
class URedUdonAsyncGPUReadbackRequest;

UCLASS()
class REDUNITYGAME_API URedUdonExternLibrary : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION(meta = (RedUdonExtern = "UnityEngineDebug.__Log__SystemObject__SystemVoid"))
	static void DebugLog(const FString& Message);
	UFUNCTION()
	static void DebugLogWarning(const FString& Message);
	UFUNCTION()
	static void DebugLogError(const FString& Message);

	UFUNCTION(meta = (RedUdonExtern = "UnityEngineGameObject.__SetActive__SystemBoolean__SystemVoid"))
	static void GameObjectSetActive(AActor* Instance, bool bActive);

	UFUNCTION()
	static bool GameObjectGetActiveSelf(AActor* Instance);

	UFUNCTION()
	static USceneComponent* GameObjectGetTransform(AActor* Instance);

	UFUNCTION()
	static AActor* ComponentGetGameObject(UActorComponent* Instance);

	UFUNCTION()
	static AActor* GameObjectFind(const FString& Name);
	UFUNCTION()
	static bool GameObjectGetActiveInHierarchy(AActor* Instance);
	UFUNCTION()
	static UActorComponent* GameObjectGetComponentByName(AActor* Instance, const FString& TypeName);
	UFUNCTION()
	static UActorComponent* ComponentGetComponent(UActorComponent* Instance, UObject* Type);
	UFUNCTION()
	static TArray<UActorComponent*> ComponentGetComponentsInChildren(USceneComponent* Instance, UObject* Type);
	UFUNCTION()
	static UActorComponent* ComponentGetComponentGeneric(UActorComponent* Instance, UObject* Type);
	UFUNCTION()
	static UActorComponent* ComponentGetComponentInChildrenGeneric(UActorComponent* Instance, UObject* Type);
	UFUNCTION()
	static TArray<UActorComponent*> ComponentGetComponentsGeneric(UActorComponent* Instance, UObject* Type);
	UFUNCTION()
	static TArray<UActorComponent*> ComponentGetComponentsInChildrenGeneric(UActorComponent* Instance);
	UFUNCTION()
	static TArray<UActorComponent*> ComponentGetComponentsInChildrenIncludeInactive(UActorComponent* Instance, bool bIncludeInactive);
	UFUNCTION()
	static TArray<UActorComponent*> ComponentGetComponentsInParent(UActorComponent* Instance, UObject* Type);
	UFUNCTION()
	static USceneComponent* ComponentGetTransform(UActorComponent* Instance);
	UFUNCTION()
	static FString ObjectGetName(UObject* Instance);
	UFUNCTION()
	static FString ObjectToString(UObject* Instance);
	UFUNCTION()
	static void ObjectDestroy(UObject* Instance);

	UFUNCTION(meta = (RedUdonExtern = "UnityEngineTransform.__get_position__UnityEngineVector3"))
	static FVector TransformGetPosition(USceneComponent* Instance);

	UFUNCTION(meta = (RedUdonExtern = "UnityEngineTransform.__set_position__UnityEngineVector3__SystemVoid"))
	static void TransformSetPosition(USceneComponent* Instance, FVector Position);

	UFUNCTION()
	static FQuat TransformGetRotation(USceneComponent* Instance);

	UFUNCTION()
	static void TransformSetRotation(USceneComponent* Instance, FQuat Rotation);

	UFUNCTION()
	static FVector TransformGetLocalPosition(USceneComponent* Instance);

	UFUNCTION()
	static void TransformSetLocalPosition(USceneComponent* Instance, FVector Position);

	UFUNCTION()
	static FQuat TransformGetLocalRotation(USceneComponent* Instance);

	UFUNCTION()
	static void TransformSetLocalRotation(USceneComponent* Instance, FQuat Rotation);

	UFUNCTION()
	static FVector TransformGetLocalScale(USceneComponent* Instance);

	UFUNCTION()
	static void TransformSetLocalScale(USceneComponent* Instance, FVector Scale);
	UFUNCTION()
	static int32 TransformGetChildCount(USceneComponent* Instance);
	UFUNCTION()
	static USceneComponent* TransformGetChild(USceneComponent* Instance, int32 Index);
	UFUNCTION()
	static USceneComponent* TransformGetParent(USceneComponent* Instance);
	UFUNCTION()
	static USceneComponent* TransformFind(USceneComponent* Instance, const FString& Name);
	UFUNCTION()
	static void TransformSetParent(USceneComponent* Instance, USceneComponent* Parent, bool bWorldPositionStays);
	UFUNCTION()
	static FMatrix TransformGetWorldToLocalMatrix(USceneComponent* Instance);
	UFUNCTION()
	static void TransformSetPositionAndRotation(
		USceneComponent* Instance, FVector Position, FQuat Rotation);
	UFUNCTION()
	static void Matrix4x4SetItem(UPARAM(ref) FMatrix& Instance, int32 Index, float Value);
	UFUNCTION()
	static AActor* VrcInstantiate(AActor* Instance);

	UFUNCTION()
	static void SendCustomEvent(URedUdonBehaviourComponent* Instance, const FString& EventName);

	UFUNCTION()
	static bool UdonBehaviourGetEnabled(URedUdonBehaviourComponent* Instance);

	UFUNCTION()
	static void UdonBehaviourSetEnabled(URedUdonBehaviourComponent* Instance, bool bEnabled);

	UFUNCTION()
	static void SendCustomEventDelayedSeconds(
		URedUdonBehaviourComponent* Instance, const FString& EventName, float DelaySeconds, int32 EventTiming);

	UFUNCTION()
	static void SendCustomEventDelayedFrames(
		URedUdonBehaviourComponent* Instance, const FString& EventName, int32 DelayFrames, int32 EventTiming);

	UFUNCTION()
	static int32 Int32Add(int32 A, int32 B);

	UFUNCTION()
	static int32 Int32Subtract(int32 A, int32 B);

	UFUNCTION()
	static int32 Int32Multiply(int32 A, int32 B);
	UFUNCTION()
	static int32 Int32Divide(int32 A, int32 B);
	UFUNCTION()
	static int32 Int32Modulo(int32 A, int32 B);
	UFUNCTION()
	static bool Int32Equality(int32 A, int32 B);
	UFUNCTION()
	static bool Int32Inequality(int32 A, int32 B);

	UFUNCTION()
	static bool Int32LessThan(int32 A, int32 B);
	UFUNCTION()
	static bool Int32GreaterThan(int32 A, int32 B);
	UFUNCTION()
	static bool Int32LessThanOrEqual(int32 A, int32 B);
	UFUNCTION()
	static bool Int32GreaterThanOrEqual(int32 A, int32 B);

	UFUNCTION()
	static float FloatAdd(float A, float B);

	UFUNCTION()
	static float FloatSubtract(float A, float B);

	UFUNCTION()
	static float FloatMultiply(float A, float B);
	UFUNCTION()
	static float FloatDivide(float A, float B);
	UFUNCTION()
	static bool FloatEquality(float A, float B);
	UFUNCTION()
	static bool FloatInequality(float A, float B);
	UFUNCTION()
	static bool FloatLessThan(float A, float B);
	UFUNCTION()
	static bool FloatGreaterThan(float A, float B);
	UFUNCTION()
	static bool FloatLessThanOrEqual(float A, float B);
	UFUNCTION()
	static float MathfClamp(float Value, float Min, float Max);
	UFUNCTION()
	static int32 MathfClampInt(int32 Value, int32 Min, int32 Max);
	UFUNCTION()
	static float MathfClamp01(float Value);
	UFUNCTION()
	static float MathfLerp(float A, float B, float Alpha);
	UFUNCTION()
	static int32 MathfFloorToInt(float Value);
	UFUNCTION()
	static float MathfRound(float Value);
	UFUNCTION()
	static int32 MathfMinInt(int32 A, int32 B);
	UFUNCTION()
	static float MathfPow(float A, float B);
	UFUNCTION()
	static float MathfExp(float Value);
	UFUNCTION()
	static float MathfSmoothStep(float A, float B, float Alpha);
	UFUNCTION()
	static float TimeGetDeltaTime();
	UFUNCTION()
	static float TimeGetTime();
	UFUNCTION()
	static int32 TimeGetFrameCount();

	UFUNCTION()
	static FVector Vector3Add(FVector A, FVector B);
	UFUNCTION()
	static FVector Vector3Subtract(FVector A, FVector B);
	UFUNCTION()
	static FVector Vector3Multiply(FVector A, float Scale);
	UFUNCTION()
	static FVector Vector3Divide(FVector A, float Scale);
	UFUNCTION()
	static bool Vector3Equality(FVector A, FVector B);
	UFUNCTION()
	static FVector Vector3Construct(float X, float Y, float Z);
	UFUNCTION()
	static float Vector3GetX(FVector Instance);
	UFUNCTION()
	static float Vector3GetY(FVector Instance);
	UFUNCTION()
	static float Vector3GetZ(FVector Instance);
	UFUNCTION()
	static FVector QuaternionMultiplyVector(FQuat Rotation, FVector Vector);
	UFUNCTION()
	static FLinearColor ColorConstruct(float R, float G, float B);
	UFUNCTION()
	static FLinearColor ColorConstructAlpha(float R, float G, float B, float A);
	UFUNCTION()
	static float ColorGetR(FLinearColor Instance);
	UFUNCTION()
	static float ColorGetG(FLinearColor Instance);
	UFUNCTION()
	static float ColorGetB(FLinearColor Instance);
	UFUNCTION()
	static float ColorGetA(FLinearColor Instance);
	UFUNCTION()
	static FLinearColor ColorLerp(FLinearColor A, FLinearColor B, float Alpha);
	UFUNCTION()
	static FLinearColor ColorMultiply(FLinearColor Color, float Scale);
	UFUNCTION()
	static float Vector3Magnitude(FVector Instance);
	UFUNCTION()
	static FVector Vector3Normalized(FVector Instance);

	UFUNCTION()
	static FString StringConcat(const FString& A, const FString& B);

	UFUNCTION()
	static bool StringEquality(const FString& A, const FString& B);

	UFUNCTION()
	static bool ObjectEquality(UObject* A, UObject* B);

	UFUNCTION()
	static URedUdonPlayerApi* NetworkingGetLocalPlayer();

	UFUNCTION()
	static URedUdonPlayerApi* PlayerGetById(int32 PlayerId);

	UFUNCTION()
	static URedUdonTrackingData* PlayerGetTrackingData(URedUdonPlayerApi* Instance, int32 TrackingDataType);

	UFUNCTION()
	static FVector TrackingDataGetPosition(URedUdonTrackingData* Instance);

	UFUNCTION()
	static FQuat TrackingDataGetRotation(URedUdonTrackingData* Instance);

	UFUNCTION()
	static bool PlayerIsValid(URedUdonPlayerApi* Instance);

	UFUNCTION()
	static bool PlayerGetIsLocal(URedUdonPlayerApi* Instance);

	UFUNCTION()
	static int32 PlayerGetPlayerId(URedUdonPlayerApi* Instance);

	UFUNCTION()
	static FString PlayerGetDisplayName(URedUdonPlayerApi* Instance);

	UFUNCTION()
	static FVector PlayerGetPosition(URedUdonPlayerApi* Instance);

	UFUNCTION()
	static FQuat PlayerGetRotation(URedUdonPlayerApi* Instance);
	UFUNCTION()
	static bool PlayerIsUserInVR(URedUdonPlayerApi* Instance);
	UFUNCTION()
	static void PlayerPlayHapticEventInHand(
		URedUdonPlayerApi* Instance, int32 Hand, float Duration, float Amplitude, float Frequency);

	UFUNCTION()
	static float AudioSourceGetVolume(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetVolume(UAudioComponent* Instance, float Volume);
	UFUNCTION()
	static bool AudioSourceGetIsPlaying(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetMute(UAudioComponent* Instance, bool bMute);
	UFUNCTION()
	static float AudioSourceGetSpatialBlend(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetSpatialBlend(UAudioComponent* Instance, float SpatialBlend);
	UFUNCTION()
	static void AudioSourceSetPitch(UAudioComponent* Instance, float Pitch);
	UFUNCTION()
	static void AudioSourcePlay(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourcePlayOneShot(UAudioComponent* Instance, USoundBase* Clip);
	UFUNCTION()
	static void AudioSourceStop(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetEnabled(UAudioComponent* Instance, bool bEnabled);
	UFUNCTION()
	static float AudioSourceGetDopplerLevel(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetDopplerLevel(UAudioComponent* Instance, float DopplerLevel);
	UFUNCTION()
	static float AudioSourceGetMinDistance(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetMinDistance(UAudioComponent* Instance, float MinDistance);
	UFUNCTION()
	static float AudioSourceGetMaxDistance(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetMaxDistance(UAudioComponent* Instance, float MaxDistance);
	UFUNCTION()
	static float AudioSourceGetReverbZoneMix(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetReverbZoneMix(UAudioComponent* Instance, float ReverbZoneMix);
	UFUNCTION()
	static int32 AudioSourceGetRolloffMode(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetRolloffMode(UAudioComponent* Instance, int32 RolloffMode);
	UFUNCTION()
	static bool AudioSourceGetSpatialize(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetSpatialize(UAudioComponent* Instance, bool bSpatialize);
	UFUNCTION()
	static float AudioSourceGetSpread(UAudioComponent* Instance);
	UFUNCTION()
	static void AudioSourceSetSpread(UAudioComponent* Instance, float Spread);
	UFUNCTION()
	static URedUdonAudioCurve* AudioSourceGetCustomCurve(UAudioComponent* Instance, int32 CurveType);
	UFUNCTION()
	static void AudioSourceSetCustomCurve(UAudioComponent* Instance, int32 CurveType, URedUdonAudioCurve* Curve);

	UFUNCTION(meta = (RedUdonExtern = "UnityEngineParticleSystem.__get_isPlaying__SystemBoolean"))
	static bool ParticleSystemGetIsPlaying(UActorComponent* Instance);

	UFUNCTION()
	static float SliderGetMaxValue(USlider* Instance);
	UFUNCTION()
	static float SliderGetValue(USlider* Instance);
	UFUNCTION()
	static void SliderSetValue(USlider* Instance, float Value);
	UFUNCTION()
	static bool ToggleGetIsOn(UCheckBox* Instance);
	UFUNCTION()
	static void ToggleSetIsOn(UCheckBox* Instance, bool bIsOn);
	UFUNCTION()
	static void TextSetText(UTextBlock* Instance, const FString& Text);
	UFUNCTION()
	static int32 InputEventArgsGetHandType(UObject* Instance);

	UFUNCTION()
	static bool NetworkingIsOwner(AActor* GameObject);
	UFUNCTION()
	static bool UtilitiesIsValid(UObject* Instance);
	UFUNCTION()
	static int32 ShaderPropertyToId(const FString& Name);
	UFUNCTION()
	static void ShaderSetGlobalFloat(int32 PropertyId, float Value);
	UFUNCTION()
	static void ShaderSetGlobalInteger(int32 PropertyId, int32 Value);
	UFUNCTION()
	static void ShaderSetGlobalTexture(int32 PropertyId, UObject* Texture);
	UFUNCTION()
	static void ShaderSetGlobalMatrixArray(int32 PropertyId, const TArray<FMatrix>& Values);
	UFUNCTION()
	static void GraphicsBlit(UObject* Source, UObject* Destination);
	UFUNCTION()
	static void GraphicsBlitMaterial(UObject* Source, UObject* Destination, UObject* Material);
	UFUNCTION()
	static int32 RandomRangeInt(int32 MinInclusive, int32 MaxExclusive);
	UFUNCTION()
	static URedUdonAsyncGPUReadbackRequest* AsyncGPUReadbackRequest(
		UObject* Source, int32 MipIndex, int32 TextureFormat, URedUdonBehaviourComponent* Callback);
	UFUNCTION()
	static bool AsyncGPUReadbackGetHasError(URedUdonAsyncGPUReadbackRequest* Instance);
	UFUNCTION()
	static bool AsyncGPUReadbackTryGetData(
		URedUdonAsyncGPUReadbackRequest* Instance, UPARAM(ref) TArray<FLinearColor>& Data, int32 StartIndex);

	UFUNCTION()
	static URedUdonDataDictionary* DataDictionaryConstruct();
	UFUNCTION()
	static int32 DataDictionaryGetCount(URedUdonDataDictionary* Instance);
	UFUNCTION()
	static void DataDictionaryAdd(URedUdonDataDictionary* Instance, URedUdonDataToken* Key, URedUdonDataToken* Value);
	UFUNCTION()
	static void DataDictionaryClear(URedUdonDataDictionary* Instance);
	UFUNCTION()
	static URedUdonDataToken* DataDictionaryGetItem(URedUdonDataDictionary* Instance, URedUdonDataToken* Key);
	UFUNCTION()
	static URedUdonDataList* DataDictionaryGetKeys(URedUdonDataDictionary* Instance);
	UFUNCTION()
	static int32 DataListGetCount(URedUdonDataList* Instance);
	UFUNCTION()
	static URedUdonDataToken* DataListGetItem(URedUdonDataList* Instance, int32 Index);
	UFUNCTION()
	static URedUdonDataToken* DataTokenFromString(const FString& Value);
	UFUNCTION()
	static URedUdonDataToken* DataTokenFromInt(int32 Value);
	UFUNCTION()
	static URedUdonDataToken* DataTokenFromFloat(float Value);
	UFUNCTION()
	static URedUdonDataToken* DataTokenFromDictionary(URedUdonDataDictionary* Value);
	UFUNCTION()
	static FString DataTokenGetString(URedUdonDataToken* Instance);
	UFUNCTION()
	static int32 DataTokenGetInt(URedUdonDataToken* Instance);
	UFUNCTION()
	static float DataTokenGetFloat(URedUdonDataToken* Instance);
	UFUNCTION()
	static URedUdonDataDictionary* DataTokenGetDictionary(URedUdonDataToken* Instance);

	UFUNCTION()
	static FString UrlGet(URedUdonUrl* Instance);
	UFUNCTION()
	static URedUdonUrl* UrlGetEmpty();
	UFUNCTION()
	static bool VideoPlayerGetEnableAutomaticResync(UObject* Instance);
	UFUNCTION()
	static void VideoPlayerSetEnableAutomaticResync(UObject* Instance, bool bEnabled);
	UFUNCTION()
	static bool VideoPlayerGetIsPlaying(UObject* Instance);
	UFUNCTION()
	static bool VideoPlayerGetIsReady(UObject* Instance);
	UFUNCTION()
	static bool VideoPlayerGetLoop(UObject* Instance);
	UFUNCTION()
	static void VideoPlayerSetLoop(UObject* Instance, bool bLoop);
	UFUNCTION()
	static float VideoPlayerGetDuration(UObject* Instance);
	UFUNCTION()
	static float VideoPlayerGetTime(UObject* Instance);
	UFUNCTION()
	static void VideoPlayerSetTime(UObject* Instance, float TimeSeconds);
	UFUNCTION()
	static void VideoPlayerLoadUrl(UObject* Instance, URedUdonUrl* Url);
	UFUNCTION()
	static void VideoPlayerPlay(UObject* Instance);
	UFUNCTION()
	static void VideoPlayerPause(UObject* Instance);
	UFUNCTION()
	static void VideoPlayerStop(UObject* Instance);

	UFUNCTION()
	static void NetworkingSetOwner(URedUdonPlayerApi* Player, AActor* GameObject);

	UFUNCTION()
	static URedUdonPlayerApi* NetworkingGetOwner(AActor* GameObject);

	UFUNCTION()
	static void SendCustomNetworkEvent(
		URedUdonBehaviourComponent* Instance, int32 NetworkEventTarget, const FString& EventName);

	UFUNCTION()
	static bool UnityObjectIsValid(UObject* Instance);
	UFUNCTION()
	static bool ObjectInequality(UObject* A, UObject* B);

private:
	static	URedUdonPlayerApi*		MakePlayerApi			(APlayerController* Controller);
	template <typename T>
	static	T*						NewUdonRuntimeObject		();
	static	URedUdonVideoPlayer*	ResolveVideoPlayer		(UObject* Instance);
};
