#pragma once

#include "NativeGameplayTags.h"

namespace NFTag_Skill
{
	// 실행 중인 액티브 슬롯의 HUD 표시용 태그. 슬롯 번호는 Spec.InputID이며 소유 클라이언트에 복제한다.
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Skill_ActiveSlot_0);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Skill_ActiveSlot_1);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Skill_ActiveSlot_2);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_ShieldBreaker_BonusDamage);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_ShieldBreakerBonus);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_GroundZone);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_LifeSteal_Heal);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Skill_LifeSteal_Activate);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Skill_ShieldBurst_Activate);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_ShieldBurst);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_OutOfCombatHeal);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Status_OutOfCombatRegen);
	// 버프창의 공통 식별자. 실제 ASC에 부여하는 상태 태그와 별개이다.
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Status_Bleed);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Status_Berserker);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_Status_Indomitable);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Bleed_MaxStacks);
	// 출혈 상태 및 틱 피해. 즉시 공격과 구분해 재중첩을 막는다.
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Debuff_Bleed);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Bleed_DamagePerStack);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Bleed);
	// Skill casting restrictions. Input enforcement is implemented by the player team.
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Skill_BlockMovement);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Skill_BlockAttack);
	// @Owner: 이정준 (구현: Codex) | 2026-10-22 | 패시브 발동 연출 식별자 (조건 태그 아님)
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Skill_Thorns_Activate);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Skill_Berserker_Activate);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Skill_Indomitable_Activate);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Skill_DoubleJump_Activate);
	// @Owner: 이정준 (구현: Codex) | 2026-10-22 | 가시갑옷 반사량 및 재반사 방지
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage_Reflected);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Reflected);
	// @Owner: 이정준 (구현: Codex) | 2026-10-21 | 무기 공격 패시브 GE의 SetByCaller 값
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Weapon_AttackDamageBonus);
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Weapon_LastRoundMultiplier);
	// @Owner: 이정준 (구현: Codex) | 2026-10-20
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Debuff_EMP);
	// @Owner: 이정준 (구현: Codex) | 2026-10-20 | EMP 피격/지속 연출
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Debuff_EMP);
	// @owner : 이정준 | 2026-10-15
	PROJECT_NF_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_DoubleJumpEnabled);
}
