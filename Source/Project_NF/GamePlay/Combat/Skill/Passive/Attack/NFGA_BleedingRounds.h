#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "NFGA_BleedingRounds.generated.h"

// 적 플레이어에게 즉시 피해를 명중시키면 대상 ASC에 공격자별 출혈을 쌓는다.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BleedingRounds : public UNFGA_PassiveSkillBase
{
	GENERATED_BODY()

public:
	UNFGA_BleedingRounds();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override { return false; }

	// 별도 명중 처리에서 직접 호출할 때도 서버에서 적 플레이어 여부를 검사한다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Bleeding Rounds")
	bool TryApplyBleed(AActor* Target);

protected:
	// 즉시 피해 알림을 처리한 결과. false이면 대상/설정 검사 또는 GE 적용이 실패했다.
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Bleeding Rounds|Debug")
	void BleedHitChecked(AActor* Target, bool bApplied);

	// 대상 ASC에 실제 출혈이 남아 있을 때만 호출한다. 서버 이벤트이다.
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Bleeding Rounds|Debug")
	void BleedApplied(AActor* Target, int32 StackCount);

	// 1스택이 매 틱 주는 피해. 최종 틱 피해는 이 값 × 현재 GE 스택이다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Bleeding Rounds", meta = (ClampMin = "0.0"))
	float DamagePerStack = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Bleeding Rounds", meta = (ClampMin = "0.1", Units = "s"))
	float BleedDuration = 5.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Bleeding Rounds", meta = (ClampMin = "0.1", Units = "s"))
	float TickInterval = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Bleeding Rounds", meta = (ClampMin = "1", ClampMax = "100"))
	int32 MaxStacks = 5;

	// 발동이 끊기는 단계를 Output Log의 [BleedingRounds]로 확인한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Bleeding Rounds|Debug")
	bool bDebugLogs = true;

private:
	friend class FNF_BleedingRoundsTest;
	void BindHits();
	void RefreshHitBindings();
	void UnbindHits();
	void LogBleed(const TCHAR* Stage, const FString& Details) const;
	void HandleHit(UAbilitySystemComponent* TargetASC, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle);

	// 스킬 테스트 ASC와 PlayerState ASC가 다를 때도 기존 피해 알림을 받는다.
	TArray<TWeakObjectPtr<UAbilitySystemComponent>> ObservedASCs;
	TArray<FDelegateHandle> HitDelegates;
	FTimerHandle HitBindingTimer;
	bool bApplyingBleed = false;
};
