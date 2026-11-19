#include "NFGA_SlayerMode.h"

#include "Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "GAS/Data/NF_SkillGEDataAsset.h"
#include "GAS/Manager/NF_GEManagerSubsystem.h"
#include "GAS/Tags/NFTag_Player.h"
#include "Player/Character/NF_Player.h"

UNFGA_SlayerMode::UNFGA_SlayerMode()
{
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_SlayerMode);
}

void UNFGA_SlayerMode::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	auto* NF_Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (IsValid(NF_Player) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	const auto& NF_SlayerModeDuration_GEClass = 
			UNF_GEManagerSubsystem::FindEffect(this, &UNF_SkillGEDataAsset::NF_SlayerModeDuration_GEClass);
	if (NF_SlayerModeDuration_GEClass == nullptr) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	UNF_GASFunctionLibrary::NF_ApplyGameplayEffectToSelf(GetAbilitySystemComponentFromActorInfo(), NF_SlayerModeDuration_GEClass);
	
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}


void UNFGA_SlayerMode::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
