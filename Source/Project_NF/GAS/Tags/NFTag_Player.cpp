
#include "NFTag_Player.h"

namespace  NFTag_Player
{
	// @Owner: 명현 | 2026-10-13
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Character_Ability_Death, "Character.Ability.Death", "(현재 Owner가 사용하지않고 있음) 플레이어의 죽음 GA 실행 용도")
	
	// @Owner: 명현 | 2026-10-14
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Ability_Death, "Player.Ability.Death", "Character_Ability_Death -> Player_Ability_Death 로 변경 됨")
	// @Owner: 명현 | 2026-11-06
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Ability_Fire, "Player.Ability.Fire", "공격용도의 어빌리티 태그")
	// @Owner: 명현 | 2026-11-06
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Ability_Zoom, "Player.Ability.Zoom", "줌의 어빌리티 태그")
	// @Owner: 명현 | 2026-11-06
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Ability_Reload, "Player.Ability.Reload", "재장전 어빌리티 태그")

	
	// @Owner: 명현 | 2026-10-19
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_Traversal, "Player.State.Traversal", "파쿠르 시 공격 및 줌 기능이 금지 되게 하기 위함")
	
	// @Owner: 명현 | 2026-10-21
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Event_HitCheck, "Player.Event.HitCheck", "해당 Event가 Send 되면 HitCheck가 발동 됨")
	// @Owner: 명현 | 2026-10-22
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Event_HitCheckEnd, "Player.Event.HitCheckEnd", "해당 Event가 Send 되면 HitCheck 종료")
	// @Owner: 명현 | 2026-10-22
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Event_Destroy, "Player.Event.Destroy", "해당 Event가 Send 되면 액터 삭제")
	// @Owner: 명현 | 2026-10-23
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Event_DamagedCheck, "Player.Event.DamagedCheck", "해당 Event가 Send 되면 현재 받을 데미지 전송")
	// @Owner: 명현 | 2026-10-23
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Event_HitReact, "Player.Event.HitReact", "해당 Event가 Send 되면 히트 리액션 발동")
	// @Owner: 명현 | 2026-11-11
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Event_HitStop, "Player.Event.HitStop", "해당 Event가 Send 되면 히트 스톱 발동")
	
	// @Owner: 명현 | 2026-10-21
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_Death, "Player.State.Death", "이 태그는 삭제 예정입니다. 현재 State_Life_Dead가 대체 중입니다.")
	// @Owner: 명현 | 2026-10-21
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_Attack, "Player.State.Attack", "플레이어가 공격중인 상태")
	
	// @Owner: 명현 | 2026-11-13
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_MeleeAttack, "Player.State.MeleeAttack", "플레이어가 근접 공격중인 상태")
	
	// @Owner: 명현 | 2026-11-17
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_DownedDeath, "Player.State.DownedDeath", "기절 중 기절 체력이 0이 되어 사망하는 상태. Death GA가 기절용 사망 몽타주를 고르는 데 사용")
	
	// @Owner: 용준 | 2026-10-21
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_Reload, "Player.State.Reload", "리로드 시 공격 및 줌 기능이 금지 되게 하기 위함")
	
	
	// @Owner: 명현 | 2026-10-29
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Data_ShieldRecoveryAmount, "Player.Data.ShieldRecoveryAmount", "플레이어의 쉴드 회복 데이터 전송용")
	
	// @Owner: 명현 | 2026-10-29
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Data_ShieldRecoveryBlockedDuration, 
		"Player.Data.ShieldRecoveryBlockedDuration", "플레이어의 쉴드 회복 불가 상태의 지속 시간 데이터 전송용")
	
	// @Owner: 명현 | 2026-10-30
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_ShieldRecoveryBlocked, "Player.State.ShieldRecoveryBlocked", "플레이어가 쉴드 회복이 불가능한 상태")
	
	// @Owner: 명현 | 2026-10-30
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_InComingEXP, "Data.InComingEXP", "플레이어에게 경험치를 전달하는 태그")
	
	// @Owner: 명현 | 2026-11-05
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Data.Damage", "플레이어에게 경험치를 전달하는 태그")
	
	// @Owner: 지우 | 2026-11-11
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Interaction_Active, "State.Interaction.Active", "플레이어가 상호작용을 진행 중인 상태. 상호작용 UI 표시 여부 판단에 사용");
	
	// @Owner: 지우 | 2026-11-11
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Snipe_ZoomIn, "State.Snipe.ZoomIn", "플레이어가 Snipe 무기를 들었고 줌 인을 하고 있는 상태");
	
	// @Owner: 명현 | 2026-11-11
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_HitVFX, "GameplayCue.Player.HitVFX", "플레이어가 가하는 Hit 액션")
	
	// @Owner: 명현 | 2026-11-20
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_HitStopVFX, "GameplayCue.Player.HitStopVFX", "히트 스톱 시 공격자 무기 소켓에 생성되는 VFX (GameplayCue.Player.HitVFX 대체)");
	
	// @Owner: 명현 | 2026-11-17
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_HitReactSound, "GameplayCue.Player.HitReactSound", "피격 시 히트 리액션과 함께 재생되는 큐 (사운드, 피, 카메라 흔들림)");
	
	// @Owner: 명현 | 2026-11-26
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_HitReact, "GameplayCue.Player.HitReact", "피격 시 애디티브 히트 리액트 몽타주 재생 (연출 전용, ASC 몽타주를 쓰지 않음)");
	
	// @Owner: 명현 | 2026-11-17
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Slayer_Equip, "GameplayCue.Slayer.Equip", "슬레이어모드의 검 소환 관련 효과");
	
	// @Owner: 명현 | 2026-11-17
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Slayer_UnEquip, "GameplayCue.Slayer.UnEquip", "슬레이어모드의 검 소환 관련 효과");
	
	// @Owner: 명현 | 2026-11-17
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_LowHealth, "GameplayCue.Player.LowHealth", "HP 30% 이하인 동안 붙어 있는 큐. 로컬 플레이어 카메라 비네트 켜기/끄기");
	
	// @Owner: 명현 | 2026-11-28
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Player_LevelUp, "GameplayCue.Player.LevelUp", "플레이어 레벨업 시 캐릭터에 VFX 재생");
	
	// @Owner: 명현 | 2026-11-11
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_Invincible, "Player.State.Invincible", "플레이어가 잠시 무적 상태에 접어들때 쓰는 태그")
	
	// @Owner: 명현 | 2026-11-18
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ComboWindow_Open, "ComboWindow.Open", "콤보 공격이 가능한 타이밍")
	
	// @Owner: 명현 | 2026-11-18
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Event_ComboInput, "Player.Event.ComboInput", "콤보 공격 입력")
	
	// @Owner: 명현 | 2026-11-19
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_SlayerMode, "Player.State.SlayerMode", "슬레이어 모드 일 시 붙는 태그")
	
	// @Owner: 명현 | 2026-11-19
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SlayerMode_LastAttack, "SlayerMode.LastAttack", "슬레이어 모드의 마지막 일격")
	
	// @Owner: 명현 | 2026-11-21
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_SlayerAttack, "Player.State.SlayerAttack", "슬레이어 콤보 공격 재생 중");
	
	// @Owner: 명현 | 2026-11-21
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_State_TeamBase, "Player.State.TeamBase", "플레이어가 기지에 있는 상태");
	
	// @Owner: 민웅 | 2026-11-30
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_CombatRevealed,"State.CombatRevealed","최근 공격 또는 피격으로 머리 위 표식의 거리 제한을 해제");
	
	// @Owner: 민웅 | 2026-11-30
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_CombatRevealDuration,"Data.CombatRevealDuration","전투로 인한 머리 위 표식 노출 시간을 초 단위로 전달");
}