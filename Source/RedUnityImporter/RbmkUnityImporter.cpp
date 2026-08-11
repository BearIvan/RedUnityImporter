// Copyright Epic Games, Inc. All Rights Reserved.

#include "RbmkUnityImporter.h"
#include "PropertyEditorModule.h"
#include "Udon/RedUdonProgram.h"
#include "Udon/RedUdonProgramDetails.h"
#include "Udon/RedUdonBehaviourComponent.h"
#include "Udon/RedUdonComponentReferenceCustomization.h"
#include "Udon/RedUdonMCPToolLibrary.h"
#include "Udon/RedUdonProgramEditor.h"
#include "Editor.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/UObjectIterator.h"
#define LOCTEXT_NAMESPACE "FRbmkUnityImporterModule"

void FRedUnityImporterModule::StartupModule()
{
	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	PropertyEditor.RegisterCustomClassLayout(
		URedUdonProgram::StaticClass()->GetFName(),
		FOnGetDetailCustomizationInstance::CreateStatic(&FRedUdonProgramDetails::MakeInstance));
	PropertyEditor.RegisterCustomPropertyTypeLayout(
		FRedUdonComponentReference::StaticStruct()->GetFName(),
		FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FRedUdonComponentReferenceCustomization::MakeInstance));

	// Force creation of the native tool-library CDO so its functions are
	// registered even when no MCP Tool Library asset has been opened.
	GetMutableDefault<URedUdonMCPToolLibrary>()->RegisterTools();

	UdonBreakpointHitHandle = URedUdonBehaviourComponent::OnBreakpointHit().AddRaw(
		this,
		&FRedUnityImporterModule::HandleUdonBreakpoint);
	ResumePIEHandle = FEditorDelegates::ResumePIE.AddRaw(
		this,
		&FRedUnityImporterModule::HandleResumePIE);
	EndPIEHandle = FEditorDelegates::EndPIE.AddRaw(
		this,
		&FRedUnityImporterModule::HandleEndPIE);
}

void FRedUnityImporterModule::ShutdownModule()
{
	if (ResumePIEHandle.IsValid())
	{
		FEditorDelegates::ResumePIE.Remove(ResumePIEHandle);
		ResumePIEHandle.Reset();
	}
	if (EndPIEHandle.IsValid())
	{
		FEditorDelegates::EndPIE.Remove(EndPIEHandle);
		EndPIEHandle.Reset();
	}
	if (UdonBreakpointHitHandle.IsValid())
	{
		URedUdonBehaviourComponent::OnBreakpointHit().Remove(UdonBreakpointHitHandle);
		UdonBreakpointHitHandle.Reset();
	}
	if (UObjectInitialized())
	{
		GetMutableDefault<URedUdonMCPToolLibrary>()->DeregisterTools();
	}
	if (FModuleManager::Get().IsModuleLoaded(TEXT("PropertyEditor")))
	{
		FPropertyEditorModule& PropertyEditor = FModuleManager::GetModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		PropertyEditor.UnregisterCustomClassLayout(URedUdonProgram::StaticClass()->GetFName());
		PropertyEditor.UnregisterCustomPropertyTypeLayout(FRedUdonComponentReference::StaticStruct()->GetFName());
	}
}

void FRedUnityImporterModule::HandleUdonBreakpoint(
	URedUdonBehaviourComponent* Component,
	const int32 Address)
{
	if (!GEditor || !Component || !Component->GetWorld()
		|| !Component->GetWorld()->IsGameWorld())
	{
		return;
	}

	// Keep this state in the module rather than in an asset-editor window. A
	// runtime breakpoint must pause and resume with PIE even when its editor is
	// closed, is still opening, or currently displays another debug target.
	PausedUdonComponent = Component;
	const bool bPIEPaused = GEditor->SetPIEWorldsPaused(true);
	if (bPIEPaused)
	{
		// SetPIEWorldsPaused only changes UWorld::bDebugPauseExecution. The
		// matching session notification is what updates the global PIE toolbar
		// and makes Resume behave like the Blueprint debugger.
		GEditor->PlaySessionPaused();
	}
	UE_LOG(
		LogRedUnityImporter,
		Log,
		TEXT("Udon breakpoint hit: %s at 0x%08X (PIE pause changed: %s)"),
		*Component->GetPathName(),
		Address,
		bPIEPaused ? TEXT("true") : TEXT("false"));

	URedUdonProgram* AssetProgram = nullptr;
	for (TObjectIterator<URedUdonProgram> It; It; ++It)
	{
		if (It->IsAsset() && It->HasSameDebugIdentity(Component->Program))
		{
			AssetProgram = *It;
			break;
		}
	}
	if (AssetProgram)
	{
		GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(AssetProgram);
	}
	FRedUdonProgramEditor::FocusRuntimeBreakpoint(Component, Address);
}

void FRedUnityImporterModule::HandleResumePIE(bool)
{
	if (bHandlingPIEResume)
	{
		return;
	}

	URedUdonBehaviourComponent* Component = PausedUdonComponent.Get();
	if (!Component || !Component->IsDebugging())
	{
		PausedUdonComponent.Reset();
		return;
	}

	TGuardValue<bool> ResumeGuard(bHandlingPIEResume, true);
	static const TSet<int32> EmptyBreakpoints;
	const TSet<int32>& ActiveBreakpoints = Component->Program
		? Component->Program->GetDebugBreakpoints()
		: EmptyBreakpoints;
	const ERedUdonStepResult Result = Component->DebugContinue(ActiveBreakpoints);

	if (Result == ERedUdonStepResult::Breakpoint)
	{
		// The VM reached another breakpoint during the global Resume action.
		// Restore the global PIE pause immediately so game time cannot advance
		// independently from the paused Udon event.
		if (GEditor)
		{
			if (GEditor->SetPIEWorldsPaused(true))
			{
				GEditor->PlaySessionPaused();
			}
		}
	}
	else if (Result == ERedUdonStepResult::Halted || Result == ERedUdonStepResult::Error)
	{
		PausedUdonComponent.Reset();
	}
}

void FRedUnityImporterModule::HandleEndPIE(bool)
{
	PausedUdonComponent.Reset();
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FRedUnityImporterModule, RedUnityImporter)


DEFINE_LOG_CATEGORY(LogRedUnityImporter);
