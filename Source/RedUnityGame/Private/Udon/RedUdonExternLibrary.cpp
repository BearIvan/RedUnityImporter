#include "Udon/RedUdonExternLibrary.h"

#include "Components/SceneComponent.h"
#include "Components/AudioComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "RedUnityGame.h"
#include "Udon/RedUdonAudioComponent.h"
#include "Udon/RedUdonAVProVideoComponents.h"
#include "Udon/RedUdonBehaviourComponent.h"
#include "Udon/RedUdonDataTypes.h"
#include "Udon/RedUnityGameObjectActor.h"
#include "Udon/RedUdonPlayerApi.h"
#include "Udon/RedUdonRuntimeTypes.h"
#include "Udon/RedUdonVM.h"
#include "Udon/RedUdonVideoPlayer.h"
#include "Components/CheckBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Sound/SoundBase.h"
#include "MediaPlayer.h"

void URedUdonExternLibrary::DebugLog(const FString& Message)
{
	UE_LOG(LogRedUnityGame, Log, TEXT("[Udon] %s"), *Message);
}

void URedUdonExternLibrary::DebugLogWarning(const FString& Message)
{
	UE_LOG(LogRedUnityGame, Warning, TEXT("[Udon] %s"), *Message);
}

void URedUdonExternLibrary::DebugLogError(const FString& Message)
{
	UE_LOG(LogRedUnityGame, Error, TEXT("[Udon] %s"), *Message);
}

void URedUdonExternLibrary::GameObjectSetActive(AActor* Instance, bool bActive)
{
	if (!Instance)
	{
		return;
	}
	if (ARedUnityGameObjectActor* UnityActor = Cast<ARedUnityGameObjectActor>(Instance))
	{
		UnityActor->SetUnityActive(bActive);
		return;
	}

	Instance->SetActorHiddenInGame(!bActive);
	Instance->SetActorEnableCollision(bActive);
	Instance->SetActorTickEnabled(bActive);
}

bool URedUdonExternLibrary::GameObjectGetActiveSelf(AActor* Instance)
{
	if (const ARedUnityGameObjectActor* UnityActor = Cast<ARedUnityGameObjectActor>(Instance))
	{
		return UnityActor->IsUnityActiveSelf();
	}
	return Instance && !Instance->IsHidden();
}

USceneComponent* URedUdonExternLibrary::GameObjectGetTransform(AActor* Instance)
{
	return Instance ? Instance->GetRootComponent() : nullptr;
}

AActor* URedUdonExternLibrary::ComponentGetGameObject(UActorComponent* Instance)
{
	return Instance ? Instance->GetOwner() : nullptr;
}

AActor* URedUdonExternLibrary::GameObjectFind(const FString& Name)
{
	URedUdonBehaviourComponent* Behaviour = FRedUdonVM::GetExecutingBehaviour();
	UWorld*						World	  = Behaviour ? Behaviour->GetWorld() : nullptr;
	if (!World)
		return nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetName() == Name || It->GetActorNameOrLabel() == Name)
			return *It;
	}
	return nullptr;
}

bool URedUdonExternLibrary::GameObjectGetActiveInHierarchy(AActor* Instance)
{
	return IsValid(Instance) && !Instance->IsHidden();
}

UActorComponent* URedUdonExternLibrary::GameObjectGetComponentByName(AActor* Instance, const FString& TypeName)
{
	if (!Instance)
	{
		return nullptr;
	}

	// VRC video-player components do not have a direct Unity counterpart after
	// import. The Udon behaviour on the same GameObject acts as their runtime
	// proxy; video EXTERNs resolve a URedUdonVideoPlayer from that behaviour.
	if (TypeName.Contains(TEXT("VRCAVProVideoPlayer")) || TypeName.Contains(TEXT("VRCUnityVideoPlayer")) || TypeName.Contains(TEXT("BaseVRCVideoPlayer")))
	{
		if (URedUdonAVProVideoPlayerComponent* AVProPlayer = Instance->FindComponentByClass<URedUdonAVProVideoPlayerComponent>())
		{
			return AVProPlayer;
		}
		if (URedUdonBehaviourComponent* ExecutingBehaviour = FRedUdonVM::GetExecutingBehaviour();
			ExecutingBehaviour && ExecutingBehaviour->GetOwner() == Instance)
		{
			return ExecutingBehaviour;
		}
		return Instance->FindComponentByClass<URedUdonBehaviourComponent>();
	}
	if (TypeName.Contains(TEXT("AudioSource")))
	{
		return Instance->FindComponentByClass<UAudioComponent>();
	}
	if (TypeName.Contains(TEXT("Renderer")))
	{
		return Instance->FindComponentByClass<UMeshComponent>();
	}

	for (UActorComponent* Component : Instance->GetComponents())
	{
		if (Component && (Component->GetClass()->GetName() == TypeName || Component->GetClass()->GetPathName() == TypeName || TypeName.EndsWith(Component->GetClass()->GetName())))
		{
			return Component;
		}
	}
	return nullptr;
}

USceneComponent* URedUdonExternLibrary::ComponentGetTransform(UActorComponent* Instance)
{
	if (USceneComponent* SceneComponent = Cast<USceneComponent>(Instance))
		return SceneComponent;
	return Instance && Instance->GetOwner() ? Instance->GetOwner()->GetRootComponent() : nullptr;
}

FString URedUdonExternLibrary::ObjectGetName(UObject* Instance) { return GetNameSafe(Instance); }
FString URedUdonExternLibrary::ObjectToString(UObject* Instance) { return GetNameSafe(Instance); }

void URedUdonExternLibrary::ObjectDestroy(UObject* Instance)
{
	if (AActor* Actor = Cast<AActor>(Instance))
		Actor->Destroy();
	else if (UActorComponent* Component = Cast<UActorComponent>(Instance))
		Component->DestroyComponent();
}

UActorComponent* URedUdonExternLibrary::ComponentGetComponent(UActorComponent* Instance, UObject* Type)
{
	AActor* OwnerActor = Instance ? Instance->GetOwner() : nullptr;
	if (!OwnerActor)
		return nullptr;
	UClass* RequestedClass = Cast<UClass>(Type);
	if (!RequestedClass)
	{
		if (URedUdonBehaviourComponent* ExecutingBehaviour = FRedUdonVM::GetExecutingBehaviour();
			ExecutingBehaviour && ExecutingBehaviour->GetOwner() != OwnerActor)
		{
			return OwnerActor->FindComponentByClass<URedUdonBehaviourComponent>();
		}
		if (UAudioComponent* Audio = OwnerActor->FindComponentByClass<UAudioComponent>())
			return Audio;
		RequestedClass = UActorComponent::StaticClass();
	}
	return OwnerActor->FindComponentByClass(RequestedClass);
}

TArray<UActorComponent*> URedUdonExternLibrary::ComponentGetComponentsInChildren(USceneComponent* Instance, UObject* Type)
{
	TArray<UActorComponent*> Result;
	AActor*					 OwnerActor = Instance ? Instance->GetOwner() : nullptr;
	if (!OwnerActor)
		return Result;
	UClass* RequestedClass = Cast<UClass>(Type);
	if (!RequestedClass)
		RequestedClass = UActorComponent::StaticClass();
	OwnerActor->GetComponents(RequestedClass, Result, true);
	return Result;
}

UActorComponent* URedUdonExternLibrary::ComponentGetComponentGeneric(UActorComponent* Instance, UObject* Type)
{
	if (!Instance || !Instance->GetOwner())
		return nullptr;
	if (UClass* RequestedClass = Cast<UClass>(Type))
	{
		return Instance->GetOwner()->FindComponentByClass(RequestedClass);
	}
	// UdonSharp emits a hidden System.Type argument for generic calls. Older
	// serialized programs contain it as null. A cross-GameObject call from the
	// Video Manager is looking for the Udon source wrapper; a call made by the
	// wrapper on itself is looking for its AudioSource.
	if (URedUdonBehaviourComponent* ExecutingBehaviour = FRedUdonVM::GetExecutingBehaviour();
		ExecutingBehaviour && ExecutingBehaviour->GetOwner() != Instance->GetOwner())
	{
		return Instance->GetOwner()->FindComponentByClass<URedUdonBehaviourComponent>();
	}
	return Instance->GetOwner()->FindComponentByClass<UAudioComponent>();
}

UActorComponent* URedUdonExternLibrary::ComponentGetComponentInChildrenGeneric(UActorComponent* Instance, UObject* Type)
{
	if (!Instance || !Instance->GetOwner())
		return nullptr;
	if (UClass* RequestedClass = Cast<UClass>(Type))
	{
		TArray<UActorComponent*> Components;
		Instance->GetOwner()->GetComponents(RequestedClass, Components, true);
		return Components.Num() ? Components[0] : nullptr;
	}
	TArray<UMeshComponent*> MeshComponents;
	Instance->GetOwner()->GetComponents(MeshComponents, true);
	return MeshComponents.Num() ? MeshComponents[0] : nullptr;
}

TArray<UActorComponent*> URedUdonExternLibrary::ComponentGetComponentsGeneric(UActorComponent* Instance, UObject* Type)
{
	TArray<UActorComponent*> Result;
	if (Instance && Instance->GetOwner())
	{
		UClass* RequestedClass = Cast<UClass>(Type);
		Instance->GetOwner()->GetComponents(RequestedClass ? RequestedClass : UActorComponent::StaticClass(), Result, false);
	}
	return Result;
}

TArray<UActorComponent*> URedUdonExternLibrary::ComponentGetComponentsInChildrenGeneric(UActorComponent* Instance)
{
	TArray<UActorComponent*> Result;
	if (Instance && Instance->GetOwner())
		Instance->GetOwner()->GetComponents(Result, true);
	return Result;
}

TArray<UActorComponent*> URedUdonExternLibrary::ComponentGetComponentsInChildrenIncludeInactive(UActorComponent* Instance, bool)
{
	return ComponentGetComponentsInChildrenGeneric(Instance);
}

TArray<UActorComponent*> URedUdonExternLibrary::ComponentGetComponentsInParent(UActorComponent* Instance, UObject* Type)
{
	TArray<UActorComponent*> Result;
	AActor*					 Actor			= Instance ? Instance->GetOwner() : nullptr;
	UClass*					 RequestedClass = Cast<UClass>(Type);
	while (Actor)
	{
		TArray<UActorComponent*> Current;
		Actor->GetComponents(RequestedClass ? RequestedClass : UActorComponent::StaticClass(), Current, false);
		Result.Append(Current);
		Actor = Actor->GetAttachParentActor();
	}
	return Result;
}

FVector URedUdonExternLibrary::TransformGetPosition(USceneComponent* Instance)
{
	return Instance ? Instance->GetComponentLocation() : FVector::ZeroVector;
}

void URedUdonExternLibrary::TransformSetPosition(USceneComponent* Instance, FVector Position)
{
	if (Instance)
	{
		Instance->SetWorldLocation(Position);
	}
}

FQuat URedUdonExternLibrary::TransformGetRotation(USceneComponent* Instance)
{
	return Instance ? Instance->GetComponentQuat() : FQuat::Identity;
}

void URedUdonExternLibrary::TransformSetRotation(USceneComponent* Instance, FQuat Rotation)
{
	if (Instance)
		Instance->SetWorldRotation(Rotation);
}

FVector URedUdonExternLibrary::TransformGetLocalPosition(USceneComponent* Instance)
{
	return Instance ? Instance->GetRelativeLocation() : FVector::ZeroVector;
}

void URedUdonExternLibrary::TransformSetLocalPosition(USceneComponent* Instance, FVector Position)
{
	if (Instance)
		Instance->SetRelativeLocation(Position);
}

FQuat URedUdonExternLibrary::TransformGetLocalRotation(USceneComponent* Instance)
{
	return Instance ? Instance->GetRelativeRotation().Quaternion() : FQuat::Identity;
}

void URedUdonExternLibrary::TransformSetLocalRotation(USceneComponent* Instance, FQuat Rotation)
{
	if (Instance)
		Instance->SetRelativeRotation(Rotation);
}

FVector URedUdonExternLibrary::TransformGetLocalScale(USceneComponent* Instance)
{
	return Instance ? Instance->GetRelativeScale3D() : FVector::OneVector;
}

void URedUdonExternLibrary::TransformSetLocalScale(USceneComponent* Instance, FVector Scale)
{
	if (Instance)
		Instance->SetRelativeScale3D(Scale);
}

int32 URedUdonExternLibrary::TransformGetChildCount(USceneComponent* Instance)
{
	return Instance ? Instance->GetNumChildrenComponents() : 0;
}

USceneComponent* URedUdonExternLibrary::TransformGetChild(USceneComponent* Instance, int32 Index)
{
	return Instance && Index >= 0 && Index < Instance->GetNumChildrenComponents()
			   ? Instance->GetChildComponent(Index)
			   : nullptr;
}

USceneComponent* URedUdonExternLibrary::TransformGetParent(USceneComponent* Instance)
{
	return Instance ? Instance->GetAttachParent() : nullptr;
}

USceneComponent* URedUdonExternLibrary::TransformFind(USceneComponent* Instance, const FString& Name)
{
	if (!Instance)
		return nullptr;
	TArray<USceneComponent*> Children;
	Instance->GetChildrenComponents(true, Children);
	for (USceneComponent* Child : Children)
	{
		if (Child && (Child->GetName() == Name || Child->GetReadableName() == Name))
			return Child;
	}
	return nullptr;
}

void URedUdonExternLibrary::TransformSetParent(
	USceneComponent* Instance, USceneComponent* Parent, bool bWorldPositionStays)
{
	if (!Instance)
		return;
	Instance->AttachToComponent(Parent,
								bWorldPositionStays ? FAttachmentTransformRules::KeepWorldTransform : FAttachmentTransformRules::KeepRelativeTransform);
}

FMatrix URedUdonExternLibrary::TransformGetWorldToLocalMatrix(USceneComponent* Instance)
{
	return Instance ? Instance->GetComponentTransform().ToInverseMatrixWithScale() : FMatrix::Identity;
}

void URedUdonExternLibrary::TransformSetPositionAndRotation(
	USceneComponent* Instance, FVector Position, FQuat Rotation)
{
	if (Instance)
	{
		Instance->SetWorldLocationAndRotation(Position, Rotation);
	}
}

void URedUdonExternLibrary::Matrix4x4SetItem(FMatrix& Instance, int32 Index, float Value)
{
	if (Index < 0 || Index >= 16)
	{
		return;
	}
	const int32 Row			= Index % 4;
	const int32 Column		= Index / 4;
	Instance.M[Row][Column] = Value;
}

AActor* URedUdonExternLibrary::VrcInstantiate(AActor* Instance)
{
	UWorld* World = Instance ? Instance->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Template					   = Instance;
	SpawnParameters.Owner						   = Instance->GetOwner();
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AActor>(
		Instance->GetClass(), Instance->GetActorTransform(), SpawnParameters);
}

void URedUdonExternLibrary::SendCustomEvent(URedUdonBehaviourComponent* Instance, const FString& EventName)
{
	if (Instance)
		Instance->SendCustomEvent(FName(EventName));
}

bool URedUdonExternLibrary::UdonBehaviourGetEnabled(URedUdonBehaviourComponent* Instance)
{
	return Instance && Instance->IsActive();
}

void URedUdonExternLibrary::UdonBehaviourSetEnabled(URedUdonBehaviourComponent* Instance, bool bEnabled)
{
	if (!Instance || Instance->IsActive() == bEnabled)
	{
		return;
	}

	Instance->SetActive(bEnabled);
}

void URedUdonExternLibrary::SendCustomEventDelayedSeconds(
	URedUdonBehaviourComponent* Instance, const FString& EventName, float DelaySeconds, int32)
{
	if (Instance)
		Instance->SendCustomEventDelayedSeconds(FName(EventName), DelaySeconds);
}

void URedUdonExternLibrary::SendCustomEventDelayedFrames(
	URedUdonBehaviourComponent* Instance, const FString& EventName, int32 DelayFrames, int32)
{
	if (Instance)
		Instance->SendCustomEventDelayedFrames(FName(EventName), DelayFrames);
}

int32 URedUdonExternLibrary::Int32Add(int32 A, int32 B) { return A + B; }
int32 URedUdonExternLibrary::Int32Subtract(int32 A, int32 B) { return A - B; }
int32 URedUdonExternLibrary::Int32Multiply(int32 A, int32 B) { return A * B; }
int32 URedUdonExternLibrary::Int32Divide(int32 A, int32 B) { return B != 0 ? A / B : 0; }
int32 URedUdonExternLibrary::Int32Modulo(int32 A, int32 B) { return B != 0 ? A % B : 0; }
bool  URedUdonExternLibrary::Int32Equality(int32 A, int32 B) { return A == B; }
bool  URedUdonExternLibrary::Int32Inequality(int32 A, int32 B) { return A != B; }
bool  URedUdonExternLibrary::Int32LessThan(int32 A, int32 B) { return A < B; }
bool  URedUdonExternLibrary::Int32GreaterThan(int32 A, int32 B) { return A > B; }
bool  URedUdonExternLibrary::Int32LessThanOrEqual(int32 A, int32 B) { return A <= B; }
bool  URedUdonExternLibrary::Int32GreaterThanOrEqual(int32 A, int32 B) { return A >= B; }
float URedUdonExternLibrary::FloatAdd(float A, float B) { return A + B; }
float URedUdonExternLibrary::FloatSubtract(float A, float B) { return A - B; }
float URedUdonExternLibrary::FloatMultiply(float A, float B) { return A * B; }
float URedUdonExternLibrary::FloatDivide(float A, float B) { return B != 0.0f ? A / B : 0.0f; }
bool  URedUdonExternLibrary::FloatEquality(float A, float B) { return A == B; }
bool  URedUdonExternLibrary::FloatInequality(float A, float B) { return A != B; }
bool  URedUdonExternLibrary::FloatLessThan(float A, float B) { return A < B; }
bool  URedUdonExternLibrary::FloatGreaterThan(float A, float B) { return A > B; }
bool  URedUdonExternLibrary::FloatLessThanOrEqual(float A, float B) { return A <= B; }
float URedUdonExternLibrary::MathfClamp(float Value, float Min, float Max) { return FMath::Clamp(Value, Min, Max); }
int32 URedUdonExternLibrary::MathfClampInt(int32 Value, int32 Min, int32 Max) { return FMath::Clamp(Value, Min, Max); }
float URedUdonExternLibrary::MathfClamp01(float Value) { return FMath::Clamp(Value, 0.0f, 1.0f); }
float URedUdonExternLibrary::MathfLerp(float A, float B, float Alpha) { return FMath::Lerp(A, B, Alpha); }
int32 URedUdonExternLibrary::MathfFloorToInt(float Value) { return FMath::FloorToInt(Value); }
float URedUdonExternLibrary::MathfRound(float Value) { return FMath::RoundToFloat(Value); }
int32 URedUdonExternLibrary::MathfMinInt(int32 A, int32 B) { return FMath::Min(A, B); }
float URedUdonExternLibrary::MathfPow(float A, float B) { return FMath::Pow(A, B); }
float URedUdonExternLibrary::MathfExp(float Value) { return FMath::Exp(Value); }
float URedUdonExternLibrary::MathfSmoothStep(float A, float B, float Alpha)
{
	const float T = FMath::Clamp(Alpha, 0.0f, 1.0f);
	return FMath::Lerp(A, B, T * T * (3.0f - 2.0f * T));
}
float URedUdonExternLibrary::TimeGetDeltaTime()
{
	URedUdonBehaviourComponent* Behaviour = FRedUdonVM::GetExecutingBehaviour();
	return Behaviour && Behaviour->GetWorld() ? Behaviour->GetWorld()->GetDeltaSeconds() : 0.0f;
}
float URedUdonExternLibrary::TimeGetTime()
{
	URedUdonBehaviourComponent* Behaviour = FRedUdonVM::GetExecutingBehaviour();
	return Behaviour && Behaviour->GetWorld() ? Behaviour->GetWorld()->GetTimeSeconds() : 0.0f;
}
int32		 URedUdonExternLibrary::TimeGetFrameCount() { return static_cast<int32>(GFrameCounter); }
FVector		 URedUdonExternLibrary::Vector3Add(FVector A, FVector B) { return A + B; }
FVector		 URedUdonExternLibrary::Vector3Subtract(FVector A, FVector B) { return A - B; }
FVector		 URedUdonExternLibrary::Vector3Multiply(FVector A, float Scale) { return A * Scale; }
FVector		 URedUdonExternLibrary::Vector3Divide(FVector A, float Scale) { return Scale != 0.0f ? A / Scale : FVector::ZeroVector; }
bool		 URedUdonExternLibrary::Vector3Equality(FVector A, FVector B) { return A == B; }
FVector		 URedUdonExternLibrary::Vector3Construct(float X, float Y, float Z) { return FVector(X, Y, Z); }
float		 URedUdonExternLibrary::Vector3GetX(FVector Instance) { return Instance.X; }
float		 URedUdonExternLibrary::Vector3GetY(FVector Instance) { return Instance.Y; }
float		 URedUdonExternLibrary::Vector3GetZ(FVector Instance) { return Instance.Z; }
FVector		 URedUdonExternLibrary::QuaternionMultiplyVector(FQuat Rotation, FVector Vector) { return Rotation.RotateVector(Vector); }
FLinearColor URedUdonExternLibrary::ColorConstruct(float R, float G, float B) { return FLinearColor(R, G, B, 1.0f); }
FLinearColor URedUdonExternLibrary::ColorConstructAlpha(float R, float G, float B, float A) { return FLinearColor(R, G, B, A); }
float		 URedUdonExternLibrary::ColorGetR(FLinearColor Instance) { return Instance.R; }
float		 URedUdonExternLibrary::ColorGetG(FLinearColor Instance) { return Instance.G; }
float		 URedUdonExternLibrary::ColorGetB(FLinearColor Instance) { return Instance.B; }
float		 URedUdonExternLibrary::ColorGetA(FLinearColor Instance) { return Instance.A; }
FLinearColor URedUdonExternLibrary::ColorLerp(FLinearColor A, FLinearColor B, float Alpha) { return FMath::Lerp(A, B, Alpha); }
FLinearColor URedUdonExternLibrary::ColorMultiply(FLinearColor Color, float Scale) { return Color * Scale; }
float		 URedUdonExternLibrary::Vector3Magnitude(FVector Instance) { return Instance.Length(); }
FVector		 URedUdonExternLibrary::Vector3Normalized(FVector Instance) { return Instance.GetSafeNormal(); }
FString		 URedUdonExternLibrary::StringConcat(const FString& A, const FString& B) { return A + B; }
bool		 URedUdonExternLibrary::StringEquality(const FString& A, const FString& B) { return A == B; }
bool		 URedUdonExternLibrary::ObjectEquality(UObject* A, UObject* B) { return A == B; }

URedUdonPlayerApi* URedUdonExternLibrary::MakePlayerApi(APlayerController* Controller)
{
	URedUdonBehaviourComponent* Behaviour = FRedUdonVM::GetExecutingBehaviour();
	if (!Behaviour || !Controller)
	{
		return nullptr;
	}
	URedUdonPlayerApi* Player = NewObject<URedUdonPlayerApi>(Behaviour);
	Player->Initialize(Controller);
	return Player;
}

URedUdonPlayerApi* URedUdonExternLibrary::NetworkingGetLocalPlayer()
{
	URedUdonBehaviourComponent* Behaviour = FRedUdonVM::GetExecutingBehaviour();
	return Behaviour && Behaviour->GetWorld()
			   ? MakePlayerApi(Behaviour->GetWorld()->GetFirstPlayerController())
			   : nullptr;
}

URedUdonPlayerApi* URedUdonExternLibrary::PlayerGetById(int32 PlayerId)
{
	URedUdonBehaviourComponent* Behaviour = FRedUdonVM::GetExecutingBehaviour();
	UWorld*						World	  = Behaviour ? Behaviour->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Controller = It->Get();
		if (Controller && Controller->PlayerState && Controller->PlayerState->GetPlayerId() == PlayerId)
		{
			return MakePlayerApi(Controller);
		}
	}
	return nullptr;
}

URedUdonTrackingData* URedUdonExternLibrary::PlayerGetTrackingData(
	URedUdonPlayerApi* Instance, int32 TrackingDataType)
{
	URedUdonBehaviourComponent* Behaviour = FRedUdonVM::GetExecutingBehaviour();
	URedUdonTrackingData*		Result	  = NewObject<URedUdonTrackingData>(
		 Behaviour ? static_cast<UObject*>(Behaviour) : GetTransientPackage());
	APlayerController* Controller = Instance ? Instance->GetPlayerController() : nullptr;
	APawn*			   Pawn		  = Controller ? Controller->GetPawn() : nullptr;
	if (!Controller)
	{
		return Result;
	}

	// VRChat: Head=0, LeftHand=1, RightHand=2, Origin=3. Unreal has no
	// guaranteed hand pose without an XR system, so hands fall back to the
	// current view pose while Origin follows the pawn root.
	if (TrackingDataType == 3 && Pawn)
	{
		Result->Position = Pawn->GetActorLocation();
		Result->Rotation = Pawn->GetActorQuat();
	}
	else
	{
		FRotator ViewRotation = FRotator::ZeroRotator;
		Controller->GetPlayerViewPoint(Result->Position, ViewRotation);
		Result->Rotation = ViewRotation.Quaternion();
	}
	return Result;
}

FVector URedUdonExternLibrary::TrackingDataGetPosition(URedUdonTrackingData* Instance)
{
	return Instance ? Instance->Position : FVector::ZeroVector;
}

FQuat URedUdonExternLibrary::TrackingDataGetRotation(URedUdonTrackingData* Instance)
{
	return Instance ? Instance->Rotation : FQuat::Identity;
}

bool URedUdonExternLibrary::PlayerIsValid(URedUdonPlayerApi* Instance)
{
	return Instance && Instance->IsValidPlayer();
}

bool URedUdonExternLibrary::PlayerGetIsLocal(URedUdonPlayerApi* Instance)
{
	return Instance && Instance->IsLocal();
}

int32 URedUdonExternLibrary::PlayerGetPlayerId(URedUdonPlayerApi* Instance)
{
	const APlayerController* Controller = Instance ? Instance->GetPlayerController() : nullptr;
	return Controller && Controller->PlayerState ? Controller->PlayerState->GetPlayerId() : -1;
}

FString URedUdonExternLibrary::PlayerGetDisplayName(URedUdonPlayerApi* Instance)
{
	return Instance ? Instance->GetDisplayName() : FString();
}

FVector URedUdonExternLibrary::PlayerGetPosition(URedUdonPlayerApi* Instance)
{
	return Instance ? Instance->GetPosition() : FVector::ZeroVector;
}

FQuat URedUdonExternLibrary::PlayerGetRotation(URedUdonPlayerApi* Instance)
{
	return Instance ? Instance->GetRotation().Quaternion() : FQuat::Identity;
}

bool URedUdonExternLibrary::PlayerIsUserInVR(URedUdonPlayerApi*) { return false; }

void URedUdonExternLibrary::PlayerPlayHapticEventInHand(
	URedUdonPlayerApi* Instance, int32, float Duration, float Amplitude, float Frequency)
{
	APlayerController* Controller = Instance ? Instance->GetPlayerController() : nullptr;
	if (Controller && Controller->IsLocalController())
	{
		Controller->PlayDynamicForceFeedback(
			FMath::Clamp(Amplitude, 0.0f, 1.0f), FMath::Max(0.0f, Duration), true, true, true, true);
	}
}

float URedUdonExternLibrary::AudioSourceGetVolume(UAudioComponent* Instance)
{
	if (const URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->GetUnityVolume();
	return Instance ? Instance->VolumeMultiplier : 0.0f;
}
void URedUdonExternLibrary::AudioSourceSetVolume(UAudioComponent* Instance, float Volume)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnityVolume(Volume);
	else if (Instance)
		Instance->SetVolumeMultiplier(Volume);
}
bool URedUdonExternLibrary::AudioSourceGetIsPlaying(UAudioComponent* Instance)
{
	if (const URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->IsUnityPlaying();
	return Instance && Instance->IsPlaying();
}
void URedUdonExternLibrary::AudioSourceSetMute(UAudioComponent* Instance, bool bMute)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnityMuted(bMute);
	else if (Instance)
		Instance->SetVolumeMultiplier(bMute ? 0.0f : 1.0f);
}
float URedUdonExternLibrary::AudioSourceGetSpatialBlend(UAudioComponent* Instance)
{
	if (const URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->GetUnitySpatialBlend();
	return Instance && Instance->bAllowSpatialization ? 1.0f : 0.0f;
}
void URedUdonExternLibrary::AudioSourceSetSpatialBlend(UAudioComponent* Instance, float SpatialBlend)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnitySpatialBlend(SpatialBlend);
	else if (Instance)
		Instance->bAllowSpatialization = SpatialBlend > 0.0f;
}
void URedUdonExternLibrary::AudioSourceSetPitch(UAudioComponent* Instance, float Pitch)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnityPitch(Pitch);
	else if (Instance)
		Instance->SetPitchMultiplier(Pitch);
}
void URedUdonExternLibrary::AudioSourcePlay(UAudioComponent* Instance)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->PlayUnity();
	else if (Instance)
		Instance->Play();
}
void URedUdonExternLibrary::AudioSourcePlayOneShot(UAudioComponent* Instance, USoundBase* Clip)
{
	if (Instance && Clip)
	{
		AActor* Owner = Instance->GetOwner();
		if (!Owner)
			return;
		UAudioComponent* OneShot = NewObject<UAudioComponent>(Owner);
		OneShot->SetSound(Clip);
		OneShot->SetupAttachment(Instance);
		OneShot->VolumeMultiplier = Instance->VolumeMultiplier;
		OneShot->PitchMultiplier = Instance->PitchMultiplier;
		OneShot->bAllowSpatialization = Instance->bAllowSpatialization;
		OneShot->bOverrideAttenuation = Instance->bOverrideAttenuation;
		OneShot->AttenuationOverrides = Instance->AttenuationOverrides;
		OneShot->bOverridePriority = Instance->bOverridePriority;
		OneShot->Priority = Instance->Priority;
		OneShot->bAutoDestroy = true;
		OneShot->bStopWhenOwnerDestroyed = true;
		Owner->AddInstanceComponent(OneShot);
		OneShot->RegisterComponent();
		OneShot->Play();
	}
}
void URedUdonExternLibrary::AudioSourceStop(UAudioComponent* Instance)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->StopUnity();
	else if (Instance)
		Instance->Stop();
}

void URedUdonExternLibrary::AudioSourceSetEnabled(UAudioComponent* Instance, bool bEnabled)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnityEnabled(bEnabled);
	else if (Instance)
		Instance->SetActive(bEnabled, true);
}

float URedUdonExternLibrary::AudioSourceGetDopplerLevel(UAudioComponent* Instance)
{
	if (const URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->UnityDopplerLevel;
	return 1.0f;
}

void URedUdonExternLibrary::AudioSourceSetDopplerLevel(UAudioComponent* Instance, float DopplerLevel)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnityDopplerLevel(DopplerLevel);
}

float URedUdonExternLibrary::AudioSourceGetMinDistance(UAudioComponent* Instance)
{
	if (const URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->UnityMinDistance;
	return 0.0f;
}

void URedUdonExternLibrary::AudioSourceSetMinDistance(UAudioComponent* Instance, float MinDistance)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnityDistances(MinDistance, AudioSource->UnityMaxDistance);
}

float URedUdonExternLibrary::AudioSourceGetMaxDistance(UAudioComponent* Instance)
{
	if (const URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->UnityMaxDistance;
	return 0.0f;
}

void URedUdonExternLibrary::AudioSourceSetMaxDistance(UAudioComponent* Instance, float MaxDistance)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnityDistances(AudioSource->UnityMinDistance, MaxDistance);
}

float URedUdonExternLibrary::AudioSourceGetReverbZoneMix(UAudioComponent* Instance)
{
	if (const URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->UnityReverbZoneMix;
	return 0.0f;
}

void URedUdonExternLibrary::AudioSourceSetReverbZoneMix(UAudioComponent* Instance, float ReverbZoneMix)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnityReverbZoneMix(ReverbZoneMix);
}

int32 URedUdonExternLibrary::AudioSourceGetRolloffMode(UAudioComponent* Instance)
{
	if (const URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->UnityRolloffMode;
	return 0;
}

void URedUdonExternLibrary::AudioSourceSetRolloffMode(UAudioComponent* Instance, int32 RolloffMode)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnityRolloffMode(RolloffMode);
}

bool URedUdonExternLibrary::AudioSourceGetSpatialize(UAudioComponent* Instance)
{
	if (const URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->bUnitySpatialize;
	return Instance && Instance->bAllowSpatialization;
}

void URedUdonExternLibrary::AudioSourceSetSpatialize(UAudioComponent* Instance, bool bSpatialize)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnitySpatialize(bSpatialize);
	else if (Instance)
		Instance->bAllowSpatialization = bSpatialize;
}

float URedUdonExternLibrary::AudioSourceGetSpread(UAudioComponent* Instance)
{
	if (const URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->UnitySpread;
	return 0.0f;
}

void URedUdonExternLibrary::AudioSourceSetSpread(UAudioComponent* Instance, float Spread)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnitySpread(Spread);
}

URedUdonAudioCurve* URedUdonExternLibrary::AudioSourceGetCustomCurve(UAudioComponent* Instance, int32 CurveType)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		return AudioSource->GetUnityCurve(CurveType);
	return nullptr;
}

void URedUdonExternLibrary::AudioSourceSetCustomCurve(UAudioComponent* Instance, int32 CurveType, URedUdonAudioCurve* Curve)
{
	if (URedUdonAudioComponent* AudioSource = Cast<URedUdonAudioComponent>(Instance))
		AudioSource->SetUnityCurve(CurveType, Curve);
}

bool URedUdonExternLibrary::ParticleSystemGetIsPlaying(UActorComponent* Instance)
{
	return Instance && Instance->IsActive();
}

float URedUdonExternLibrary::SliderGetMaxValue(USlider* Instance) { return Instance ? Instance->GetMaxValue() : 0.0f; }
float URedUdonExternLibrary::SliderGetValue(USlider* Instance) { return Instance ? Instance->GetValue() : 0.0f; }
void  URedUdonExternLibrary::SliderSetValue(USlider* Instance, float Value)
{
	if (Instance)
		Instance->SetValue(Value);
}
bool URedUdonExternLibrary::ToggleGetIsOn(UCheckBox* Instance) { return Instance && Instance->IsChecked(); }
void URedUdonExternLibrary::ToggleSetIsOn(UCheckBox* Instance, bool bIsOn)
{
	if (Instance)
		Instance->SetIsChecked(bIsOn);
}
void URedUdonExternLibrary::TextSetText(UTextBlock* Instance, const FString& Text)
{
	if (Instance)
		Instance->SetText(FText::FromString(Text));
}
int32 URedUdonExternLibrary::InputEventArgsGetHandType(UObject*) { return 0; }

bool URedUdonExternLibrary::NetworkingIsOwner(AActor* GameObject)
{
	URedUdonBehaviourComponent* Behaviour		= FRedUdonVM::GetExecutingBehaviour();
	APlayerController*			LocalController = Behaviour && Behaviour->GetWorld()
													  ? Behaviour->GetWorld()->GetFirstPlayerController()
													  : nullptr;
	return GameObject && LocalController && (GameObject->GetOwner() == LocalController || GameObject->GetOwner() == LocalController->GetPawn());
}

bool  URedUdonExternLibrary::UtilitiesIsValid(UObject* Instance) { return IsValid(Instance); }
int32 URedUdonExternLibrary::ShaderPropertyToId(const FString& Name) { return static_cast<int32>(GetTypeHash(FName(Name))); }
void  URedUdonExternLibrary::ShaderSetGlobalFloat(int32, float) {}
void  URedUdonExternLibrary::ShaderSetGlobalInteger(int32, int32) {}
void  URedUdonExternLibrary::ShaderSetGlobalTexture(int32, UObject*) {}
void  URedUdonExternLibrary::ShaderSetGlobalMatrixArray(int32, const TArray<FMatrix>&) {}
void  URedUdonExternLibrary::GraphicsBlit(UObject*, UObject*) {}
void  URedUdonExternLibrary::GraphicsBlitMaterial(UObject*, UObject*, UObject*) {}
int32 URedUdonExternLibrary::RandomRangeInt(int32 MinInclusive, int32 MaxExclusive)
{
	return MaxExclusive > MinInclusive ? FMath::RandRange(MinInclusive, MaxExclusive - 1) : MinInclusive;
}

URedUdonAsyncGPUReadbackRequest* URedUdonExternLibrary::AsyncGPUReadbackRequest(
	UObject* Source, int32 MipIndex, int32, URedUdonBehaviourComponent* Callback)
{
	URedUdonBehaviourComponent*		 Behaviour = FRedUdonVM::GetExecutingBehaviour();
	URedUdonAsyncGPUReadbackRequest* Request   = NewObject<URedUdonAsyncGPUReadbackRequest>(
		  Behaviour ? static_cast<UObject*>(Behaviour) : GetTransientPackage());
	if (UTextureRenderTarget2D* RenderTarget = Cast<UTextureRenderTarget2D>(Source))
	{
		if (FTextureRenderTargetResource* Resource = RenderTarget->GameThread_GetRenderTargetResource())
		{
			Request->bHasError = !Resource->ReadLinearColorPixels(Request->Colors);
		}
	}
	else if (UTexture2D* Texture = Cast<UTexture2D>(Source))
	{
		FTexturePlatformData* PlatformData = Texture->GetPlatformData();
		if (PlatformData && PlatformData->Mips.IsValidIndex(MipIndex))
		{
			FTexture2DMipMap& Mip		 = PlatformData->Mips[MipIndex];
			const int32		  PixelCount = Mip.SizeX * Mip.SizeY;
			const void*		  RawData	 = Mip.BulkData.LockReadOnly();
			if (RawData && PixelCount > 0)
			{
				Request->Colors.SetNumUninitialized(PixelCount);
				switch (PlatformData->PixelFormat)
				{
				case PF_B8G8R8A8:
				{
					const FColor* Pixels = static_cast<const FColor*>(RawData);
					for (int32 Index = 0; Index < PixelCount; ++Index)
						Request->Colors[Index] = FLinearColor(Pixels[Index]);
					Request->bHasError = false;
					break;
				}
				case PF_R8G8B8A8:
				{
					const uint8* Pixels = static_cast<const uint8*>(RawData);
					for (int32 Index = 0; Index < PixelCount; ++Index)
					{
						const uint8* Pixel	   = Pixels + Index * 4;
						Request->Colors[Index] = FLinearColor(
							Pixel[0] / 255.0f, Pixel[1] / 255.0f, Pixel[2] / 255.0f, Pixel[3] / 255.0f);
					}
					Request->bHasError = false;
					break;
				}
				case PF_G8:
				{
					const uint8* Pixels = static_cast<const uint8*>(RawData);
					for (int32 Index = 0; Index < PixelCount; ++Index)
					{
						const float Value	   = Pixels[Index] / 255.0f;
						Request->Colors[Index] = FLinearColor(Value, Value, Value, 1.0f);
					}
					Request->bHasError = false;
					break;
				}
				case PF_FloatRGBA:
				{
					const FFloat16Color* Pixels = static_cast<const FFloat16Color*>(RawData);
					for (int32 Index = 0; Index < PixelCount; ++Index)
						Request->Colors[Index] = Pixels[Index].GetFloats();
					Request->bHasError = false;
					break;
				}
				default:
					Request->Colors.Reset();
					break;
				}
			}
			Mip.BulkData.Unlock();
		}
	}

	if (Callback)
	{
		FRedUdonValue RequestValue;
		RequestValue.Type	= ERedUdonValueType::Object;
		RequestValue.Object = Request;
		Callback->SetProgramVariable(TEXT("__0_request__param"), RequestValue);
		Callback->SetProgramVariable(TEXT("_onAsyncGpuReadbackCompleteRequest"), RequestValue);
		Callback->SendCustomEventDelayedFrames(TEXT("_onAsyncGpuReadbackComplete"), 1);
	}
	return Request;
}

bool URedUdonExternLibrary::AsyncGPUReadbackGetHasError(URedUdonAsyncGPUReadbackRequest* Instance)
{
	return !Instance || Instance->bHasError;
}

bool URedUdonExternLibrary::AsyncGPUReadbackTryGetData(
	URedUdonAsyncGPUReadbackRequest* Instance, TArray<FLinearColor>& Data, int32 StartIndex)
{
	if (!Instance || Instance->bHasError || StartIndex < 0 || StartIndex > Data.Num() || Instance->Colors.Num() > Data.Num() - StartIndex)
	{
		return false;
	}
	for (int32 Index = 0; Index < Instance->Colors.Num(); ++Index)
	{
		Data[StartIndex + Index] = Instance->Colors[Index];
	}
	return true;
}

template <typename T>
T* URedUdonExternLibrary::NewUdonRuntimeObject()
{
	URedUdonBehaviourComponent* Behaviour = FRedUdonVM::GetExecutingBehaviour();
	return NewObject<T>(Behaviour ? static_cast<UObject*>(Behaviour) : GetTransientPackage());
}

URedUdonDataDictionary* URedUdonExternLibrary::DataDictionaryConstruct() { return NewUdonRuntimeObject<URedUdonDataDictionary>(); }
int32					URedUdonExternLibrary::DataDictionaryGetCount(URedUdonDataDictionary* Instance) { return Instance ? Instance->Values.Num() : 0; }
void					URedUdonExternLibrary::DataDictionaryAdd(URedUdonDataDictionary* Instance, URedUdonDataToken* Key, URedUdonDataToken* Value)
{
	if (!Instance || !Key)
		return;
	const FString CanonicalKey = Key->MakeKey();
	Instance->Keys.Add(CanonicalKey, Key);
	Instance->Values.Add(CanonicalKey, Value);
}
void URedUdonExternLibrary::DataDictionaryClear(URedUdonDataDictionary* Instance)
{
	if (Instance)
	{
		Instance->Values.Reset();
		Instance->Keys.Reset();
	}
}
URedUdonDataToken* URedUdonExternLibrary::DataDictionaryGetItem(URedUdonDataDictionary* Instance, URedUdonDataToken* Key)
{
	if (!Instance || !Key)
		return nullptr;
	const TObjectPtr<URedUdonDataToken>* Found = Instance->Values.Find(Key->MakeKey());
	return Found ? Found->Get() : nullptr;
}
URedUdonDataList* URedUdonExternLibrary::DataDictionaryGetKeys(URedUdonDataDictionary* Instance)
{
	URedUdonDataList* Result = NewUdonRuntimeObject<URedUdonDataList>();
	if (Instance)
		for (const TPair<FString, TObjectPtr<URedUdonDataToken>>& Pair : Instance->Keys)
			Result->Items.Add(Pair.Value);
	return Result;
}
int32			   URedUdonExternLibrary::DataListGetCount(URedUdonDataList* Instance) { return Instance ? Instance->Items.Num() : 0; }
URedUdonDataToken* URedUdonExternLibrary::DataListGetItem(URedUdonDataList* Instance, int32 Index)
{
	return Instance && Instance->Items.IsValidIndex(Index) ? Instance->Items[Index].Get() : nullptr;
}
URedUdonDataToken* URedUdonExternLibrary::DataTokenFromString(const FString& Value)
{
	URedUdonDataToken* Result = NewUdonRuntimeObject<URedUdonDataToken>();
	Result->Type			  = ERedUdonDataTokenType::String;
	Result->String			  = Value;
	return Result;
}
URedUdonDataToken* URedUdonExternLibrary::DataTokenFromInt(int32 Value)
{
	URedUdonDataToken* Result = NewUdonRuntimeObject<URedUdonDataToken>();
	Result->Type			  = ERedUdonDataTokenType::Int32;
	Result->Int32			  = Value;
	return Result;
}
URedUdonDataToken* URedUdonExternLibrary::DataTokenFromFloat(float Value)
{
	URedUdonDataToken* Result = NewUdonRuntimeObject<URedUdonDataToken>();
	Result->Type			  = ERedUdonDataTokenType::Float;
	Result->Float			  = Value;
	return Result;
}
URedUdonDataToken* URedUdonExternLibrary::DataTokenFromDictionary(URedUdonDataDictionary* Value)
{
	URedUdonDataToken* Result = NewUdonRuntimeObject<URedUdonDataToken>();
	Result->Type			  = ERedUdonDataTokenType::Dictionary;
	Result->Dictionary		  = Value;
	return Result;
}
FString					URedUdonExternLibrary::DataTokenGetString(URedUdonDataToken* Instance) { return Instance ? Instance->String : FString(); }
int32					URedUdonExternLibrary::DataTokenGetInt(URedUdonDataToken* Instance) { return Instance ? Instance->Int32 : 0; }
float					URedUdonExternLibrary::DataTokenGetFloat(URedUdonDataToken* Instance) { return Instance ? Instance->Float : 0.0f; }
URedUdonDataDictionary* URedUdonExternLibrary::DataTokenGetDictionary(URedUdonDataToken* Instance) { return Instance ? Instance->Dictionary.Get() : nullptr; }

URedUdonVideoPlayer* URedUdonExternLibrary::ResolveVideoPlayer(UObject* Instance)
{
	if (URedUdonVideoPlayer* VideoPlayer = Cast<URedUdonVideoPlayer>(Instance))
		return VideoPlayer;
	URedUdonBehaviourComponent* Behaviour = FRedUdonVM::GetExecutingBehaviour();
	if (URedUdonAVProVideoPlayerComponent* AVProPlayer = Cast<URedUdonAVProVideoPlayerComponent>(Instance))
	{
		return AVProPlayer->GetOrCreateVideoPlayer(Behaviour);
	}
	if (URedUdonBehaviourComponent* TargetBehaviour = Cast<URedUdonBehaviourComponent>(Instance))
	{
		FRedUdonValue ReferencedPlayer;
		if (TargetBehaviour->GetProgramVariable(TEXT("videoPlayer"), ReferencedPlayer) &&
			ReferencedPlayer.Object && ReferencedPlayer.Object != TargetBehaviour &&
			!ReferencedPlayer.Object->IsA<URedUdonBehaviourComponent>())
		{
			if (URedUdonVideoPlayer* Player = ResolveVideoPlayer(ReferencedPlayer.Object))
			{
				return Player;
			}
		}
		return TargetBehaviour->GetOrCreateVideoPlayer(Instance);
	}
	return Behaviour ? Behaviour->GetOrCreateVideoPlayer(Instance) : nullptr;
}

FString		 URedUdonExternLibrary::UrlGet(URedUdonUrl* Instance) { return Instance ? Instance->Url : FString(); }
URedUdonUrl* URedUdonExternLibrary::UrlGetEmpty() { return NewUdonRuntimeObject<URedUdonUrl>(); }
bool		 URedUdonExternLibrary::VideoPlayerGetEnableAutomaticResync(UObject* Instance)
{
	URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance);
	return Player && Player->bEnableAutomaticResync;
}
void URedUdonExternLibrary::VideoPlayerSetEnableAutomaticResync(UObject* Instance, bool bEnabled)
{
	if (URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance))
		Player->bEnableAutomaticResync = bEnabled;
}
bool URedUdonExternLibrary::VideoPlayerGetIsPlaying(UObject* Instance)
{
	URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance);
	return Player && Player->IsPlaying();
}
bool URedUdonExternLibrary::VideoPlayerGetIsReady(UObject* Instance)
{
	URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance);
	return Player && Player->IsReady();
}
bool URedUdonExternLibrary::VideoPlayerGetLoop(UObject* Instance)
{
	const URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance);
	return Player && Player->bLoop;
}
void URedUdonExternLibrary::VideoPlayerSetLoop(UObject* Instance, bool bLoop)
{
	if (URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance))
	{
		Player->SetLooping(bLoop);
	}
}
float URedUdonExternLibrary::VideoPlayerGetDuration(UObject* Instance)
{
	URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance);
	return Player ? Player->GetDuration() : 0.0f;
}
float URedUdonExternLibrary::VideoPlayerGetTime(UObject* Instance)
{
	URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance);
	return Player ? Player->GetTime() : 0.0f;
}
void URedUdonExternLibrary::VideoPlayerSetTime(UObject* Instance, float TimeSeconds)
{
	if (URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance))
		Player->SetTime(TimeSeconds);
}
void URedUdonExternLibrary::VideoPlayerLoadUrl(UObject* Instance, URedUdonUrl* Url)
{
	if (URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance))
	{
		Player->OpenUrl(Url ? Url->Url : FString());
	}
}
void URedUdonExternLibrary::VideoPlayerPlay(UObject* Instance)
{
	if (URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance))
		Player->Play();
}
void URedUdonExternLibrary::VideoPlayerPause(UObject* Instance)
{
	if (URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance))
		Player->Pause();
}
void URedUdonExternLibrary::VideoPlayerStop(UObject* Instance)
{
	if (URedUdonVideoPlayer* Player = ResolveVideoPlayer(Instance))
	{
		Player->Stop();
	}
}

void URedUdonExternLibrary::NetworkingSetOwner(URedUdonPlayerApi* Player, AActor* GameObject)
{
	if (GameObject)
	{
		GameObject->SetOwner(Player ? Player->GetPlayerController() : nullptr);
	}
}

URedUdonPlayerApi* URedUdonExternLibrary::NetworkingGetOwner(AActor* GameObject)
{
	if (!GameObject)
	{
		return nullptr;
	}
	APlayerController* Controller = Cast<APlayerController>(GameObject->GetOwner());
	if (!Controller)
	{
		const APawn* Pawn = Cast<APawn>(GameObject->GetOwner());
		Controller		  = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	}
	return MakePlayerApi(Controller);
}

void URedUdonExternLibrary::SendCustomNetworkEvent(
	URedUdonBehaviourComponent* Instance, int32, const FString& EventName)
{
	// RedUnityGame currently runs a local world. Preserve Udon ordering by routing
	// the event through the same queue; a network transport can replace this boundary later.
	if (Instance)
		Instance->SendCustomEvent(FName(EventName));
}

bool URedUdonExternLibrary::UnityObjectIsValid(UObject* Instance)
{
	return IsValid(Instance);
}

bool URedUdonExternLibrary::ObjectInequality(UObject* A, UObject* B) { return A != B; }
