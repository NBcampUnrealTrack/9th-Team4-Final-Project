#include "GAS/Tags/NFTag_Skill.h"

namespace NFTag_Skill
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Skill_ActiveSlot_0, "State.Skill.ActiveSlot.0", "액티브 슬롯 0 스킬 실행 중 (HUD 표시용)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Skill_ActiveSlot_1, "State.Skill.ActiveSlot.1", "액티브 슬롯 1 스킬 실행 중 (HUD 표시용)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Skill_ActiveSlot_2, "State.Skill.ActiveSlot.2", "액티브 슬롯 2 스킬 실행 중 (HUD 표시용)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_ShieldBreaker_BonusDamage, "Data.ShieldBreaker.BonusDamage", "실드브레이커 추가 실드 감소량. GE에는 음수로 전달한다.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_ShieldBreakerBonus, "Damage.ShieldBreakerBonus", "실드브레이커 추가 피해. 원래 공격과 별개의 명중으로 처리하지 않는다.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_GroundZone, "Damage.GroundZone", "장판의 주기 피해. 명중 장판 패시브를 다시 발동시키지 않는다.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_LifeSteal_Heal, "Data.LifeSteal.Heal", "실제 HP+실드 피해를 기준으로 계산한 HP 회복량.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Skill_LifeSteal_Activate, "GameplayCue.Skill.LifeSteal.Activate", "흡혈로 실제 HP가 회복됐을 때 소유자 위치에서 재생.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Skill_ShieldBurst_Activate, "GameplayCue.Skill.ShieldBurst.Activate", "실드 파괴 시 소유자 위치에서 폭발 연출.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_ShieldBurst, "Damage.ShieldBurst", "실드 폭발 피해. 폭발 간 재귀 발동을 방지한다.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_OutOfCombatHeal, "Data.Heal.OutOfCombat", "비전투 회복 패시브의 1회 고정 회복량.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Status_OutOfCombatRegen, "UI.Status.OutOfCombatRegen", "비전투 체력 회복이 진행 중인 버프창 식별자.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Status_Bleed, "UI.Status.Bleed", "버프창의 출혈 항목 식별자.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Status_Berserker, "UI.Status.Berserker", "버프창의 버서커 항목 식별자.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_Status_Indomitable, "UI.Status.Indomitable", "버프창의 불굴 보호 항목 식별자.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Bleed_MaxStacks, "Data.Bleed.MaxStacks", "버프창에 전달할 공격자별 출혈 최대 스택.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Debuff_Bleed, "State.Debuff.Bleed", "대상 ASC에서 공격자별로 유지하는 출혈 상태.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Bleed_DamagePerStack, "Data.Bleed.DamagePerStack", "출혈 1스택당 주기 피해량.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Bleed, "Damage.Bleed", "출혈 틱 피해 식별자. 출혈을 다시 부여하지 않는다.");
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Skill_BlockMovement, "State.Skill.BlockMovement",
		"스킬 시전 중 플레이어 이동 차단을 요청하는 상태 태그. 실제 차단 로직은 별도로 구현한다.");
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Skill_BlockAttack, "State.Skill.BlockAttack",
		"스킬 시전 중 플레이어 공격 차단을 요청하는 상태 태그. 실제 차단 로직은 별도로 구현한다.");
	// @Owner: 이정준 (구현: Codex) | 2026-10-22
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Skill_Thorns_Activate, "GameplayCue.Skill.Thorns.Activate", "가시갑옷 반사 성공 순간 연출. RawMagnitude는 반사 GE에 전달한 피해량.");
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Skill_Berserker_Activate, "GameplayCue.Skill.Berserker.Activate", "버서커 새 중첩 연출. RawMagnitude는 현재 중첩 수.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Skill_Indomitable_Activate, "GameplayCue.Skill.Indomitable.Activate", "불굴 발동 순간 몽타주·이펙트 연출. RawMagnitude는 차단한 예상 HP 피해량.");
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Skill_DoubleJump_Activate, "GameplayCue.Skill.DoubleJump.Activate", "실제 추가 점프 성공 시 호출할 연출. 장착 시점에는 호출하지 않는다.");
	// @Owner: 이정준 (구현: Codex) | 2026-10-22
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage_Reflected, "Data.Damage.Reflected",
		"실제 체력 손실에 가시갑옷 반사율을 곱해 계산한 반사 피해 GE SetByCaller 값.");
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Reflected, "Damage.Reflected",
		"반사 피해 Spec의 Asset Tag. 가시갑옷끼리 재반사되는 것을 방지한다.");
	// @Owner: 이정준 (구현: Codex) | 2026-10-21
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Weapon_AttackDamageBonus, "Data.Weapon.AttackDamageBonus",
		"무기 공격력 증가 패시브 GE에 전달하는 고정 추가 피해량. 무기 기본 피해에 합산한다.");
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Weapon_LastRoundMultiplier, "Data.Weapon.LastRoundMultiplier",
		"마탄 패시브 GE에 전달하는 마지막 탄환 피해 배율. 공격력 보너스 합산 이후 곱한다.");
	// @Owner: 이정준 (구현: Codex) | 2026-10-20
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Debuff_EMP, "GameplayCue.Debuff.EMP",
		"EMP 피격 및 지속 Gameplay Cue 연출. EMP GE와 GameplayCueNotify에서 동일한 태그를 사용한다.");
	// @Owner: 이정준 (구현: Codex) | 2026-10-20
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Debuff_EMP, "State.Debuff.EMP",
		"액티브 스킬의 새 발동을 봉인하고 유지 중인 스킬을 취소한다. 기본 이동/무기/패시브 및 이미 독립 생성된 투척물·설치물은 제외한다.");
	// @owner : 이정준 | 2026-10-15
	PROJECT_NF_API UE_DEFINE_GAMEPLAY_TAG_COMMENT(
		State_DoubleJumpEnabled,
		"State.DoubleJumpEnabled",
		"더블 점프 패시브 장착으로 추가 점프를 허용하는 상태. 캐릭터에서 태그 유무에 따라 최대 점프 횟수를 계산한다.");
}
