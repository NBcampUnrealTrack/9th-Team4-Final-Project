#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketConfigDataAsset.h"

#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketDataAsset.h"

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
