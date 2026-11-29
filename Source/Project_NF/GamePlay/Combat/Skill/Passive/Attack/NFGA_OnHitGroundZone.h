#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "NFGA_OnHitGroundZone.generated.h"

class ANF_OnHitDamageZone;

// 적 플레이어에게 실제 피해를 주면 그 적의 발밑 바닥에 장판을 생성한다.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_OnHitGroundZone : public UNFGA_PassiveSkillBase
{
	GENERATED_BODY()

public:
	UNFGA_OnHitGroundZone();
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override { return false; }

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Ground Zone", meta = (ClampMin = "0.0", ClampMax = "100.0", Units = "Percent"))
	float TriggerChancePercent = 100.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Ground Zone", meta = (ClampMin = "0.0", Units = "s"))
	float Cooldown = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Ground Zone", meta = (ClampMin = "100.0", Units = "cm"))
	float GroundTraceDistance = 2000.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Ground Zone")
	TSubclassOf<ANF_OnHitDamageZone> GroundZoneClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|On Hit Ground Zone|Debug")
	bool bEnableDebugLogs = true;

	UFUNCTION(BlueprintImplementableEvent, Category = "NF|On Hit Ground Zone")
	void GroundZoneSpawned(ANF_OnHitDamageZone* Zone, AActor* HitTarget);

private:
	void BindDamage();
	void UnbindDamage();
	void HandleDamageResolved(AActor* Source, AActor* Target, float HealthDamage, float ShieldDamage, const FGameplayEffectSpec& DamageSpec);
	void LogGroundZone(const TCHAR* Stage, const FString& Details) const;
	bool FindGround(AActor* Target, FVector& Location) const;

	FDelegateHandle DamageResolvedHandle;
	double NextSpawnTime = 0.0;
	bool bSpawning = false;
};
