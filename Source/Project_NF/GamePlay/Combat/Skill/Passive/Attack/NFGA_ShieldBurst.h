#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "GamePlay/Combat/Skill/Passive/NF_IncomingDamageObserver.h"
#include "NFGA_ShieldBurst.generated.h"

// 피격으로 실드가 깨지면 소유자 주변 적에게 한 번 폭발 피해를 준다.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_ShieldBurst : public UNFGA_PassiveSkillBase
{
	GENERATED_BODY()

public:
	UNFGA_ShieldBurst();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override { return false; }

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Shield Burst", meta = (ClampMin = "1.0", Units = "cm"))
	float ExplosionRadius = 500.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Shield Burst", meta = (ClampMin = "0.0"))
	float ExplosionDamage = 30.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Shield Burst", meta = (ClampMin = "0.0", Units = "s"))
	float Cooldown = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Shield Burst")
	bool bRequireLineOfSight = true;
	// 기본 공통 피해 GE 사용. 재정의 시 Data.Damage를 받는 즉시 GE를 지정한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Shield Burst")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	// Output Log에서 [ShieldBurst]로 검색한다. 원인 확인 후 끌 수 있다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Shield Burst|Debug")
	bool bEnableDebugLogs = true;

	// 서버 디버그용. SubmittedTargets는 피해를 전달한 대상 수이며 실제 피해량은 방어력 등에 따라 달라진다.
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Shield Burst")
	void ShieldBurstTriggered(int32 SubmittedTargets);

private:
	friend class FNF_ShieldBurstTest;
	void BindShield();
	void UnbindShield();
	void HandleShieldChanged(const FOnAttributeChangeData& Data, bool bIncomingDamage);
	void Explode();
	void LogShieldBurst(const TCHAR* Stage, const FString& Details) const;

	TWeakObjectPtr<UAbilitySystemComponent> ShieldASC;
	TWeakObjectPtr<AActor> ObservedAvatar;
	FDelegateHandle ShieldChangedHandle;
	FTimerHandle ShieldBindingRetryTimer;
	FNF_IncomingDamageObserver IncomingDamageObserver;

	double NextExplosionTime = 0.0;
	bool bExploding = false;
};
