#include "RedUnityAsset.h"

#include "RedUnityImporterSubsystem.h"
#include "RedUnityObject.h"
#include "RedUnityYamlParser.h"

int64 URedUnityAsset::AllocateFileId()
{
	if (NextAllocatedFileId == INDEX_NONE)
	{
		NextAllocatedFileId = 1;
	}

	while (Objects.Contains(NextAllocatedFileId))
	{
		++NextAllocatedFileId;
	}

	return NextAllocatedFileId++;
}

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
		if (URedUnityObject* Object = ImporterSubsystem->NewObject(this, Value->ClassId, Key, Value.Get()))
		{
			Objects2Values.Add(Object,Value.Get());
		}
	}
	
	for (auto &[Key,Value] : Objects2Values)
	{
		Key->YamlSerialize(*Value);
	}
	
}
