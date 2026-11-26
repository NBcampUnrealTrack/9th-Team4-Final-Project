#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_SkillGEDataAsset.generated.h"

class UGameplayEffect;
class UNFGE_ShieldBreakerBonusDamage;

// 기존 Active 폴더의 스킬 이름에 대응하는 쿨타임 GE 등록 칸.
// 사용하려는 항목에만 실제 쿨타임 GE를 지정한다. 피해/버프 GE와 구분한다.
// 조회: FindData<UNF_SkillGEDataAsset>(WorldContext)->CooldownEffects.GrenadeCooldownEffectClass
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_SkillCooldownGEClasses
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> AccelerationCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> AirStrikeCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> BarrierCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> ClairvoyanceCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> EMPCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> GrabCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> GrenadeCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> JumpCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> LaserCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> PortalCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> RollingBombCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> RushCooldownEffectClass;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cooldown")
	TSubclassOf<UGameplayEffect> SonarCooldownEffectClass;
};

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_SkillGEDataAsset : public UDataAsset
{
	GENERATED_BODY()
	
public:
	UNF_SkillGEDataAsset();
	// 구형 등록 정보는 직렬화 호환용으로만 보존하고 에디터에서는 숨긴다.
	UPROPERTY(meta = (DeprecatedProperty, DeprecationMessage = "공용 SharedCooldownEffectClass와 각 스킬 DA의 시간/태그를 사용하세요."))
	FNF_SkillCooldownGEClasses CooldownEffects;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Cooldown")
	TSubclassOf<UGameplayEffect> SharedCooldownEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Active")
	TSubclassOf<UGameplayEffect> EMPEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Active")
	TSubclassOf<UGameplayEffect> StealthEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Active")
	TSubclassOf<UGameplayEffect> DamageReductionEffectClass;
	// 액티브 스킬의 피해 효과. 쿨다운 GE와 별도로 등록한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Active")
	TSubclassOf<UGameplayEffect> SkillDamageEffectClass;
	// 그랩 등에서 대상에게 적용할 기절 효과.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Status")
	TSubclassOf<UGameplayEffect> SkillStunnedEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Passive")
	TSubclassOf<UGameplayEffect> MaxHealthUpEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Passive")
	TSubclassOf<UGameplayEffect> MaxDefenseUpEffectClass;
	// 공격력 증가와 광전사가 같은 SetByCaller 기반 GE를 공유한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Passive")
	TSubclassOf<UGameplayEffect> AttackDamageBonusEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Passive")
	TSubclassOf<UGameplayEffect> MagicBulletEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Passive")
	TSubclassOf<UGameplayEffect> ThornsDamageEffectClass;
	// 실드브레이커 보유자의 공격 후 자동 적용. 무기/스킬 피해 GE는 교체하지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Passive")
	TSubclassOf<UNFGE_ShieldBreakerBonusDamage> ShieldBreakerDamageEffectClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gameplay Effects|Skill|Passive")
	TSubclassOf<UGameplayEffect> DoubleJumpEffectClass;
	
	//슬레이어모드의 지속 시간을 위한 GE 클래스
	UPROPERTY(EditDefaultsOnly, Category = "GameplayEffects|Player")
	TSubclassOf<UGameplayEffect> NF_SlayerModeDuration_GEClass;
};
