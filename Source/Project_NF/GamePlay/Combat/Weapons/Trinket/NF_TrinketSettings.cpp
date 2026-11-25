#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketSettings.h"

#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketConfigDataAsset.h"

UNF_TrinketConfigDataAsset* UNF_TrinketSettings::LoadTrinketConfig()
{
	const UNF_TrinketSettings* Settings = GetDefault<UNF_TrinketSettings>();
	return Settings ? Settings->TrinketConfig.LoadSynchronous() : nullptr;
}
