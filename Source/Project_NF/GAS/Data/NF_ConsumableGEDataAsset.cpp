#include "GAS/Data/NF_ConsumableGEDataAsset.h"
#include "GAS/Effects/NFGE_HealthPotion.h"

UNF_ConsumableGEDataAsset::UNF_ConsumableGEDataAsset()
{
	HealthPotionEffectClass = UNFGE_HealthPotion::StaticClass();
}
