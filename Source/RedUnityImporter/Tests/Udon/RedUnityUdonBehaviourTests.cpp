#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/Base64.h"
#include "Udon/RedUdonVideoPlayer.h"
#include "World/Components/RedUnityUdonBehaviour.h"

namespace
{
class FRedUnityUdonBehaviourTestPrivate final
{
public:
	static constexpr uint8 OdinObject			 = 0x01;
	static constexpr uint8 OdinExternalReference = 0x0B;

	static void AppendUInt32(TArray<uint8>& Data, uint32 Value)
	{
		Data.Add(static_cast<uint8>(Value));
		Data.Add(static_cast<uint8>(Value >> 8));
		Data.Add(static_cast<uint8>(Value >> 16));
		Data.Add(static_cast<uint8>(Value >> 24));
	}

	static void AppendUtf16(TArray<uint8>& Data, const TCHAR* Text)
	{
		for (int32 Index = 0; Text[Index] != 0; ++Index)
		{
			const uint16 CodeUnit = static_cast<uint16>(Text[Index]);
			Data.Add(static_cast<uint8>(CodeUnit));
			Data.Add(static_cast<uint8>(CodeUnit >> 8));
		}
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUnityUdonVrcUrlDecodeTest,
	"RedUnityImporter.Udon.PublicVariables.VRCUrl",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUnityUdonVrcUrlDecodeTest::RunTest(const FString& Parameters)
{
	TArray<uint8> Data;
	const FString ExpectedUrl = TEXT("https://test.test/fireworks/video.mp4");
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("SymbolName"));
	Data.Add(0x01);
	FRedUnityUdonBehaviourTestPrivate::AppendUInt32(Data, 9);
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("staticUrl"));
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("type"));
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("VRC.SDKBase.VRCUrl, VRCSDKBase"));
	Data.Add(FRedUnityUdonBehaviourTestPrivate::OdinObject);
	Data.AddZeroed(5);
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("Value"));
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("url"));
	Data.Add(0x01);
	FRedUnityUdonBehaviourTestPrivate::AppendUInt32(Data, ExpectedUrl.Len());
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, *ExpectedUrl);

	TMap<FName, FRedUdonValue> Variables;
	const int32				   DecodedCount = URedUnityUdonBehaviour::DecodePublicVariablesForAutomation(
		   FBase64::Encode(Data),
		   {},
		   GetTransientPackage(),
		   Variables);
	TestEqual(TEXT("Decoded variable count"), DecodedCount, 1);
	const FRedUdonValue* StaticUrlValue = Variables.Find(TEXT("staticUrl"));
	TestNotNull(TEXT("staticUrl exists"), StaticUrlValue);
	if (StaticUrlValue)
	{
		TestEqual(TEXT("VRCUrl uses inline-object storage"), StaticUrlValue->ObjectStorage, ERedUdonObjectStorage::InlineObject);
		TestEqual(
			TEXT("VRCUrl runtime object aliases the inline object"),
			StaticUrlValue->Object.Get(),
			static_cast<UObject*>(StaticUrlValue->InlineObject.Get()));
	}
	const URedUdonUrl* Url = StaticUrlValue ? Cast<URedUdonUrl>(StaticUrlValue->Object) : nullptr;
	TestNotNull(TEXT("staticUrl is VRCUrl"), Url);
	if (Url)
	{
		TestEqual(TEXT("VRCUrl value"), Url->Url, ExpectedUrl);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUnityUdonExternalReferenceDecodeTest,
	"RedUnityImporter.Udon.PublicVariables.ExternalReference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUnityUdonExternalReferenceDecodeTest::RunTest(const FString& Parameters)
{
	TArray<uint8> Data;
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("SymbolName"));
	Data.Add(0x01);
	FRedUnityUdonBehaviourTestPrivate::AppendUInt32(Data, 15);
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("staticUrlSource"));
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("type"));
	Data.Add(0x01);
	FRedUnityUdonBehaviourTestPrivate::AppendUInt32(Data, 32);
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("VRC.Udon.UdonBehaviour, VRC.Udon"));
	Data.Add(FRedUnityUdonBehaviourTestPrivate::OdinExternalReference);
	Data.Add(0x01);
	FRedUnityUdonBehaviourTestPrivate::AppendUInt32(Data, 5);
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("Value"));
	FRedUnityUdonBehaviourTestPrivate::AppendUInt32(Data, 0);

	URedUdonProgram*			ExpectedObject = NewObject<URedUdonProgram>();
	TArray<TObjectPtr<UObject>> ObjectReferences;
	ObjectReferences.Add(ExpectedObject);
	TMap<FName, FRedUdonValue> Variables;
	const int32				   DecodedCount = URedUnityUdonBehaviour::DecodePublicVariablesForAutomation(
		   FBase64::Encode(Data),
		   ObjectReferences,
		   GetTransientPackage(),
		   Variables);

	TestEqual(TEXT("Decoded variable count"), DecodedCount, 1);
	const FRedUdonValue* Value = Variables.Find(TEXT("staticUrlSource"));
	TestNotNull(TEXT("staticUrlSource exists"), Value);
	if (Value)
	{
		TestEqual(TEXT("External UObject initially uses object-reference storage"), Value->ObjectStorage, ERedUdonObjectStorage::ObjectReference);
		TestEqual(TEXT("External reference resolves by index"), Value->Object.Get(), static_cast<UObject*>(ExpectedObject));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRedUnityUdonEmptyObjectArrayDecodeTest,
	"RedUnityImporter.Udon.PublicVariables.EmptyObjectArray",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRedUnityUdonEmptyObjectArrayDecodeTest::RunTest(const FString& Parameters)
{
	TArray<uint8> Data;
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("SymbolName"));
	Data.Add(0x01);
	FRedUnityUdonBehaviourTestPrivate::AppendUInt32(Data, 7);
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("sources"));
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("type"));
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("UnityEngine.Component[], UnityEngine.CoreModule"));
	Data.Add(FRedUnityUdonBehaviourTestPrivate::OdinObject);
	Data.AddZeroed(5);
	FRedUnityUdonBehaviourTestPrivate::AppendUtf16(Data, TEXT("Value"));
	// The original Fireworks Video Manager stores an empty Component[]. Odin
	// emits no external object reference for such a collection.
	Data.AddZeroed(6);

	TMap<FName, FRedUdonValue> Variables;
	const int32				   DecodedCount = URedUnityUdonBehaviour::DecodePublicVariablesForAutomation(
		   FBase64::Encode(Data),
		   {},
		   GetTransientPackage(),
		   Variables);

	TestEqual(TEXT("Decoded variable count"), DecodedCount, 1);
	const FRedUdonValue* Sources = Variables.Find(TEXT("sources"));
	TestNotNull(TEXT("sources exists"), Sources);
	if (Sources)
	{
		TestEqual(TEXT("sources remains an object array"), Sources->Type, ERedUdonValueType::ObjectArray);
		TestEqual(TEXT("sources is empty"), Sources->Objects.Num(), 0);
	}
	return true;
}

#endif
