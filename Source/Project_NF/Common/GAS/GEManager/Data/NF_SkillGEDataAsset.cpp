#include "NF_SkillGEDataAsset.h"

#include "Common/GAS/GameplayEffect/NFGE_EMP.h"
#include "Common/GAS/GameplayEffect/NFGE_TacticalSkills.h"
#include "Common/GAS/GameplayEffect/NFGE_WeaponPassives.h"
#include "Common/GAS/GameplayEffect/NFGE_ThornsDamage.h"
#include "Common/GAS/GameplayEffect/NFGE_ShieldBreakerBonusDamage.h"
#include "Common/GAS/GameplayEffect/NFGE_DoubleJump.h"
#include "Common/GAS/GameplayEffect/NFGE_SkillCooldown.h"

UNF_SkillGEDataAsset::UNF_SkillGEDataAsset()
{
	// 카테고리 DA에 새 프로퍼티가 생겨도 기존 동작과 같은 네이티브 기본값을 제공한다.
	// Manager 조회는 생성자에서 하지 않는다. 에디터에서 각 값을 재정의할 수 있다.
	EMPEffectClass = UNFGE_EMP::StaticClass();
	StealthEffectClass = UNFGE_Stealth::StaticClass();
	DamageReductionEffectClass = UNFGE_DamageReduction::StaticClass();
	SkillStunnedEffectClass = UNFGE_MeleeStun::StaticClass();
	AttackDamageBonusEffectClass = UNFGE_AttackDamageBonus::StaticClass();
	MagicBulletEffectClass = UNFGE_MagicBullet::StaticClass();
	ThornsDamageEffectClass = UNFGE_ThornsDamage::StaticClass();
	ShieldBreakerDamageEffectClass = UNFGE_ShieldBreakerBonusDamage::StaticClass();
	DoubleJumpEffectClass = UNFGE_DoubleJump::StaticClass();
	SharedCooldownEffectClass = UNFGE_SkillCooldown::StaticClass();
}
