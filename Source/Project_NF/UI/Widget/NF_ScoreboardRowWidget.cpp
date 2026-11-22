#include "UI/Widget/NF_ScoreboardRowWidget.h"

#include "INotifyFieldValueChanged.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "UI/ViewModel/GamePlay/NF_ScoreboardEntryViewModel.h"

namespace
{
    const FName EntrySlot(TEXT("ViewModel"));
}

void UNF_ScoreboardRowWidget::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    auto* Entry = Cast<UNF_ScoreboardEntryViewModel>(ListItemObject);
    UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
    TScriptInterface<INotifyFieldValueChanged> Source;
    Source.SetObject(Entry);
    Source.SetInterface(Cast<INotifyFieldValueChanged>(Entry));
    if (!View || !View->SetViewModel(EntrySlot, Source))
    {
        UE_LOG(LogTemp, Error, TEXT("%s requires a Manual NF_ScoreboardEntryViewModel named ViewModel."), *GetName());
    }
    IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);
}

void UNF_ScoreboardRowWidget::NativeOnEntryReleased()
{
    if (UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this))
    {
        View->SetViewModel(EntrySlot, TScriptInterface<INotifyFieldValueChanged>());
    }
    IUserListEntry::NativeOnEntryReleased();
}
