#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "NFGA_RecoilReduction.generated.h"

class ANF_WeaponBase;
class UNF_WeaponComponent;

// 장착한 총기의 반동을 줄이고, 무기 교체·스킬 해제 시 기존 배율을 복원한다.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_RecoilReduction : public UNFGA_PassiveSkillBase
{
	GENERATED_BODY()

public:
	UNFGA_RecoilReduction();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override { return false; }

protected:
	// 50이면 반동 절반, 100이면 반동 없음. 무기 DA의 원본 수치는 변경하지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Recoil Reduction", meta = (ClampMin = "0.0", ClampMax = "100.0", Units = "Percent"))
	float RecoilReductionPercent = 50.f;

private:
	friend class FNF_RecoilReductionTest;
	void StartObserving();
	void StopObserving();
	void RefreshWeaponComponent();
	void HandleWeaponChanged(ANF_WeaponBase* NewWeapon);
	void RestoreWeapon();

	TWeakObjectPtr<UNF_WeaponComponent> WeaponComponent;
	TWeakObjectPtr<ANF_WeaponBase> AppliedWeapon;
	FDelegateHandle WeaponChangedHandle;
	FTimerHandle RefreshTimer;

	float OriginalMultiplier = 1.f;
	float AppliedMultiplier = 1.f;
};
