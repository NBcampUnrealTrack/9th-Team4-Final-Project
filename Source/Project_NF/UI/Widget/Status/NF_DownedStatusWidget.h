#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "INotifyFieldValueChanged.h"
#include "NF_DownedStatusWidget.generated.h"

class UImage;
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

    // 원형 게이지. 브러시 머티리얼은 M_NF_RadialProgress 기반 인스턴스여야 한다.
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> IMG_DownedHealthRing;
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> IMG_ReviveRing;

    // 원형 게이지 머티리얼의 채움 비율 파라미터 이름
    UPROPERTY(EditDefaultsOnly, Category = "NF|Downed")
    FName RingPercentParameterName = TEXT("Percent");
    
private:
    void BindViewModelField(FName FieldName,UE::FieldNotification::FFieldId& OutFieldId,FDelegateHandle& OutHandle);
    void UnbindViewModel();
    void RefreshDisplay();
    void SetRingPercent(UImage* Ring, float Percent) const;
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
