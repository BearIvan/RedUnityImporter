// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Modules/ModuleManager.h"

class URedUdonBehaviourComponent;

class FRedUnityImporterModule : public IModuleInterface
{
public:

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void HandleUdonBreakpoint(URedUdonBehaviourComponent* Component, int32 Address);
	void HandleResumePIE(bool bIsSimulating);
	void HandleEndPIE(bool bIsSimulating);

	FDelegateHandle UdonBreakpointHitHandle;
	FDelegateHandle ResumePIEHandle;
	FDelegateHandle EndPIEHandle;
	TWeakObjectPtr<URedUdonBehaviourComponent> PausedUdonComponent;
	bool bHandlingPIEResume = false;
};
