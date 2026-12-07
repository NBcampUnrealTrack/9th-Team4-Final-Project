#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Skill/Active/NFGA_ActiveSkillBase.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TargetQueryTypes.h"
#include "NFGA_EMP.generated.h"

class UNFGE_EMP;

/** Instant radial pulse. The same GE can also be applied by HitEffect / ApplyEffect compositions. */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_EMP : public UNFGA_ActiveSkillBase
{
	GENERATED_BODY()
public:
	UNFGA_EMP();
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|EMP", meta = (ClampMin = "1", Units = "cm"))
	float Radius = 600.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|EMP", meta = (ClampMin = "0.05", Units = "s"))
	float SealDuration = 3.0f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|EMP")
	TSubclassOf<UNFGE_EMP> EMPEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|EMP")
	FNF_TargetFilterSettings TargetFilter;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|EMP")
	bool bRequireLineOfSight = true;
	// 실행 액터는 EMP의 외형만 담당한다. Timeline 길이 이상으로 설정한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|EMP|Visual", meta = (ClampMin = "0.1", Units = "s"))
	float CosmeticDuration = 2.0f;
	// 실제 판정 Radius를 청록색 디버그 구체로 표시한다. Shipping에서는 표시되지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|EMP|Visual")
	bool bShowRadius = true;
private:
	// 명시적 BP 재정의가 없으면 Skill GE Manager를 사용한다.
	TSubclassOf<UGameplayEffect> ResolveEMPEffect(const UObject* WorldContext = nullptr) const;
	bool HasValidSettings(const UObject* WorldContext = nullptr) const;
	void EmitPulse();
	FTimerHandle CastTimer;
	TWeakObjectPtr<AActor> OriginalAvatar;
};
