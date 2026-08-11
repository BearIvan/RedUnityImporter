#pragma once

#include "IPropertyTypeCustomization.h"

class AActor;
class IPropertyHandle;
class SComboButton;
class UActorComponent;

class FRedUdonComponentReferenceCustomization final : public IPropertyTypeCustomization
{
public:
	static TSharedRef<IPropertyTypeCustomization> MakeInstance();

	virtual void CustomizeHeader(
		TSharedRef<IPropertyHandle> PropertyHandle,
		FDetailWidgetRow& HeaderRow,
		IPropertyTypeCustomizationUtils& CustomizationUtils) override;
	virtual void CustomizeChildren(
		TSharedRef<IPropertyHandle> PropertyHandle,
		IDetailChildrenBuilder& ChildBuilder,
		IPropertyTypeCustomizationUtils& CustomizationUtils) override;

private:
	AActor* FindOwnerActor() const;
	UActorComponent* GetSelectedComponent() const;
	FText GetSelectedComponentText() const;
	TSharedRef<SWidget> MakePickerMenu();
	void SetSelectedComponent(const UActorComponent* Component);
	bool IsActorAllowed(const AActor* Actor) const;
	bool IsComponentAllowed(const UActorComponent* Component) const;
	void ClosePicker();

	TSharedPtr<IPropertyHandle> ReferenceHandle;
	TSharedPtr<SComboButton> PickerButton;
};
