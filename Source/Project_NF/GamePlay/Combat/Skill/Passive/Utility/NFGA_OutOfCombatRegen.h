#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "NFGA_OutOfCombatRegen.generated.h"

class UNF_WeaponComponent;
class ANF_WeaponBase;
struct FOnAttributeChangeData;

// 일정 시간 공격·피격이 없으면 고정 체력을 주기적으로 회복한다.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_OutOfCombatRegen : public UNFGA_PassiveSkillBase
{
	GENERATED_BODY()

public:
	UNFGA_OutOfCombatRegen();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual bool GetBuffStatus(FNF_BuffStatusEntry& Status) const override;
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override { return false; }

	// 별도 공격 시스템에서도 서버에서 호출해 비전투 시간을 다시 시작할 수 있다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Out Of Combat Regen")
	void NotifyCombatActivity();

	UFUNCTION(BlueprintPure, Category = "NF|Out Of Combat Regen|Debug")
	FString GetRegenDebugInfo() const;

protected:
	// 서버에서 상태가 바뀔 때 호출한다. Details를 Print String에 연결한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Out Of Combat Regen|Debug")
	void RegenStateChanged(FName State, const FString& Details);
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Out Of Combat Regen|Debug")
	void RegenHealed(float ActualHeal);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Out Of Combat Regen", meta = (ClampMin = "0.0", Units = "s"))
	float OutOfCombatTime = 5.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Out Of Combat Regen", meta = (ClampMin = "0.1", Units = "s"))
	float HealInterval = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Out Of Combat Regen", meta = (ClampMin = "0.0"))
	float HealAmount = 5.f;

private:
	friend class FNF_OutOfCombatRegenTest;
	void StartObserving();
	void StopObserving();
	void ClearBindings();
	void RefreshBindings();
	void UpdateRegen();
	void ReportRegenState(FName State);
	bool IsAlive() const;
	bool IsAttacking() const;
	void HandleAttributeChanged(const FOnAttributeChangeData& Data);
	void HandleShot(AActor* Shooter, ANF_WeaponBase* Weapon, bool bLastRound);
	void HandleAbilityActivated(UGameplayAbility* Ability);
	void HandleOutgoingEffect(UAbilitySystemComponent* TargetASC, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle);

	TArray<TWeakObjectPtr<UAbilitySystemComponent>> ObservedASCs;
	TArray<FDelegateHandle> AbilityHandles;
	TArray<FDelegateHandle> OutgoingHandles;
	TWeakObjectPtr<UAbilitySystemComponent> HealthASC;
	TWeakObjectPtr<UNF_WeaponComponent> WeaponComponent;
	FDelegateHandle HealthHandle;
	FDelegateHandle ShieldHandle;
	FDelegateHandle ShotHandle;
	FTimerHandle UpdateTimer;

	double LastCombatTime = 0.0;
	double NextHealTime = 0.0;
	bool bRegenActive = false;
	FName LastDebugState;
};
