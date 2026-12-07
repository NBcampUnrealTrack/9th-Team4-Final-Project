#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_SkillSlotWidget.generated.h"

class UImage;

// 액티브/패시브 스킬 슬롯 WBP의 공통 부모
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_SkillSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// MVVM이 쿨다운 비율(남은 시간 / 전체 시간)을 전달한다. 원형 쿨다운 머티리얼의 Percent를 갱신한다.
	UFUNCTION(BlueprintCallable, Category = "NF|UI|SkillSlot")
	void SetCooldownPercent(float InPercent);

protected:
	// M_NF_UI_SkillCooldown 기반 머티리얼을 쓰는 이미지. 슬롯 안쪽 모양으로만 표시된다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> IMG_Cooldown;
};
