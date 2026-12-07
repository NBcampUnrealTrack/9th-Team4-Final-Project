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

	/** 기본 크로스헤어 교체. 지금 기본 크로스헤어를 띄우는 중이면 바로 바뀌고, 스코프 중이면 줌 해제 때 적용된다. */
	UFUNCTION(BlueprintCallable, Category = "NF|UI|Crosshair")
	void SetDefaultCrosshairClass(TSubclassOf<UUserWidget> NewClass);
	
protected:
	virtual void NativeConstruct() override;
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
	
	/** 옵션에서 저장한 크로스헤어를 기본값으로 적용 */
	void ApplySavedCrosshairPreset();
	FDelegateHandle CrosshairPresetChangedHandle;
};
