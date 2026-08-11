#include "RedUnityGame.h"

#include "Modules/ModuleManager.h"
#include "Udon/RedUdonExternLibrary.h"
#include "Udon/RedUdonExternRegistry.h"

class FRedUnityGameModule final : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		FRedUdonExternRegistry& Registry = FRedUdonExternRegistry::Get();
		Registry.Refresh();
		auto Register = [&Registry](const TCHAR* Signature, FName FunctionName)
		{
			Registry.Register(Signature, URedUdonExternLibrary::StaticClass(), FunctionName);
		};
		Registry.Register(
			TEXT("UnityEngineDebug.__Log__SystemObject__SystemVoid"),
			URedUdonExternLibrary::StaticClass(),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DebugLog));
		Register(TEXT("UnityEngineDebug.__LogWarning__SystemObject__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DebugLogWarning));
		Register(TEXT("UnityEngineDebug.__LogError__SystemObject__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DebugLogError));
		Registry.Register(
			TEXT("UnityEngineGameObject.__SetActive__SystemBoolean__SystemVoid"),
			URedUdonExternLibrary::StaticClass(),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, GameObjectSetActive));
		Register(TEXT("UnityEngineGameObject.__get_activeSelf__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, GameObjectGetActiveSelf));
		Register(TEXT("UnityEngineGameObject.__get_transform__UnityEngineTransform"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, GameObjectGetTransform));
		Register(TEXT("UnityEngineGameObject.__Find__SystemString__UnityEngineGameObject"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, GameObjectFind));
		Register(TEXT("UnityEngineGameObject.__get_activeInHierarchy__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, GameObjectGetActiveInHierarchy));
		Register(TEXT("UnityEngineGameObject.__GetComponent__SystemString__UnityEngineComponent"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, GameObjectGetComponentByName));
		Register(TEXT("UnityEngineComponent.__get_gameObject__UnityEngineGameObject"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetGameObject));
		Register(TEXT("UnityEngineComponent.__get_transform__UnityEngineTransform"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetTransform));
		Register(TEXT("UnityEngineObject.__get_name__SystemString"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ObjectGetName));
		Register(TEXT("UnityEngineObject.__ToString__SystemString"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ObjectToString));
		Register(TEXT("UnityEngineObject.__Destroy__UnityEngineObject__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ObjectDestroy));
		Register(TEXT("UnityEngineComponent.__GetComponent__SystemType__UnityEngineComponent"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetComponent));
		Register(TEXT("UnityEngineComponent.__GetComponentsInChildren__SystemType__UnityEngineComponentArray"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetComponentsInChildren));
		Register(TEXT("UnityEngineComponent.__GetComponent__T"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetComponentGeneric));
		Register(TEXT("UnityEngineComponent.__GetComponentInChildren__T"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetComponentInChildrenGeneric));
		Register(TEXT("UnityEngineComponent.__GetComponents__SystemType__UnityEngineComponentArray"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetComponentsGeneric));
		Register(TEXT("UnityEngineComponent.__GetComponentsInChildren__TArray"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetComponentsInChildrenGeneric));
		Register(TEXT("UnityEngineComponent.__GetComponentsInChildren__SystemBoolean__TArray"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetComponentsInChildrenIncludeInactive));
		Register(TEXT("UnityEngineComponent.__GetComponentsInParent__SystemType__UnityEngineComponentArray"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ComponentGetComponentsInParent));
		Registry.Register(
			TEXT("UnityEngineTransform.__get_position__UnityEngineVector3"),
			URedUdonExternLibrary::StaticClass(),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformGetPosition));
		Registry.Register(
			TEXT("UnityEngineTransform.__set_position__UnityEngineVector3__SystemVoid"),
			URedUdonExternLibrary::StaticClass(),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformSetPosition));
		Register(TEXT("UnityEngineTransform.__get_rotation__UnityEngineQuaternion"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformGetRotation));
		Register(TEXT("UnityEngineTransform.__set_rotation__UnityEngineQuaternion__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformSetRotation));
		Register(TEXT("UnityEngineTransform.__get_localPosition__UnityEngineVector3"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformGetLocalPosition));
		Register(TEXT("UnityEngineTransform.__set_localPosition__UnityEngineVector3__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformSetLocalPosition));
		Register(TEXT("UnityEngineTransform.__get_localRotation__UnityEngineQuaternion"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformGetLocalRotation));
		Register(TEXT("UnityEngineTransform.__set_localRotation__UnityEngineQuaternion__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformSetLocalRotation));
		Register(TEXT("UnityEngineTransform.__get_localScale__UnityEngineVector3"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformGetLocalScale));
		Register(TEXT("UnityEngineTransform.__set_localScale__UnityEngineVector3__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformSetLocalScale));
		Register(TEXT("UnityEngineTransform.__get_childCount__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformGetChildCount));
		Register(TEXT("UnityEngineTransform.__GetChild__SystemInt32__UnityEngineTransform"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformGetChild));
		Register(TEXT("UnityEngineTransform.__get_parent__UnityEngineTransform"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformGetParent));
		Register(TEXT("UnityEngineTransform.__Find__SystemString__UnityEngineTransform"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformFind));
		Register(TEXT("UnityEngineTransform.__SetParent__UnityEngineTransform_SystemBoolean__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformSetParent));
		Register(TEXT("UnityEngineTransform.__get_worldToLocalMatrix__UnityEngineMatrix4x4"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformGetWorldToLocalMatrix));
		Register(TEXT("UnityEngineTransform.__SetPositionAndRotation__UnityEngineVector3_UnityEngineQuaternion__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TransformSetPositionAndRotation));
		Register(TEXT("UnityEngineMatrix4x4.__set_Item__SystemInt32_SystemSingle__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Matrix4x4SetItem));
		Register(TEXT("VRCInstantiate.__Instantiate__UnityEngineGameObject__UnityEngineGameObject"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VrcInstantiate));

		Register(TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__SendCustomEvent__SystemString__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, SendCustomEvent));
		Register(TEXT("VRCUdonUdonBehaviour.__SendCustomEvent__SystemString__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, SendCustomEvent));
		Register(TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__get_enabled__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, UdonBehaviourGetEnabled));
		Register(TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__set_enabled__SystemBoolean__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, UdonBehaviourSetEnabled));
		Register(TEXT("VRCUdonUdonBehaviour.__get_enabled__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, UdonBehaviourGetEnabled));
		Register(TEXT("VRCUdonUdonBehaviour.__set_enabled__SystemBoolean__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, UdonBehaviourSetEnabled));
		Register(TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__SendCustomEventDelayedSeconds__SystemString_SystemSingle_VRCUdonCommonEnumsEventTiming__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, SendCustomEventDelayedSeconds));
		Register(TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__SendCustomEventDelayedFrames__SystemString_SystemInt32_VRCUdonCommonEnumsEventTiming__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, SendCustomEventDelayedFrames));
		Register(TEXT("VRCUdonCommonInterfacesIUdonEventReceiver.__SendCustomNetworkEvent__VRCUdonCommonInterfacesNetworkEventTarget_SystemString__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, SendCustomNetworkEvent));

		Register(TEXT("SystemInt32.__op_Addition__SystemInt32_SystemInt32__SystemInt32"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32Add));
		Register(TEXT("SystemInt32.__op_Subtraction__SystemInt32_SystemInt32__SystemInt32"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32Subtract));
		Register(TEXT("SystemInt32.__op_Multiplication__SystemInt32_SystemInt32__SystemInt32"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32Multiply));
		Register(TEXT("SystemInt32.__op_Division__SystemInt32_SystemInt32__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32Divide));
		Register(TEXT("SystemInt32.__op_Modulus__SystemInt32_SystemInt32__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32Modulo));
		Register(TEXT("SystemInt32.__op_Equality__SystemInt32_SystemInt32__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32Equality));
		Register(TEXT("SystemInt32.__op_Inequality__SystemInt32_SystemInt32__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32Inequality));
		Register(TEXT("SystemInt32.__op_LessThan__SystemInt32_SystemInt32__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32LessThan));
		Register(TEXT("SystemInt32.__op_GreaterThan__SystemInt32_SystemInt32__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32GreaterThan));
		Register(TEXT("SystemInt32.__op_LessThanOrEqual__SystemInt32_SystemInt32__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32LessThanOrEqual));
		Register(TEXT("SystemInt32.__op_GreaterThanOrEqual__SystemInt32_SystemInt32__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Int32GreaterThanOrEqual));
		Register(TEXT("SystemSingle.__op_Addition__SystemSingle_SystemSingle__SystemSingle"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, FloatAdd));
		Register(TEXT("SystemSingle.__op_Subtraction__SystemSingle_SystemSingle__SystemSingle"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, FloatSubtract));
		Register(TEXT("SystemSingle.__op_Multiplication__SystemSingle_SystemSingle__SystemSingle"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, FloatMultiply));
		Register(TEXT("SystemSingle.__op_Division__SystemSingle_SystemSingle__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, FloatDivide));
		Register(TEXT("SystemSingle.__op_Equality__SystemSingle_SystemSingle__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, FloatEquality));
		Register(TEXT("SystemSingle.__op_Inequality__SystemSingle_SystemSingle__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, FloatInequality));
		Register(TEXT("SystemSingle.__op_LessThan__SystemSingle_SystemSingle__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, FloatLessThan));
		Register(TEXT("SystemSingle.__op_GreaterThan__SystemSingle_SystemSingle__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, FloatGreaterThan));
		Register(TEXT("SystemSingle.__op_LessThanOrEqual__SystemSingle_SystemSingle__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, FloatLessThanOrEqual));
		Register(TEXT("UnityEngineMathf.__Clamp__SystemSingle_SystemSingle_SystemSingle__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, MathfClamp));
		Register(TEXT("UnityEngineMathf.__Clamp__SystemInt32_SystemInt32_SystemInt32__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, MathfClampInt));
		Register(TEXT("UnityEngineMathf.__Clamp01__SystemSingle__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, MathfClamp01));
		Register(TEXT("UnityEngineMathf.__Lerp__SystemSingle_SystemSingle_SystemSingle__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, MathfLerp));
		Register(TEXT("UnityEngineMathf.__FloorToInt__SystemSingle__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, MathfFloorToInt));
		Register(TEXT("UnityEngineMathf.__Round__SystemSingle__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, MathfRound));
		Register(TEXT("UnityEngineMathf.__Min__SystemInt32_SystemInt32__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, MathfMinInt));
		Register(TEXT("UnityEngineMathf.__Pow__SystemSingle_SystemSingle__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, MathfPow));
		Register(TEXT("UnityEngineMathf.__Exp__SystemSingle__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, MathfExp));
		Register(TEXT("UnityEngineMathf.__SmoothStep__SystemSingle_SystemSingle_SystemSingle__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, MathfSmoothStep));
		Register(TEXT("UnityEngineTime.__get_deltaTime__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TimeGetDeltaTime));
		Register(TEXT("UnityEngineTime.__get_time__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TimeGetTime));
		Register(TEXT("UnityEngineTime.__get_frameCount__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TimeGetFrameCount));
		Register(TEXT("UnityEngineVector3.__ctor__SystemSingle_SystemSingle_SystemSingle__UnityEngineVector3"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3Construct));
		Register(TEXT("UnityEngineVector3.__op_Addition__UnityEngineVector3_UnityEngineVector3__UnityEngineVector3"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3Add));
		Register(TEXT("UnityEngineVector3.__op_Subtraction__UnityEngineVector3_UnityEngineVector3__UnityEngineVector3"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3Subtract));
		Register(TEXT("UnityEngineVector3.__op_Multiply__UnityEngineVector3_SystemSingle__UnityEngineVector3"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3Multiply));
		Register(TEXT("UnityEngineVector3.__op_Division__UnityEngineVector3_SystemSingle__UnityEngineVector3"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3Divide));
		Register(TEXT("UnityEngineVector3.__op_Equality__UnityEngineVector3_UnityEngineVector3__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3Equality));
		Register(TEXT("UnityEngineVector3.__get_x__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3GetX));
		Register(TEXT("UnityEngineVector3.__get_y__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3GetY));
		Register(TEXT("UnityEngineVector3.__get_z__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3GetZ));
		Register(TEXT("UnityEngineQuaternion.__op_Multiply__UnityEngineQuaternion_UnityEngineVector3__UnityEngineVector3"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, QuaternionMultiplyVector));
		Register(TEXT("UnityEngineColor.__ctor__SystemSingle_SystemSingle_SystemSingle__UnityEngineColor"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ColorConstruct));
		Register(TEXT("UnityEngineColor.__ctor__SystemSingle_SystemSingle_SystemSingle_SystemSingle__UnityEngineColor"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ColorConstructAlpha));
		Register(TEXT("UnityEngineColor.__get_r__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ColorGetR));
		Register(TEXT("UnityEngineColor.__get_g__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ColorGetG));
		Register(TEXT("UnityEngineColor.__get_b__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ColorGetB));
		Register(TEXT("UnityEngineColor.__get_a__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ColorGetA));
		Register(TEXT("UnityEngineColor.__Lerp__UnityEngineColor_UnityEngineColor_SystemSingle__UnityEngineColor"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ColorLerp));
		Register(TEXT("UnityEngineColor.__op_Multiply__UnityEngineColor_SystemSingle__UnityEngineColor"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ColorMultiply));
		Register(TEXT("UnityEngineVector3.__get_magnitude__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3Magnitude));
		Register(TEXT("UnityEngineVector3.__get_normalized__UnityEngineVector3"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, Vector3Normalized));
		Register(TEXT("SystemString.__Concat__SystemString_SystemString__SystemString"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, StringConcat));
		Register(TEXT("SystemString.__op_Equality__SystemString_SystemString__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, StringEquality));
		Register(TEXT("SystemObject.__op_Equality__SystemObject_SystemObject__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ObjectEquality));
		Register(TEXT("UnityEngineObject.__op_Implicit__UnityEngineObject__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, UnityObjectIsValid));
		Register(TEXT("UnityEngineObject.__op_Equality__UnityEngineObject_UnityEngineObject__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ObjectEquality));
		Register(TEXT("UnityEngineObject.__op_Inequality__UnityEngineObject_UnityEngineObject__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ObjectInequality));
		Register(TEXT("VRCSDKBaseUtilities.__IsValid__SystemObject__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, UtilitiesIsValid));
		Register(TEXT("VRCSDKBaseVRCShader.__PropertyToID__SystemString__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ShaderPropertyToId));
		Register(TEXT("VRCSDKBaseVRCShader.__SetGlobalFloat__SystemInt32_SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ShaderSetGlobalFloat));
		Register(TEXT("VRCSDKBaseVRCShader.__SetGlobalInteger__SystemInt32_SystemInt32__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ShaderSetGlobalInteger));
		Register(TEXT("VRCSDKBaseVRCShader.__SetGlobalTexture__SystemInt32_UnityEngineTexture__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ShaderSetGlobalTexture));
		Register(TEXT("VRCSDKBaseVRCShader.__SetGlobalMatrixArray__SystemInt32_UnityEngineMatrix4x4Array__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ShaderSetGlobalMatrixArray));
		Register(TEXT("VRCSDKBaseVRCGraphics.__Blit__UnityEngineTexture_UnityEngineRenderTexture__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, GraphicsBlit));
		Register(TEXT("VRCSDKBaseVRCGraphics.__Blit__UnityEngineTexture_UnityEngineRenderTexture_UnityEngineMaterial__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, GraphicsBlitMaterial));
		Register(TEXT("UnityEngineRandom.__Range__SystemInt32_SystemInt32__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, RandomRangeInt));
		Register(TEXT("VRCSDK3RenderingVRCAsyncGPUReadback.__Request__UnityEngineTexture_SystemInt32_UnityEngineTextureFormat_VRCUdonCommonInterfacesIUdonEventReceiver__VRCSDK3RenderingVRCAsyncGPUReadbackRequest"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AsyncGPUReadbackRequest));
		Register(TEXT("VRCSDK3RenderingVRCAsyncGPUReadbackRequest.__get_hasError__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AsyncGPUReadbackGetHasError));
		Register(TEXT("VRCSDK3RenderingVRCAsyncGPUReadbackRequest.__TryGetData__UnityEngineColorArray_SystemInt32__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AsyncGPUReadbackTryGetData));

		Register(TEXT("VRCSDK3DataDataDictionary.__ctor____VRCSDK3DataDataDictionary"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataDictionaryConstruct));
		Register(TEXT("VRCSDK3DataDataDictionary.__get_Count__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataDictionaryGetCount));
		Register(TEXT("VRCSDK3DataDataDictionary.__Add__VRCSDK3DataDataToken_VRCSDK3DataDataToken__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataDictionaryAdd));
		Register(TEXT("VRCSDK3DataDataDictionary.__Clear__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataDictionaryClear));
		Register(TEXT("VRCSDK3DataDataDictionary.__get_Item__VRCSDK3DataDataToken__VRCSDK3DataDataToken"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataDictionaryGetItem));
		Register(TEXT("VRCSDK3DataDataDictionary.__GetKeys__VRCSDK3DataDataList"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataDictionaryGetKeys));
		Register(TEXT("VRCSDK3DataDataList.__get_Count__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataListGetCount));
		Register(TEXT("VRCSDK3DataDataList.__get_Item__SystemInt32__VRCSDK3DataDataToken"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataListGetItem));
		Register(TEXT("VRCSDK3DataDataToken.__op_Implicit__SystemString__VRCSDK3DataDataToken"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataTokenFromString));
		Register(TEXT("VRCSDK3DataDataToken.__op_Implicit__SystemInt32__VRCSDK3DataDataToken"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataTokenFromInt));
		Register(TEXT("VRCSDK3DataDataToken.__op_Implicit__SystemSingle__VRCSDK3DataDataToken"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataTokenFromFloat));
		Register(TEXT("VRCSDK3DataDataToken.__op_Implicit__VRCSDK3DataDataDictionary__VRCSDK3DataDataToken"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataTokenFromDictionary));
		Register(TEXT("VRCSDK3DataDataToken.__get_String__SystemString"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataTokenGetString));
		Register(TEXT("VRCSDK3DataDataToken.__get_Int__SystemInt32"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataTokenGetInt));
		Register(TEXT("VRCSDK3DataDataToken.__get_Float__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataTokenGetFloat));
		Register(TEXT("VRCSDK3DataDataToken.__get_DataDictionary__VRCSDK3DataDataDictionary"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, DataTokenGetDictionary));

		Register(TEXT("VRCSDKBaseVRCUrl.__Get__SystemString"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, UrlGet));
		Register(TEXT("VRCSDKBaseVRCUrl.__get_Empty__VRCSDKBaseVRCUrl"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, UrlGetEmpty));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__get_EnableAutomaticResync__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerGetEnableAutomaticResync));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__set_EnableAutomaticResync__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerSetEnableAutomaticResync));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__get_IsPlaying__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerGetIsPlaying));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__get_IsReady__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerGetIsReady));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__get_Loop__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerGetLoop));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__set_Loop__SystemBoolean__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerSetLoop));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__GetDuration__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerGetDuration));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__GetTime__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerGetTime));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__SetTime__SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerSetTime));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__LoadURL__VRCSDKBaseVRCUrl__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerLoadUrl));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__Play__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerPlay));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__Pause__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerPause));
		Register(TEXT("VRCSDK3VideoComponentsBaseBaseVRCVideoPlayer.__Stop__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, VideoPlayerStop));

		Register(TEXT("VRCSDKBaseNetworking.__get_LocalPlayer__VRCSDKBaseVRCPlayerApi"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, NetworkingGetLocalPlayer));
		Register(TEXT("VRCSDKBaseVRCPlayerApi.__GetPlayerById__SystemInt32__VRCSDKBaseVRCPlayerApi"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, PlayerGetById));
		Register(TEXT("VRCSDKBaseVRCPlayerApi.__GetTrackingData__VRCSDKBaseVRCPlayerApiTrackingDataType__VRCSDKBaseVRCPlayerApiTrackingData"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, PlayerGetTrackingData));
		Register(TEXT("VRCSDKBaseVRCPlayerApiTrackingData.__get_position__UnityEngineVector3"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TrackingDataGetPosition));
		Register(TEXT("VRCSDKBaseVRCPlayerApiTrackingData.__get_rotation__UnityEngineQuaternion"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TrackingDataGetRotation));
		Register(TEXT("VRCSDKBaseVRCPlayerApi.__IsValid__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, PlayerIsValid));
		Register(TEXT("VRCSDKBaseVRCPlayerApi.__get_isLocal__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, PlayerGetIsLocal));
		Register(TEXT("VRCSDKBaseVRCPlayerApi.__get_playerId__SystemInt32"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, PlayerGetPlayerId));
		Register(TEXT("VRCSDKBaseVRCPlayerApi.__get_displayName__SystemString"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, PlayerGetDisplayName));
		Register(TEXT("VRCSDKBaseVRCPlayerApi.__GetPosition__UnityEngineVector3"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, PlayerGetPosition));
		Register(TEXT("VRCSDKBaseVRCPlayerApi.__GetRotation__UnityEngineQuaternion"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, PlayerGetRotation));
		Register(TEXT("VRCSDKBaseVRCPlayerApi.__IsUserInVR__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, PlayerIsUserInVR));
		Register(TEXT("VRCSDKBaseVRCPlayerApi.__PlayHapticEventInHand__VRCSDKBaseVRC_PickupPickupHand_SystemSingle_SystemSingle_SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, PlayerPlayHapticEventInHand));
		Register(TEXT("VRCSDKBaseNetworking.__IsOwner__UnityEngineGameObject__SystemBoolean"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, NetworkingIsOwner));
		Register(TEXT("VRCSDKBaseNetworking.__SetOwner__VRCSDKBaseVRCPlayerApi_UnityEngineGameObject__SystemVoid"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, NetworkingSetOwner));
		Register(TEXT("VRCSDKBaseNetworking.__GetOwner__UnityEngineGameObject__VRCSDKBaseVRCPlayerApi"),
			GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, NetworkingGetOwner));

		Register(TEXT("UnityEngineAudioSource.__get_volume__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetVolume));
		Register(TEXT("UnityEngineAudioSource.__set_volume__SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetVolume));
		Register(TEXT("UnityEngineAudioSource.__get_isPlaying__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetIsPlaying));
		Register(TEXT("UnityEngineAudioSource.__set_mute__SystemBoolean__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetMute));
		Register(TEXT("UnityEngineAudioSource.__get_spatialBlend__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetSpatialBlend));
		Register(TEXT("UnityEngineAudioSource.__set_spatialBlend__SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetSpatialBlend));
		Register(TEXT("UnityEngineAudioSource.__set_pitch__SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetPitch));
		Register(TEXT("UnityEngineAudioSource.__Play__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourcePlay));
		Register(TEXT("UnityEngineAudioSource.__PlayOneShot__UnityEngineAudioClip__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourcePlayOneShot));
		Register(TEXT("UnityEngineAudioSource.__Stop__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceStop));
		Register(TEXT("UnityEngineAudioSource.__set_enabled__SystemBoolean__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetEnabled));
		Register(TEXT("UnityEngineAudioSource.__get_dopplerLevel__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetDopplerLevel));
		Register(TEXT("UnityEngineAudioSource.__set_dopplerLevel__SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetDopplerLevel));
		Register(TEXT("UnityEngineAudioSource.__get_minDistance__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetMinDistance));
		Register(TEXT("UnityEngineAudioSource.__set_minDistance__SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetMinDistance));
		Register(TEXT("UnityEngineAudioSource.__get_maxDistance__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetMaxDistance));
		Register(TEXT("UnityEngineAudioSource.__set_maxDistance__SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetMaxDistance));
		Register(TEXT("UnityEngineAudioSource.__get_reverbZoneMix__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetReverbZoneMix));
		Register(TEXT("UnityEngineAudioSource.__set_reverbZoneMix__SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetReverbZoneMix));
		Register(TEXT("UnityEngineAudioSource.__get_rolloffMode__UnityEngineAudioRolloffMode"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetRolloffMode));
		Register(TEXT("UnityEngineAudioSource.__set_rolloffMode__UnityEngineAudioRolloffMode__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetRolloffMode));
		Register(TEXT("UnityEngineAudioSource.__get_spatialize__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetSpatialize));
		Register(TEXT("UnityEngineAudioSource.__set_spatialize__SystemBoolean__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetSpatialize));
		Register(TEXT("UnityEngineAudioSource.__get_spread__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetSpread));
		Register(TEXT("UnityEngineAudioSource.__set_spread__SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetSpread));
		Register(TEXT("UnityEngineAudioSource.__GetCustomCurve__UnityEngineAudioSourceCurveType__UnityEngineAnimationCurve"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceGetCustomCurve));
		Register(TEXT("UnityEngineAudioSource.__SetCustomCurve__UnityEngineAudioSourceCurveType_UnityEngineAnimationCurve__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, AudioSourceSetCustomCurve));
		Register(TEXT("UnityEngineUISlider.__get_maxValue__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, SliderGetMaxValue));
		Register(TEXT("UnityEngineUISlider.__get_value__SystemSingle"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, SliderGetValue));
		Register(TEXT("UnityEngineUISlider.__set_value__SystemSingle__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, SliderSetValue));
		Register(TEXT("UnityEngineUIToggle.__get_isOn__SystemBoolean"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ToggleGetIsOn));
		Register(TEXT("UnityEngineUIToggle.__set_isOn__SystemBoolean__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, ToggleSetIsOn));
		Register(TEXT("UnityEngineUIText.__set_text__SystemString__SystemVoid"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, TextSetText));
		Register(TEXT("VRCUdonCommonUdonInputEventArgs.__get_handType__VRCUdonCommonHandType"), GET_FUNCTION_NAME_CHECKED(URedUdonExternLibrary, InputEventArgsGetHandType));
	}
};

IMPLEMENT_MODULE(FRedUnityGameModule, RedUnityGame)
DEFINE_LOG_CATEGORY(LogRedUnityGame);
