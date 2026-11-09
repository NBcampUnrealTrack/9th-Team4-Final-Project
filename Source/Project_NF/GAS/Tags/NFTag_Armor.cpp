#include "NFTag_Armor.h"

namespace NFTag_Armor
{
	// @Owner: 용준 | 2026-10-21
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Armor_BaseDefence, "Data.Armor.BaseDefence", "장착한 방어구의 기본 방어력의 합");
	
	// @Owner: 용준 | 2026-11-09
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Armor_AdditionalDefence_Head, "Data.Armor.AdditionalDefence_Head", "장착한 방어구의 머리 방어력");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Armor_AdditionalDefence_Body, "Data.Armor.AdditionalDefence_Body", "장착한 방어구의 상의 방어력");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Armor_AdditionalDefence_Leg, "Data.Armor.AdditionalDefence_Leg", "장착한 방어구의 하의 방어력");

	// @Owner: 용준 | 2026-11-09
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hit_Region_Head, "Hit.Region.Head", "무기에서 판정한 머리 피격");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hit_Region_Body, "Hit.Region.Body", "무기에서 판정한 상체 피격");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hit_Region_Leg, "Hit.Region.Leg", "무기에서 판정한 하체 피격");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Hit_Region_Unknown, "Hit.Region.Unknown", "피격 부위를 판정할 수 없음");
}
