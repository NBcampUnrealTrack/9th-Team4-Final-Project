#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FieldNotificationId.h"
#include "NF_CrosshairPanelWidget.generated.h"

class USizeBox;
class UNF_CrosshairViewModel;

// 조준선/스코프 인스턴스의 수명과 발사 피드백만 관리한다.
// 표시 클래스 바인딩과 배치는 자식 WBP에서 설정한다.
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_CrosshairPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "NF|UI|Crosshair")
	void SetCrosshairClass(TSubclassOf<UUserWidget> InClass);

	void SetCrosshairViewModel(UNF_CrosshairViewModel* NewViewModel);

protected:
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, Category = "NF|UI|Crosshair", meta = (BindWidget))
	TObjectPtr<USizeBox> CrosshairSlot;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|UI|Crosshair")
	TSubclassOf<UUserWidget> DefaultCrosshairClass;
	
private:
	void ApplyCurrentSpread();
	void HandleSpreadChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
	
	
	UPROPERTY(Transient)
	TObjectPtr<UNF_CrosshairViewModel> CrosshairViewModel;
	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> ActiveCrosshairWidget;
	
	UE::FieldNotification::FFieldId SpreadFieldId;
	FDelegateHandle SpreadChangedHandle;
};
