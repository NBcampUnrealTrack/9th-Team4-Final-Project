#pragma once
#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/NFGA_ActiveSkillBase.h"
#include "NFGA_MeleeStun.generated.h"

UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_MeleeStun : public UNFGA_ActiveSkillBase
{
 GENERATED_BODY()
public:
 UNFGA_MeleeStun();

 virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  const FGameplayTagContainer* SourceTags=nullptr, const FGameplayTagContainer* TargetTags=nullptr,
  FGameplayTagContainer* RelevantTags=nullptr) const override;
protected:
 virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
 virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled) override;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Melee Stun", meta=(ClampMin="1", Units="cm")) float MeleeRange = 200.f;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Melee Stun", meta=(ClampMin="1", Units="cm")) float MeleeHalfWidth = 60.f;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Melee Stun", meta=(ClampMin="0.05", Units="s")) float StunDuration = 1.5f;
private:
 bool HasValidSettings(const UObject* Context, const TCHAR** FailureReason = nullptr) const;
 void ExecuteSkill();
 TWeakObjectPtr<AActor> OriginalAvatar;
 FTimerHandle CastTimer;
 TSubclassOf<UGameplayEffect> ResolveEffect(const UObject* Context) const;
};
