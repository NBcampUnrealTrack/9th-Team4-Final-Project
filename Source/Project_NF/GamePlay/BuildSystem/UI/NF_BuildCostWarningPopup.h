// NF_BuildCostWarningPopup.h

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FieldNotificationId.h"
#include "NF_BuildCostWarningPopup.generated.h"

class UNF_BuildShopViewModel;
class UTextBlock;

/**
 * @Owner: 황준현 | 2026-11-12. 코스트 상한 초과 팝업(WBP_BuildCostWarningPopup의 부모).
 * ViewModel의 bIsCostExceeded / CostExceededMessage / CurrentCost / MaxCost를 직접 구독해,
 * 초과하면 상점 화면 위에 나타나고 상한 안으로 돌아오면 사라진다.
 * 클릭을 막지 않으므로 팝업이 떠 있어도 카탈로그에서 항목을 빼서 코스트를 줄일 수 있다.
 *  - Text_Message (선택): "코스트를 초과했습니다"
 *  - Text_Detail  (선택): "현재 12 / 상한 10"
 */
UCLASS(Abstract)
class PROJECT_NF_API UNF_BuildCostWarningPopup : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetShopViewModel(UNF_BuildShopViewModel* InViewModel);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// WBP에서 추가 연출(사운드, 애니메이션 등)이 필요할 때 사용.
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Build|UI")
	void OnCostWarningShown();

	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Build|UI")
	void OnCostWarningHidden();

	// {0} = 현재 코스트, {1} = 상한, {2} = 초과량
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI|Text")
	FText DetailFormat = FText::FromString(TEXT("현재 {0} / 상한 {1}  (+{2})"));

	// 나타날 때/사라질 때 페이드 시간(초).
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI", meta = (ClampMin = "0"))
	float FadeInDuration = 0.15f;

	UPROPERTY(EditAnywhere, Category = "NF|Build|UI", meta = (ClampMin = "0"))
	float FadeOutDuration = 0.2f;

	// 나타날 때 이 배율에서 1로 줄어든다.
	UPROPERTY(EditAnywhere, Category = "NF|Build|UI", meta = (ClampMin = "1"))
	float PopScale = 1.08f;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Message;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build|UI", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_Detail;

private:
	void Refresh(bool bAnimate);
	void HandleFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
	void UnbindViewModel();
	void ApplyFade();

	UPROPERTY(Transient)
	TObjectPtr<UNF_BuildShopViewModel> ViewModel;

	bool bShown = false;
	// 0=숨김, 1=완전히 보임.
	float Fade = 0.f;
};
