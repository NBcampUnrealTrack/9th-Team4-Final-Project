#pragma once
#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/NFGA_ActiveSkillBase.h"
#include "NFGA_DamageReduction.generated.h"

UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_DamageReduction : public UNFGA_ActiveSkillBase
{
 GENERATED_BODY()
public:
 UNFGA_DamageReduction();

 virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  const FGameplayTagContainer* SourceTags=nullptr, const FGameplayTagContainer* TargetTags=nullptr,
  FGameplayTagContainer* RelevantTags=nullptr) const override;
protected:
 virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
 virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled) override;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Damage Reduction", meta=(ClampMin="0", ClampMax="1")) float ReductionRate = .3f;
private:
 bool HasValidSettings(const UObject* Context) const;
 void ExecuteSkill();
 TWeakObjectPtr<AActor> OriginalAvatar;
 FTimerHandle CastTimer;
 TSubclassOf<UGameplayEffect> ResolveEffect(const UObject* Context) const;
 void CheckLifetime();
 FTimerHandle LifetimeTimer;
 double EndsAt = 0;
 TWeakObjectPtr<UAbilitySystemComponent> AppliedASC;
 FActiveGameplayEffectHandle AppliedEffect;
};
