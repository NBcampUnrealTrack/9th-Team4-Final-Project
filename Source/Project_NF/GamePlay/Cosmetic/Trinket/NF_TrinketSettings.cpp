#include "NF_TrinketSettings.h"

#include "GamePlay/Cosmetic/Trinket/Data/NF_TrinketConfigDataAsset.h"

UNF_TrinketConfigDataAsset* UNF_TrinketSettings::LoadTrinketConfig()
{
	const UNF_TrinketSettings* Settings = GetDefault<UNF_TrinketSettings>();
	return Settings ? Settings->TrinketConfig.LoadSynchronous() : nullptr;
}
