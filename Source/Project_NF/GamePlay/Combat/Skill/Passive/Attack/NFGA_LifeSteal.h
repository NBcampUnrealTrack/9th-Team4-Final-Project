#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "NFGA_LifeSteal.generated.h"

// 적에게 실제로 준 HP+실드 피해의 일정 비율만큼 내 HP만 회복한다.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_LifeSteal : public UNFGA_PassiveSkillBase
{
	GENERATED_BODY()

public:
	UNFGA_LifeSteal();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override { return false; }

protected:
	// 20이면 실제 HP+실드 피해의 20%를 HP로 회복한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Life Steal", meta = (ClampMin = "0.0", ClampMax = "100.0", Units = "Percent"))
	float LifeStealPercent = 20.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Life Steal|Debug")
	bool bEnableDebugLogs = true;

	// 서버에서 실제 HP가 회복되었을 때 호출한다. Print String 등 확인용.
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Life Steal")
	void LifeStealHealed(AActor* DamagedTarget, float ActualDamage, float ActualHeal);

private:
	friend class FNF_LifeStealTest;
	void BindDamage();
	void UnbindDamage();
	void HandleDamageResolved(AActor* Source, AActor* Target, float HealthDamage, float ShieldDamage, const FGameplayEffectSpec& DamageSpec);
	UAbilitySystemComponent* ResolveHealthASC() const;
	void LogLifeSteal(const TCHAR* Stage, const FString& Details) const;

	FDelegateHandle DamageResolvedHandle;
	bool bHealing = false;
};
