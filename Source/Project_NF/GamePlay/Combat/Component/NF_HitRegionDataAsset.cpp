#include "NF_HitRegionDataAsset.h"
#include "Common/GAS/Tags/NFTag_Armor.h"

UNF_HitRegionDataAsset::UNF_HitRegionDataAsset()
{
	RegionDamageMultipliers.Add(NFTag_Armor::Hit_Region_Head, 2.0f);
	RegionDamageMultipliers.Add(NFTag_Armor::Hit_Region_Body, 1.0f);
	RegionDamageMultipliers.Add(NFTag_Armor::Hit_Region_Leg, 1.0f);
}

float UNF_HitRegionDataAsset::GetDamageMultiplier(FGameplayTag RegionTag) const
{
	if (!RegionTag.IsValid() || RegionTag == NFTag_Armor::Hit_Region_Unknown)
	{
		return 1.0f;
	}
	const float* Multiplier = RegionDamageMultipliers.Find(RegionTag);
	if (Multiplier && FMath::IsFinite(*Multiplier) && *Multiplier >= 1.0f)
	{
		return *Multiplier;
	}
	return 1.0f;
}
