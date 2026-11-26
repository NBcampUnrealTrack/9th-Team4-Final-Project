#include "GAS/Tags/NFGameplayCueTags.h"

namespace NFGameplayCueTags
{
	//2026-10-14 강명우
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_Telegraph,
		"GameplayCue.Boss.Telegraph", "서버가 지정한 보스 공격 바닥 경고 표시.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_ProjectileImpact,
		"GameplayCue.Boss.ProjectileImpact", "보스 투사체가 목표 지점에 도착했을 때 재생하는 충돌 연출.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_ThreatVolley_Impact,
		"GameplayCue.Boss.ThreatVolley.Impact", "무작위 대상 연속 발사 패턴 투사체의 착탄 연출.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_CenterBlast_Impact,
		"GameplayCue.Boss.CenterBlast.Impact", "보스 중심 광역 공격이 폭발할 때 재생하는 연출.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_TargetWarning,
		"GameplayCue.Boss.TargetWarning", "보스가 선택한 플레이어에게 표시하는 머리 위 경고.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_Submerge,
		"GameplayCue.Boss.Submerge", "보스가 땅속으로 들어갈 때 재생하는 연출.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_Emerge,
		"GameplayCue.Boss.Emerge", "보스가 땅에서 나올 때 재생하는 연출.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_Relocate_Landing,
		"GameplayCue.Boss.Relocate.Landing", "보스 위치 이동 패턴에서 착지할 때 재생하는 연출.");
	// 강명우 10-29
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_GroundDamageZone_Start,
		"GameplayCue.Boss.GroundDamageZone.Start", "보스 지속 피해 장판이 생성될 때 재생하는 연출.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_GroundDamageZone_End,
		"GameplayCue.Boss.GroundDamageZone.End", "보스 지속 피해 장판이 사라질 때 재생하는 연출.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_BurrowBomber_Impact,
		"GameplayCue.Boss.BurrowBomber.Impact", "BurrowBomber 패턴 폭탄이 바닥에 떨어져 폭발할 때 재생하는 연출.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_BurrowBomber_Emerge,
		"GameplayCue.Boss.BurrowBomber.Emerge", "BurrowBomber 패턴 보스가 바닥에서 튀어나올 때 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_AreaVolley_Launch,
		"GameplayCue.Boss.AreaVolley.Launch", "AreaVolley 패턴 투사체 발사 순간(ProjectileLaunchDelay)에 재생하는 발사음.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_RadialSlam_Windup,
		"GameplayCue.Boss.RadialSlam.Windup", "RadialSlam 패턴 바닥을 내리치기 직전(슬램 몽타주 시작)에 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_RadialSlam_Impact,
		"GameplayCue.Boss.RadialSlam.Impact", "RadialSlam 패턴 바닥을 내리친 순간(원형 타격)에 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_RadialSlam_Line,
		"GameplayCue.Boss.RadialSlam.Line", "RadialSlam 패턴 원형 타격 후 라인이 폭발(라인 타격)할 때 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_SpinLineStrike_Windup,
		"GameplayCue.Boss.SpinLineStrike.Windup", "SpinLineStrike 패턴 내려치기 몽타주가 시작될 때 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_SpinLineStrike_Impact,
		"GameplayCue.Boss.SpinLineStrike.Impact", "SpinLineStrike 패턴 바닥을 내리친 순간(라인 타격)에 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_BurstCombo_Warning,
		"GameplayCue.Boss.BurstCombo.Warning", "BurstCombo 패턴 각 단계의 원형 경고 데칼이 생길 때 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_BurstCombo_Hit,
		"GameplayCue.Boss.BurstCombo.Hit", "BurstCombo 패턴 각 단계가 공격(원형 타격)할 때 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_ThreatVolley_Fire,
		"GameplayCue.Boss.ThreatVolley.Fire", "ThreatVolley 패턴 투사체를 한 발 발사할 때마다 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_ThreatVolley_Roar,
		"GameplayCue.Boss.ThreatVolley.Roar", "ThreatVolley 패턴 경고 몽타주(Roar)에서 보스가 함성을 지를 때 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_GroundDamageZone_Warning,
		"GameplayCue.Boss.GroundDamageZone.Warning", "GroundDamageZone 패턴 WarningMontage 재생 후 WarningSoundTime(기본 1.2초)에 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_GroundDamageZone_Cast,
		"GameplayCue.Boss.GroundDamageZone.Cast", "GroundDamageZone 패턴 ZoneStartMontage 재생 후 CastTime(기본 1.4초)에 보스 메시 Niagara와 함께 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_LineStrike_Warning,
		"GameplayCue.Boss.LineStrike.Warning", "LineStrike 패턴 라인 경고 데칼이 생성될 때(사이클마다 1회) 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_LineStrike_Strike,
		"GameplayCue.Boss.LineStrike.Strike", "LineStrike 패턴 라인 공격이 터질 때(사이클마다 1회) 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_HomingVolley_Launch,
		"GameplayCue.Boss.HomingVolley.Launch", "HomingVolley 패턴 유도탄이 생성(발사)될 때마다 발사 위치에서 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_HomingVolley_Explode,
		"GameplayCue.Boss.HomingVolley.Explode", "HomingVolley 패턴 유도탄이 폭발할 때 폭발 위치에서 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_FanVolley_Warning,
		"GameplayCue.Boss.FanVolley.Warning", "FanVolley 패턴 볼리마다 내려찍기 전(볼리 몽타주 시작 시) 재생하는 경고 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_FanVolley_Fire,
		"GameplayCue.Boss.FanVolley.Fire", "FanVolley 패턴 내려찍으며 부채꼴 투사체가 발사될 때(볼리마다 1회) 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_GravityWell_Fire,
		"GameplayCue.Boss.GravityWell.Fire", "GravityWell 패턴 블랙홀 투사체를 발사할 때 총구 위치에서 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_GravityWell_WellStart,
		"GameplayCue.Boss.GravityWell.WellStart", "GravityWell 패턴 투사체가 착지해 블랙홀이 생길 때 블랙홀 위치에서 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_GravityWell_Explode,
		"GameplayCue.Boss.GravityWell.Explode", "GravityWell 패턴 블랙홀이 폭발할 때 폭발 위치에서 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_SlamBurst_Warning,
		"GameplayCue.Boss.SlamBurst.Warning", "SlamBurst 패턴 내려찍기 전(내려찍기 몽타주 시작 시) 재생하는 경고 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_SlamBurst_Impact,
		"GameplayCue.Boss.SlamBurst.Impact", "SlamBurst 패턴 내려찍으며 원형 투사체가 발사될 때(내려찍기마다 1회) 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_SlamBurst_Return,
		"GameplayCue.Boss.SlamBurst.Return", "SlamBurst 패턴 내려찍은 뒤 손이 원래 자리로 돌아갈 때 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_SummonRange_Summon,
		"GameplayCue.Boss.SummonRange.Summon", "SummonRange 패턴 소환 나이아가라가 재생될 때 각 소환 위치에서 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Boss_SummonRange_Fire,
		"GameplayCue.Boss.SummonRange.Fire", "SummonRange 패턴 보스가 무작위 플레이어에게 투사체를 쏠 때마다 발사 위치에서 재생하는 사운드.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Sound,
		"GameplayCue.Sound", "서버 전용 코드의 사운드를 모든 클라이언트에서 재생. SourceObject = 사운드 에셋 (PlaySoundForAll).");
	
	// @Owner: 용준 | 2026-10-29
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Weapon_Fire,
	"GameplayCue.Weapon.Fire", "무기 발사 성공 시 사운드, 머즐 플래시, 로컬 카메라 흔들림 등 이펙트 재생.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Weapon_ProjectileHit,
		"GameplayCue.Weapon.ProjectileHit", "무기 투사체의 대상별 명중 파티클을 재생.");
	
	// @Owner: 용준 | 2026-11-13
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Weapon_Reload,
		"GameplayCue.Weapon.Reload", "무기 재장전 동안 이펙트 재생.");
	
	// @Owner: 지우 | 2026-11-17
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Weapon_KeyHolder,"GameplayCue.Reward.KeyHolder","열쇠 보유 중 VFX");
	
	// @Owner: 경환 | 2026-11-19
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Monster_Attack_Impact,
	"GameplayCue.Monster.Attack.Impact", "몬스터 공격이 플레이어에게 적중했을 때 재생.");

	// @Owner: 경환 | 2026-11-20
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Monster_Attack_Landing,
		"GameplayCue.Monster.Attack.Landing", "몬스터 도약 공격이 착지한 지점에서 먼지 연출을 재생.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Monster_Attack_Muzzle,
		"GameplayCue.Monster.Attack.Muzzle", "몬스터가 투사체를 발사한 위치에서 발사 섬광을 재생.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Monster_Attack_WallImpact,
		"GameplayCue.Monster.Attack.WallImpact", "몬스터 투사체가 벽에 충돌한 지점에서 충돌 연출을 재생.");
}
