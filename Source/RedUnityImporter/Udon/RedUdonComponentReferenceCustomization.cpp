#include "RedUdonComponentReferenceCustomization.h"

#include "DetailWidgetRow.h"
#include "GameFramework/Actor.h"
#include "IDetailChildrenBuilder.h"
#include "Kismet2/ComponentEditorUtils.h"
#include "PropertyCustomizationHelpers.h"
#include "Udon/RedUdonProgram.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RedUdonComponentReferenceCustomization"

TSharedRef<IPropertyTypeCustomization> FRedUdonComponentReferenceCustomization::MakeInstance()
{
	return MakeShared<FRedUdonComponentReferenceCustomization>();
}

void FRedUdonComponentReferenceCustomization::CustomizeHeader(
	TSharedRef<IPropertyHandle> PropertyHandle,
	FDetailWidgetRow& HeaderRow,
	IPropertyTypeCustomizationUtils& CustomizationUtils)
{
	ReferenceHandle = PropertyHandle;
	HeaderRow
		.NameContent()
		[
			PropertyHandle->CreatePropertyNameWidget()
		]
		.ValueContent()
		.MinDesiredWidth(260.0f)
		[
			SAssignNew(PickerButton, SComboButton)
			.IsEnabled_Lambda([PropertyHandle]() { return !PropertyHandle->IsEditConst(); })
			.OnGetMenuContent(this, &FRedUdonComponentReferenceCustomization::MakePickerMenu)
			.ButtonContent()
			[
				SNew(STextBlock)
				.Text(this, &FRedUdonComponentReferenceCustomization::GetSelectedComponentText)
			]
		];
}

void FRedUdonComponentReferenceCustomization::CustomizeChildren(
	TSharedRef<IPropertyHandle> PropertyHandle,
	IDetailChildrenBuilder& ChildBuilder,
	IPropertyTypeCustomizationUtils& CustomizationUtils)
{
}

AActor* FRedUdonComponentReferenceCustomization::FindOwnerActor() const
{
	if (!ReferenceHandle.IsValid())
	{
		return nullptr;
	}

	TArray<UObject*> OuterObjects;
	ReferenceHandle->GetOuterObjects(OuterObjects);
	for (UObject* Object : OuterObjects)
	{
		for (UObject* Outer = Object; Outer; Outer = Outer->GetOuter())
		{
			if (AActor* Actor = Cast<AActor>(Outer))
			{
				return Actor;
			}
			if (UActorComponent* Component = Cast<UActorComponent>(Outer))
			{
				if (AActor* Owner = Component->GetOwner())
				{
					return Owner;
				}
			}
		}
	}
	return nullptr;
}

UActorComponent* FRedUdonComponentReferenceCustomization::GetSelectedComponent() const
{
	if (!ReferenceHandle.IsValid())
	{
		return nullptr;
	}

	TArray<void*> RawData;
	ReferenceHandle->AccessRawData(RawData);
	if (RawData.Num() != 1 || !RawData[0])
	{
		return nullptr;
	}
	const FRedUdonComponentReference* Value = static_cast<const FRedUdonComponentReference*>(RawData[0]);
	return Value->Reference.GetComponent(FindOwnerActor());
}

FText FRedUdonComponentReferenceCustomization::GetSelectedComponentText() const
{
	if (const UActorComponent* Component = GetSelectedComponent())
	{
		const AActor* Owner = Component->GetOwner();
		return FText::FromString(FString::Printf(
			TEXT("%s / %s"),
			Owner ? *Owner->GetActorNameOrLabel() : TEXT("None"),
			*Component->GetName()));
	}
	return LOCTEXT("NoComponent", "None");
}

TSharedRef<SWidget> FRedUdonComponentReferenceCustomization::MakePickerMenu()
{
	AActor* Owner = FindOwnerActor();
	return PropertyCustomizationHelpers::MakeComponentPickerWithMenu(
		GetSelectedComponent(),
		true,
		FOnShouldFilterActor::CreateSP(this, &FRedUdonComponentReferenceCustomization::IsActorAllowed),
		FOnShouldFilterComponent::CreateSP(this, &FRedUdonComponentReferenceCustomization::IsComponentAllowed),
		FOnComponentSelected::CreateSP(this, &FRedUdonComponentReferenceCustomization::SetSelectedComponent),
		FSimpleDelegate::CreateSP(this, &FRedUdonComponentReferenceCustomization::ClosePicker),
		Owner ? Owner->GetWorld() : nullptr,
		true);
}

void FRedUdonComponentReferenceCustomization::SetSelectedComponent(const UActorComponent* Component)
{
	if (!ReferenceHandle.IsValid())
	{
		return;
	}

	const FComponentReference NewReference = FComponentEditorUtils::MakeComponentReference(FindOwnerActor(), Component);
	TArray<void*> RawData;
	ReferenceHandle->AccessRawData(RawData);
	ReferenceHandle->NotifyPreChange();
	for (void* RawValue : RawData)
	{
		if (RawValue)
		{
			static_cast<FRedUdonComponentReference*>(RawValue)->Reference = NewReference;
		}
	}
	ReferenceHandle->NotifyPostChange(EPropertyChangeType::ValueSet);
	ReferenceHandle->NotifyFinishedChangingProperties();
	ClosePicker();
}

bool FRedUdonComponentReferenceCustomization::IsActorAllowed(const AActor* Actor) const
{
	const AActor* Owner = FindOwnerActor();
	return Actor && (!Owner || Actor->GetLevel() == Owner->GetLevel());
}

bool FRedUdonComponentReferenceCustomization::IsComponentAllowed(const UActorComponent* Component) const
{
	return Component && Component->GetOwner() && IsActorAllowed(Component->GetOwner());
}

void FRedUdonComponentReferenceCustomization::ClosePicker()
{
	if (PickerButton.IsValid())
	{
		PickerButton->SetIsOpen(false);
	}
}

#undef LOCTEXT_NAMESPACE
