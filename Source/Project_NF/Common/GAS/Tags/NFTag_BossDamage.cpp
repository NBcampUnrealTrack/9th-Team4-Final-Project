#include "NFTag_BossDamage.h"

namespace NFTag_BossDamage
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Root, "Boss.Damage", "Boss damage table keys (FNF_BossCombatDataRow::PatternDamage).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(AreaVolley, "Boss.Damage.AreaVolley", "AreaVolley projectile impact damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ThreatVolley, "Boss.Damage.ThreatVolley", "ThreatVolley projectile impact damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GroundDamageZone, "Boss.Damage.GroundDamageZone", "GroundDamageZone damage per tick.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(HomingVolley, "Boss.Damage.HomingVolley", "HomingVolley (legacy Relocate) projectile damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(CenterBlast, "Boss.Damage.CenterBlast", "CenterBlast frontal strike damage per hit.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(LineStrike, "Boss.Damage.LineStrike", "LineStrike line damage per strike.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(LastGasp, "Boss.Damage.LastGasp", "LastGasp detonation damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OuterShockwave, "Boss.Damage.OuterShockwave", "OuterShockwave damage to players in the warned outer ring (away from the boss).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(RadialSlam_Circle, "Boss.Damage.RadialSlam.Circle", "RadialSlam circle hit damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(RadialSlam_Line, "Boss.Damage.RadialSlam.Line", "RadialSlam radial line damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(BurrowBomber_Bomb, "Boss.Damage.BurrowBomber.Bomb", "BurrowBomber falling bomb impact damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(BurrowBomber_Missile, "Boss.Damage.BurrowBomber.Missile", "BurrowBomber arena homing missile explosion damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SpinLineStrike_Line, "Boss.Damage.SpinLineStrike.Line", "SpinLineStrike line damage per strike.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(BurstCombo_Front, "Boss.Damage.BurstCombo.Front", "BurstCombo circle in front of the boss (Attack4).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(BurstCombo_Center, "Boss.Damage.BurstCombo.Center", "BurstCombo circle centred on the boss (Attack5).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SlamBurst_Projectile, "Boss.Damage.SlamBurst.Projectile", "SlamBurst 8-way projectile damage per hit (HandWalker Attack3).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SlamBurst_Impact, "Boss.Damage.SlamBurst.Impact", "SlamBurst small circle hit at the slam point, no decal (HandWalker Attack3).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GravityWell_Explosion, "Boss.Damage.GravityWell.Explosion", "GravityWell explosion damage (HandWalker Attack5).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FanVolley_Projectile, "Boss.Damage.FanVolley.Projectile", "FanVolley projectile damage per hit (HandWalker Attack4).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FanVolley_BackHit, "Boss.Damage.FanVolley.BackHit", "FanVolley circle hit behind the boss while it steps back, no decal (HandWalker Attack4).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(FanVolley_FrontHit, "Boss.Damage.FanVolley.FrontHit", "FanVolley circle hit in front of the boss when it lunges into the slam, no decal (HandWalker Attack4).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SummonRange_Projectile, "Boss.Damage.SummonRange.Projectile", "SummonRange boss projectile damage per hit (HandWalker Attack1).");
}
