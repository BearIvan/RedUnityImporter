#include "RedUnityAsset.h"

#include "RedUnityImporterSubsystem.h"
#include "RedUnityObject.h"
#include "RedUnityYamlParser.h"

void URedUnityAsset::YamlSerialize(const FRedUnityYamlValue& From)
{
	URedUnityImporterSubsystem* ImporterSubsystem = GetTypedOuter<URedUnityImporterSubsystem>();
	
	if (!ensure(ImporterSubsystem))
	{
		return;
	}
	
	TMap<URedUnityObject*,FRedUnityYamlValue*> Objects2Values;
	
	for (const auto &[Key,Value] : From.ObjectByID)
	{
		if (URedUnityObject* Object = ImporterSubsystem->NewObject(this,Value->ClassId,Key))
		{
			Objects2Values.Add(Object,Value.Get());
		}
	}
	
	for (auto &[Key,Value] : Objects2Values)
	{
		Key->YamlSerialize(*Value);
	}
	
}
