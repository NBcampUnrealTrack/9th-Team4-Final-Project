#include "UI/Widget/NF_ScoreboardRowWidget.h"

#include "INotifyFieldValueChanged.h"
#include "MVVMSubsystem.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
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

    bool bShowDivider = false;
    if (IsValid(Entry))
    {
        bShowDivider = Entry->bShowTeamDivider;
    }
    ApplyTeamDividerGap(bShowDivider);

    IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);
}

void UNF_ScoreboardRowWidget::NativeOnEntryReleased()
{
    if (UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this))
    {
        View->SetViewModel(EntrySlot, TScriptInterface<INotifyFieldValueChanged>());
    }
    ApplyTeamDividerGap(false);
    IUserListEntry::NativeOnEntryReleased();
}

void UNF_ScoreboardRowWidget::ApplyTeamDividerGap(const bool bShowDivider)
{
    // 루트 SizeBox > Overlay 구조를 전제로 한다. 구분선은 Overlay 맨 위에 그대로 두고 나머지 내용만 아래로 민다.
    USizeBox* RootBox = Cast<USizeBox>(GetRootWidget());
    if (!IsValid(RootBox) || !IsValid(IMG_TeamDivider)) return;

    UOverlay* RowOverlay = Cast<UOverlay>(RootBox->GetContent());
    if (!IsValid(RowOverlay)) return;

    const int32 ChildCount = RowOverlay->GetChildrenCount();
    if (!bCachedBaseLayout)
    {
        BaseRowHeight = RootBox->GetHeightOverride();
        BasePaddings.SetNum(ChildCount);
        for (int32 Index = 0; Index < ChildCount; ++Index)
        {
            if (const UOverlaySlot* ChildSlot = Cast<UOverlaySlot>(RowOverlay->GetChildAt(Index)->Slot))
            {
                BasePaddings[Index] = ChildSlot->GetPadding();
            }
        }
        bCachedBaseLayout = true;
    }

    float Gap = 0.0f;
    if (bShowDivider)
    {
        Gap = FMath::Max(0.0f, TeamDividerGap);
    }

    RootBox->SetHeightOverride(BaseRowHeight + Gap);
    for (int32 Index = 0; Index < ChildCount && Index < BasePaddings.Num(); ++Index)
    {
        UWidget* Child = RowOverlay->GetChildAt(Index);
        if (Child == IMG_TeamDivider) continue;

        if (UOverlaySlot* ChildSlot = Cast<UOverlaySlot>(Child->Slot))
        {
            FMargin NewPadding = BasePaddings[Index];
            NewPadding.Top += Gap;
            ChildSlot->SetPadding(NewPadding);
        }
    }
}
