#pragma once
#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/NFGA_ActiveSkillBase.h"
#include "NFGA_TacticalSkills.generated.h"
class ANF_ReconDrone;

UENUM()
enum class ENF_TacticalSkill : uint8 { Stealth, MeleeStun, DamageReduction, Drone };

/** Shared authority/cast/cleanup path. Create BP children of the four concrete GAs below. */
UCLASS(Abstract)
class PROJECT_NF_API UNFGA_TacticalSkillBase : public UNFGA_ActiveSkillBase
{
 GENERATED_BODY()
public:
 UNFGA_TacticalSkillBase();
 virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  const FGameplayTagContainer* SourceTags=nullptr, const FGameplayTagContainer* TargetTags=nullptr,
  FGameplayTagContainer* RelevantTags=nullptr) const override;
protected:
 virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
 virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled) override;
 UPROPERTY(VisibleDefaultsOnly, Category="NF|Tactical") ENF_TacticalSkill Mode = ENF_TacticalSkill::Stealth;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Melee Stun", meta=(ClampMin="1", Units="cm")) float MeleeRange = 200.f;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Melee Stun", meta=(ClampMin="1", Units="cm")) float MeleeHalfWidth = 60.f;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Melee Stun", meta=(ClampMin="0.05", Units="s")) float StunDuration = 1.5f;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Damage Reduction", meta=(ClampMin="0", ClampMax="1")) float ReductionRate = .3f;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone") TSubclassOf<ANF_ReconDrone> DroneClass;
 // Actor-local deployment offset; the drone then stays at this world position.
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone") FVector DroneOffset = FVector(200, 0, 500);
private:
 bool HasValidSettings(const UObject* Context) const;
 TSubclassOf<UGameplayEffect> ResolveEffect(const UObject* Context) const;
 void ExecuteTactical();
 void CheckLifetime();
 TWeakObjectPtr<AActor> OriginalAvatar;
 TWeakObjectPtr<UAbilitySystemComponent> AppliedASC;
 FActiveGameplayEffectHandle AppliedEffect;
 UPROPERTY(Transient) TObjectPtr<ANF_ReconDrone> Drone;
 FTimerHandle CastTimer;
 FTimerHandle LifetimeTimer;
 double EndsAt = 0;
};

UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_Stealth : public UNFGA_TacticalSkillBase
{
 GENERATED_BODY()
public: UNFGA_Stealth();
};
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_MeleeStun : public UNFGA_TacticalSkillBase
{
 GENERATED_BODY()
public: UNFGA_MeleeStun();
};
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_DamageReduction : public UNFGA_TacticalSkillBase
{
 GENERATED_BODY()
public: UNFGA_DamageReduction();
};
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_Drone : public UNFGA_TacticalSkillBase
{
 GENERATED_BODY()
public: UNFGA_Drone();
};
