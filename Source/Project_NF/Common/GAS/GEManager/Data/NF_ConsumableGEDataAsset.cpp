#include "NF_ConsumableGEDataAsset.h"
#include "Common/GAS/GameplayEffect/NFGE_HealthPotion.h"

UNF_ConsumableGEDataAsset::UNF_ConsumableGEDataAsset()
{
	HealthPotionEffectClass = UNFGE_HealthPotion::StaticClass();
}
