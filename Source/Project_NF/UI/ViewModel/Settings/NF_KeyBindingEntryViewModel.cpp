#include "UI/ViewModel/Settings/NF_KeyBindingEntryViewModel.h"
#include "UI/ViewModel/Settings/NF_OptionsViewModel.h"
#include "Core/Settings/Input/NF_KeyBindingSubsystem.h"

void UNF_KeyBindingEntryViewModel::Setup(UNF_OptionsViewModel* InOwner, FName InBindingId, const FText& InActionName)
{
	Owner = InOwner;
	BindingId = InBindingId;
	UE_MVVM_SET_PROPERTY_VALUE(ActionName, InActionName);
}

void UNF_KeyBindingEntryViewModel::Refresh(const FKey& InCurrentKey, bool bInIsDefault)
{
	UE_MVVM_SET_PROPERTY_VALUE(CurrentKey, InCurrentKey);
	UE_MVVM_SET_PROPERTY_VALUE(bCanReset, !bInIsDefault);
	UpdateKeyName();
}

void UNF_KeyBindingEntryViewModel::SetIsWaitingForKey(bool bWaiting)
{
	UE_MVVM_SET_PROPERTY_VALUE(bIsWaitingForKey, bWaiting);
	UpdateKeyName();
}

void UNF_KeyBindingEntryViewModel::UpdateKeyName()
{
	const FText NewName = bIsWaitingForKey
		? FText::FromString(TEXT("> 키 입력 <"))
		: UNF_KeyBindingSubsystem::GetKeyDisplayText(CurrentKey);
	UE_MVVM_SET_PROPERTY_VALUE(KeyName, NewName);
}

void UNF_KeyBindingEntryViewModel::BeginRebind()
{
	if (UNF_OptionsViewModel* OwnerVM = Owner.Get()) OwnerVM->BeginKeyRebind(BindingId);
}

void UNF_KeyBindingEntryViewModel::ResetToDefault()
{
	if (UNF_OptionsViewModel* OwnerVM = Owner.Get()) OwnerVM->ResetKeyBinding(BindingId);
}
