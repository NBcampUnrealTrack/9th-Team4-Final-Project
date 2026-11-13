#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "INotifyFieldValueChanged.h"
#include "NF_DownedStatusWidget.generated.h"

class UProgressBar;
class UNF_DownedStatusViewModel;

UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_DownedStatusWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetDownedViewModel(UNF_DownedStatusViewModel* InViewModel);

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UProgressBar> PB_DownedHealth;
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UProgressBar> PB_ReviveProgress;
    
private:
    void BindViewModelField(FName FieldName,UE::FieldNotification::FFieldId& OutFieldId,FDelegateHandle& OutHandle);
    void UnbindViewModel();
    void RefreshDisplay();
    void HandleViewModelChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    UPROPERTY(Transient)
    TObjectPtr<UNF_DownedStatusViewModel> ViewModel;

    UE::FieldNotification::FFieldId HealthFieldId;
    UE::FieldNotification::FFieldId VisibilityFieldId;
    UE::FieldNotification::FFieldId RevivePercentFieldId;
    UE::FieldNotification::FFieldId ReviveVisibilityFieldId;

    FDelegateHandle HealthChangedHandle;
    FDelegateHandle VisibilityChangedHandle;
    FDelegateHandle RevivePercentChangedHandle;
    FDelegateHandle ReviveVisibilityChangedHandle;
};
