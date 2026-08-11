#pragma once

#include "AssetDefinitionDefault.h"
#include "AssetDefinition_RedUdonProgram.generated.h"

UCLASS()
class UAssetDefinition_RedUdonProgram final : public UAssetDefinitionDefault
{
	GENERATED_BODY()

public:
	virtual FText									GetAssetDisplayName	() const override;
	virtual FLinearColor							GetAssetColor		() const override;
	virtual TSoftClassPtr<UObject>					GetAssetClass		() const override;
	virtual TConstArrayView<FAssetCategoryPath>		GetAssetCategories	() const override;
	virtual EAssetCommandResult						OpenAssets			(const FAssetOpenArgs& OpenArgs) const override;
};
