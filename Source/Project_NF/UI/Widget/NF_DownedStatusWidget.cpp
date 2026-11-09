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
        const auto& Descriptor = ViewModel->GetFieldNotificationDescriptor();
        HealthFieldId = Descriptor.GetField(ViewModel->GetClass(), TEXT("HealthPercent"));
        VisibilityFieldId = Descriptor.GetField(ViewModel->GetClass(), TEXT("bShowDownedHealth"));

        if (HealthFieldId.IsValid())
        {
            HealthChangedHandle = 
                ViewModel->AddFieldValueChangedDelegate(
                    HealthFieldId,INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(
                        this, &ThisClass::HandleViewModelChanged));
        }

        if (VisibilityFieldId.IsValid())
        {
            VisibilityChangedHandle = ViewModel->AddFieldValueChangedDelegate(
                VisibilityFieldId,INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(
                    this, &ThisClass::HandleViewModelChanged));
        }
    }

    RefreshDisplay();
}

void UNF_DownedStatusWidget::UnbindViewModel()
{
    if (IsValid(ViewModel))
    {
        if (HealthChangedHandle.IsValid())
        {
            ViewModel->RemoveFieldValueChangedDelegate(HealthFieldId, HealthChangedHandle);
        }
        if (VisibilityChangedHandle.IsValid())
        {
            ViewModel->RemoveFieldValueChangedDelegate(VisibilityFieldId, VisibilityChangedHandle);
        }
    }

    HealthChangedHandle.Reset();
    VisibilityChangedHandle.Reset();
    HealthFieldId = UE::FieldNotification::FFieldId();
    VisibilityFieldId = UE::FieldNotification::FFieldId();
}

void UNF_DownedStatusWidget::HandleViewModelChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    if (Object == ViewModel.Get()) RefreshDisplay();
}

void UNF_DownedStatusWidget::RefreshDisplay()
{
    float NewPercent = 0.0f;
    ESlateVisibility NewVisibility = ESlateVisibility::Collapsed;

    if (IsValid(ViewModel))
    {
        NewPercent = ViewModel->GetHealthPercent();
        if (ViewModel->GetShowDownedHealth())
        {
            NewVisibility = ESlateVisibility::HitTestInvisible;
        }
    }

    if (IsValid(PB_DownedHealth)) PB_DownedHealth->SetPercent(NewPercent);
    SetVisibility(NewVisibility);
}
