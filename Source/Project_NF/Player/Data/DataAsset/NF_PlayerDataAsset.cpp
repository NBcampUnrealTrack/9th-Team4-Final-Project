#include"NF_PlayerDataAsset.h"

#include "Player/GAS/GameplayAbility/NFGA_Downed.h"
#include "Player/GAS/GameplayAbility/NFGA_HitReact.h"
#include "Player/GAS/GameplayAbility/NFGA_MeleeHitCheck.h"
#include "Player/GAS/GameplayAbility/NFGA_PlayerDeath.h"
#include "Player/GAS/GameplayAbility/NFGA_Revive.h"
#include "Player/GAS/GameplayAbility/NFGA_MeleeAttack.h"
#include "Player/GAS/GameplayAbility/NFGA_SlayerAttack.h"


UNF_PlayerDataAsset::UNF_PlayerDataAsset()
{
	NF_GameplayAbility_Array.Add(UNFGA_PlayerDeath::StaticClass());
	NF_GameplayAbility_Array.Add(UNFGA_Downed::StaticClass());
	NF_GameplayAbility_Array.Add(UNFGA_SlayerAttack::StaticClass());
	NF_GameplayAbility_Array.Add(UNFGA_MeleeAttack::StaticClass());
	NF_GameplayAbility_Array.Add(UNFGA_MeleeHitCheck::StaticClass());
	NF_GameplayAbility_Array.Add(UNFGA_Revive::StaticClass());
	NF_GameplayAbility_Array.Add(UNFGA_HitReact::StaticClass());
}
