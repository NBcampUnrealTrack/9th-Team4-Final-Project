#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Skill/Active/NFGA_ActiveSkillBase.h"
#include "NFGA_SlayerMode.generated.h"

UCLASS()
class PROJECT_NF_API UNFGA_SlayerMode : public UNFGA_ActiveSkillBase
{
	GENERATED_BODY()

	UNFGA_SlayerMode();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override final;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility,
	                        bool bWasCancelled) override final;
	
	//추가: 슬레이어 모드 지속 중에는 쿨타임 검사 통과 (끄기 입력용)
	virtual bool CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                           FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	
#pragma region 수정하시면 안됩니다.
private:
	void SlayerMode_On(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData);

	void SlayerMode_Off(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                   const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled);

	void AttachWeaponToSocket(UStaticMeshComponent* WeaponMeshComponent, FName WeaponSocketNameToUsed);
#pragma endregion 
};
