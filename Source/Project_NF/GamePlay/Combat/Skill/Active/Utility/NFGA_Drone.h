#pragma once
#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/NFGA_ActiveSkillBase.h"
#include "NFGA_Drone.generated.h"
class ANF_ReconDrone;

UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_Drone : public UNFGA_ActiveSkillBase
{
 GENERATED_BODY()
public:
 UNFGA_Drone();
 virtual bool GetSkillPreviewData_Implementation(AActor* SourceAvatar, FNF_SkillPreviewData& OutData) const override;
 virtual bool BuildConfirmedTargetData_Implementation(FGameplayAbilityTargetDataHandle& OutTargetData) const override;
 virtual bool ValidateConfirmedTargetData_Implementation(const FGameplayAbilityTargetDataHandle& TargetData) const override;

 virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  const FGameplayTagContainer* SourceTags=nullptr, const FGameplayTagContainer* TargetTags=nullptr,
  FGameplayTagContainer* RelevantTags=nullptr) const override;
protected:
 virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event) override;
 virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
  FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled) override;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone") TSubclassOf<ANF_ReconDrone> DroneClass;
 // Confirmed ground point + offset rotated around world Z by the confirmed aim direction.
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone") FVector DroneOffset = FVector(0, 0, 500);
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone|Targeting", meta=(ClampMin="100", Units="cm"))
 float MaxTargetDistance = 5000.f;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone|Targeting", meta=(ClampMin="100", Units="cm"))
 float GroundSearchDepth = 5000.f;
private:
 bool HasValidSettings(const UObject* Context) const;
 void ExecuteSkill();
 TWeakObjectPtr<AActor> OriginalAvatar;
 FTimerHandle CastTimer;
 void CheckLifetime();
 FTimerHandle LifetimeTimer;
 double EndsAt = 0;
 UPROPERTY(Transient) TObjectPtr<ANF_ReconDrone> Drone;
};
