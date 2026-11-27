#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/NFGA_ActiveSkillBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponTypes.h"
#include "NFGA_SlayerMode.generated.h"

class ANF_Player;
class ANF_WeaponBase;
class UAbilityTask_PlayMontageAndWait;
class UStaticMeshComponent;

UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_SlayerMode : public UNFGA_ActiveSkillBase
{
	GENERATED_BODY()

public:
	UNFGA_SlayerMode();
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                             const FGameplayAbilityActivationInfo ActivationInfo,
	                             const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	                        const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility,
	                        bool bWasCancelled) override;
	
private:
	// 시전 대기 → 검 전환 → 모드 지속 GE 적용.
	void ExecuteEntry();
	bool PrepareWeapons();
	void RestoreWeapons();
	UAbilitySystemComponent* ResolveModeASC(AActor* Avatar) const;
	UFUNCTION() void FinishModeEntry();
	UFUNCTION() void CancelModeEntry();

	UPROPERTY(Transient) TObjectPtr<UAbilityTask_PlayMontageAndWait> LegacyMontageTask;

	// 시전 취소 시 되돌릴 플레이어와 기존 무기 정보.
	TWeakObjectPtr<ANF_Player> EntryPlayer;
	TWeakObjectPtr<ANF_WeaponBase> EntryWeapon;
	TWeakObjectPtr<UStaticMeshComponent> OriginalWeaponMesh;
	FTimerHandle CastTimer;
	FName OriginalWeaponSocket;
	FName OriginalSwordSocket;
	ENF_WeaponType OriginalWeaponType = ENF_WeaponType::None;
	bool bWeaponsPrepared = false;
	bool bModeApplied = false;
};
