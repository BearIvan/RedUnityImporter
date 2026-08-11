#pragma once

#include "CoreMinimal.h"

struct FRedUdonExternFunction
{
	UClass*	   OwnerClass = nullptr;
	UFunction* Function	  = nullptr;

	explicit operator bool() const
	{
		return OwnerClass && Function;
	}
};

class REDUNITYGAME_API FRedUdonExternRegistry
{
public:
	static	FRedUdonExternRegistry&			Get();

			void							Refresh		();
			bool						  	Register	(FName ExternName, UClass* OwnerClass, FName FunctionName);
			const FRedUdonExternFunction* 	Find		(FName ExternName) const;

private:
	static const FName						NAME_RedUdonExtern;
	TMap<FName, FRedUdonExternFunction>		Functions;
};
