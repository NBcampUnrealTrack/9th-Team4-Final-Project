#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "NFGA_ReservePower.generated.h"

// 남은 빌드 코스트에 비례해 무기 피해를 증가시키는 장착형 패시브.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_ReservePower : public UNFGA_PassiveSkillBase
{
	GENERATED_BODY()

public:
	UNFGA_ReservePower();

	// 발사 시 조회하므로 빌드 변경과 코스트 상한 변경을 다음 발사부터 반영한다.
	UFUNCTION(BlueprintPure, Category = "NF|Reserve Power")
	float GetDamageBonusPercent() const;

	// 빌드 컴포넌트의 기존 public 조회 함수만 사용해 GA에서 계산한다.
	UFUNCTION(BlueprintPure, Category = "NF|Reserve Power")
	int32 GetRemainingCost() const;

	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override { return false; }

protected:
	// 5를 입력하면 남은 코스트 1당 피해 +5%. 합산 후 한 번 곱한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Reserve Power",
		meta = (ClampMin = "0.0", Units = "%"))
	float DamageBonusPercentPerCost = 5.f;

private:
	friend class FNF_ReservePowerTest;
	static int32 CalculateRemainingCost(int32 CostLimit, TConstArrayView<int32> ItemCosts);
};
