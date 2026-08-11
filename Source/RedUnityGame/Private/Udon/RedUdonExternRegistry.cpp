#include "Udon/RedUdonExternRegistry.h"

#include "RedUnityGame.h"
#include "UObject/UObjectIterator.h"

const FName FRedUdonExternRegistry::NAME_RedUdonExtern = TEXT("RedUdonExtern");

FRedUdonExternRegistry& FRedUdonExternRegistry::Get()
{
	static FRedUdonExternRegistry Registry;
	return Registry;
}

void FRedUdonExternRegistry::Refresh()
{
	Functions.Reset();

#if WITH_EDITOR
	for (TObjectIterator<UClass> ClassIt; ClassIt; ++ClassIt)
	{
		UClass* Class = *ClassIt;
		if (!Class || Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
		{
			continue;
		}

		for (TFieldIterator<UFunction> FunctionIt(Class, EFieldIteratorFlags::ExcludeSuper); FunctionIt; ++FunctionIt)
		{
			UFunction* Function = *FunctionIt;
			if (!Function->HasMetaData(NAME_RedUdonExtern))
			{
				continue;
			}

			const FName ExternName(*Function->GetMetaData(NAME_RedUdonExtern));
			if (ExternName.IsNone())
			{
				UE_LOG(LogRedUnityGame, Error, TEXT("Udon extern function %s.%s has an empty RedUdonExtern name"), *Class->GetName(), *Function->GetName());
				continue;
			}

			if (const FRedUdonExternFunction* Existing = Functions.Find(ExternName))
			{
				UE_LOG(LogRedUnityGame, Error, TEXT("Duplicate Udon extern '%s': %s.%s and %s.%s"), *ExternName.ToString(), *Existing->OwnerClass->GetName(), *Existing->Function->GetName(), *Class->GetName(), *Function->GetName());
				continue;
			}

			FRedUdonExternFunction ExternFunction;
			ExternFunction.OwnerClass = Class;
			ExternFunction.Function	  = Function;
			Functions.Add(ExternName, ExternFunction);
		}
	}
#endif

	UE_LOG(LogRedUnityGame, Log, TEXT("Registered %d Udon extern functions"), Functions.Num());
}

bool FRedUdonExternRegistry::Register(FName ExternName, UClass* OwnerClass, FName FunctionName)
{
	if (ExternName.IsNone() || !OwnerClass)
	{
		return false;
	}

	UFunction* Function = OwnerClass->FindFunctionByName(FunctionName);
	if (!Function)
	{
		UE_LOG(
			LogRedUnityGame,
			Error,
			TEXT("Unable to register Udon extern '%s': function %s.%s was not found"),
			*ExternName.ToString(),
			*OwnerClass->GetName(),
			*FunctionName.ToString());
		return false;
	}

	if (const FRedUdonExternFunction* Existing = Functions.Find(ExternName))
	{
		if (Existing->OwnerClass == OwnerClass && Existing->Function == Function)
		{
			return true;
		}
		UE_LOG(
			LogRedUnityGame,
			Error,
			TEXT("Unable to register duplicate Udon extern '%s'"),
			*ExternName.ToString());
		return false;
	}

	FRedUdonExternFunction& Entry = Functions.Add(ExternName);
	Entry.OwnerClass			  = OwnerClass;
	Entry.Function				  = Function;
	return true;
}

const FRedUdonExternFunction* FRedUdonExternRegistry::Find(FName ExternName) const
{
	return Functions.Find(ExternName);
}
