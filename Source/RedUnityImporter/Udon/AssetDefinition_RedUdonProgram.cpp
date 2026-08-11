#include "AssetDefinition_RedUdonProgram.h"

#include "Udon/RedUdonProgram.h"
#include "RedUdonProgramEditor.h"

#define LOCTEXT_NAMESPACE "AssetDefinition_RedUdonProgram"

FText UAssetDefinition_RedUdonProgram::GetAssetDisplayName() const
{
	return LOCTEXT("DisplayName", "Udon Program");
}

FLinearColor UAssetDefinition_RedUdonProgram::GetAssetColor() const
{
	return FLinearColor(0.25f, 0.7f, 1.0f);
}

TSoftClassPtr<UObject> UAssetDefinition_RedUdonProgram::GetAssetClass() const
{
	return URedUdonProgram::StaticClass();
}

TConstArrayView<FAssetCategoryPath> UAssetDefinition_RedUdonProgram::GetAssetCategories() const
{
	static const auto Categories = { FAssetCategoryPath(EAssetCategoryPaths::Misc) };
	return Categories;
}

EAssetCommandResult UAssetDefinition_RedUdonProgram::OpenAssets(const FAssetOpenArgs& OpenArgs) const
{
	for (URedUdonProgram* Program : OpenArgs.LoadObjects<URedUdonProgram>())
	{
		TSharedRef<FRedUdonProgramEditor> Editor = MakeShared<FRedUdonProgramEditor>();
		Editor->InitEditor(OpenArgs.GetToolkitMode(), OpenArgs.ToolkitHost, Program);
	}
	return EAssetCommandResult::Handled;
}

#undef LOCTEXT_NAMESPACE
