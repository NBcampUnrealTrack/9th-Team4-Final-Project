#include "NF_TrinketConfigDataAsset.h"

#include "GamePlay/Weapons/Data/NF_WeaponDataAsset.h"
#include "NF_TrinketDataAsset.h"

bool UNF_TrinketConfigDataAsset::IsRegisteredTrinket(const UNF_TrinketDataAsset* Trinket) const
{
	return IsValid(Trinket) && Trinkets.Contains(Trinket);
}

const FNF_TrinketMount& UNF_TrinketConfigDataAsset::FindMount(const UNF_WeaponDataAsset* WeaponData) const
{
	if (IsValid(WeaponData))
	{
		if (const FNF_TrinketMount* Mount = WeaponMounts.Find(const_cast<UNF_WeaponDataAsset*>(WeaponData)))
			return *Mount;
	}
	return DefaultMount;
}
