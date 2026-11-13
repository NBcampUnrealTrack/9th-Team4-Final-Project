#include "NFTag_Cooldown.h"

namespace NFTag_Cooldown
{
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Skill_Stealth, "Cooldown.Skill.Stealth");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Skill_MeleeStun, "Cooldown.Skill.MeleeStun");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Skill_DamageReduction, "Cooldown.Skill.DamageReduction");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Skill_Drone, "Cooldown.Skill.Drone");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Cooldown_Duration, "Data.Cooldown.Duration", "공용 스킬 쿨타임 GE에 전달하는 지속시간(초)");
	// @Owner: 지우 | 2026-10-23
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill,"Cooldown.Skill","스킬 쿨타임 GE를 공통으로 구분하는 태그");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Acceleration, "Cooldown.Skill.Acceleration","가속화 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Jump, "Cooldown.Skill.Jump","점프 쿨타임");
	
	// @Owner: 지우 | 2026-10-26
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_AirStrike, "Cooldown.Skill.AirStrike", "폭격기 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Grenade, "Cooldown.Skill.Grenade", "수류탄 쿨타임")
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Laser, "Cooldown.Skill.Laser", "레이저 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_RollingBomb, "Cooldown.Skill.RollingBomb", "롤링 봄 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Rush, "Cooldown.Skill.Rush", "돌진 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Portal, "Cooldown.Skill.Portal", "포탈 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Sonar, "Cooldown.Skill.Sonar", "음파 탐색기 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Clairvoyance, "Cooldown.Skill.Clairvoyance", "천리안 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Barrier, "Cooldown.Skill.Barrier", "방벽 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_EMP, "Cooldown.Skill.EMP", "EMP 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Grab, "Cooldown.Skill.Grab", "그랩 쿨타임");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Thorns, "Cooldown.Skill.Thorns", "가시갑옷 내부쿨");
	
	// @Owner: 지우 | 2026-10-27 
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Indomitable, "Cooldown.Skill.Indomitable", "불굴 쿨타임");
	
	// @Owner: 지우 | 2026-11-11
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Skill_Test, "Cooldown.Skill.Test", "임시 쿨다운 태그 나중에 지울 예정");
}
