#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FieldNotificationId.h"
#include "NF_BuffDebuffWidget.generated.h"

class UHorizontalBox;
class UNF_BuffIconWidget;
class UNF_BuffIconDataAsset;
class UNF_BuffDebuffViewModel;

// 활성 버프·디버프 목록을 IconData 순서대로 아이콘으로 표시한다.
// HUD가 SetBuffDebuffViewModel로 ViewModel을 넘긴다.
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_BuffDebuffWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetBuffDebuffViewModel(UNF_BuffDebuffViewModel* NewViewModel);

protected:
	virtual void NativeDestruct() override;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UHorizontalBox> HB_Buffs;

	// WBP Class Defaults에서 WBP_NF_BuffIcon을 지정한다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|UI|Buff")
	TSubclassOf<UNF_BuffIconWidget> IconWidgetClass;

	// WBP Class Defaults에서 DA_NF_BuffIcons를 지정한다.
	UPROPERTY(EditDefaultsOnly, Category = "NF|UI|Buff")
	TObjectPtr<UNF_BuffIconDataAsset> IconData;

	UPROPERTY(EditDefaultsOnly, Category = "NF|UI|Buff")
	FMargin IconPadding;

private:
	void RefreshIcons();
	UNF_BuffIconWidget* CreateIconWidget();
	void HandleStatusesChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

	UPROPERTY(Transient)
	TObjectPtr<UNF_BuffDebuffViewModel> BuffViewModel;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNF_BuffIconWidget>> IconWidgets;

	UE::FieldNotification::FFieldId StatusesFieldId;
	FDelegateHandle StatusesChangedHandle;
};
