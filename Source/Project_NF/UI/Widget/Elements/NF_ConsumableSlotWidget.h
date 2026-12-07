#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_ConsumableSlotWidget.generated.h"

class UImage;

// 소모품 슬롯 WBP의 부모
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_ConsumableSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// MVVM이 쿨다운 비율(남은 시간 / 전체 시간)을 전달한다. 원형 쿨다운 머티리얼의 Percent를 갱신한다.
	UFUNCTION(BlueprintCallable, Category = "NF|UI|ConsumableSlot")
	void SetCooldownPercent(float InPercent);

protected:
	// M_NF_UI_SkillCooldown 기반 머티리얼을 쓰는 이미지. 수량 텍스트보다 아래 레이어에 둔다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> IMG_Cooldown;
};