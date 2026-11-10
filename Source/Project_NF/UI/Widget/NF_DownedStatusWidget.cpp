#include "UI/Widget/NF_DownedStatusWidget.h"

#include "Components/ProgressBar.h"
#include "UI/ViewModel/Status/NF_DownedStatusViewModel.h"

void UNF_DownedStatusWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetDownedViewModel(ViewModel.Get());
}

void UNF_DownedStatusWidget::NativeDestruct()
{
    UnbindViewModel();
    Super::NativeDestruct();
}

void UNF_DownedStatusWidget::SetDownedViewModel(UNF_DownedStatusViewModel* InViewModel)
{
    UnbindViewModel();
    ViewModel = InViewModel;

    if (IsValid(ViewModel))
    {
        BindViewModelField(TEXT("HealthPercent"),HealthFieldId,HealthChangedHandle);
        BindViewModelField(TEXT("bShowDownedHealth"),VisibilityFieldId,VisibilityChangedHandle);
        BindViewModelField(TEXT("RevivePercent"),RevivePercentFieldId,RevivePercentChangedHandle);
        BindViewModelField(TEXT("bShowReviveProgress"),ReviveVisibilityFieldId,ReviveVisibilityChangedHandle);
    }

    RefreshDisplay();
}

void UNF_DownedStatusWidget::BindViewModelField(
    FName FieldName, UE::FieldNotification::FFieldId& OutFieldId,FDelegateHandle& OutHandle)
{
    if (!IsValid(ViewModel)) return;
    
    const auto& Descriptor =ViewModel->GetFieldNotificationDescriptor();

    OutFieldId = Descriptor.GetField(ViewModel->GetClass(),FieldName);

    if (!OutFieldId.IsValid()) return;
    

    OutHandle = ViewModel->AddFieldValueChangedDelegate(
        OutFieldId,INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this,&ThisClass::HandleViewModelChanged));
}

void UNF_DownedStatusWidget::UnbindViewModel()
{
    if (IsValid(ViewModel))
    {
        if (HealthChangedHandle.IsValid())
        {
            ViewModel->RemoveFieldValueChangedDelegate(HealthFieldId,HealthChangedHandle);
        }

        if (VisibilityChangedHandle.IsValid())
        {
            ViewModel->RemoveFieldValueChangedDelegate(VisibilityFieldId,VisibilityChangedHandle);
        }

        if (RevivePercentChangedHandle.IsValid())
        {
            ViewModel->RemoveFieldValueChangedDelegate(RevivePercentFieldId,RevivePercentChangedHandle);
        }

        if (ReviveVisibilityChangedHandle.IsValid())
        {
            ViewModel->RemoveFieldValueChangedDelegate(ReviveVisibilityFieldId,ReviveVisibilityChangedHandle);
        }
    }

    HealthChangedHandle.Reset();
    VisibilityChangedHandle.Reset();
    RevivePercentChangedHandle.Reset();
    ReviveVisibilityChangedHandle.Reset();

    HealthFieldId = UE::FieldNotification::FFieldId();
    VisibilityFieldId = UE::FieldNotification::FFieldId();
    RevivePercentFieldId = UE::FieldNotification::FFieldId();
    ReviveVisibilityFieldId = UE::FieldNotification::FFieldId();
}

void UNF_DownedStatusWidget::HandleViewModelChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    if (Object == ViewModel.Get())
    {
        RefreshDisplay();
    }
}

void UNF_DownedStatusWidget::RefreshDisplay()
{
    float NewHealthPercent = 0.0f;
    float NewRevivePercent = 0.0f;

    ESlateVisibility WidgetVisibility =ESlateVisibility::Collapsed;
    ESlateVisibility ReviveVisibility =ESlateVisibility::Collapsed;

    if (IsValid(ViewModel))
    {
        NewHealthPercent = ViewModel->GetHealthPercent();
        NewRevivePercent = ViewModel->GetRevivePercent();

        // 기존 기절 UI 전체 표시 조건 유지.
        if (ViewModel->GetShowDownedHealth())
        {
            WidgetVisibility =ESlateVisibility::HitTestInvisible;
        }

        // 소생바는 소생 중에만 표시.
        if (ViewModel->GetShowReviveProgress())
        {
            ReviveVisibility =ESlateVisibility::HitTestInvisible;
        }
    }

    if (IsValid(PB_DownedHealth))
    {
        PB_DownedHealth->SetPercent(NewHealthPercent);
    }

    if (IsValid(PB_ReviveProgress))
    {
        PB_ReviveProgress->SetPercent(NewRevivePercent);
        PB_ReviveProgress->SetVisibility(ReviveVisibility);
    }

    SetVisibility(WidgetVisibility);
}
