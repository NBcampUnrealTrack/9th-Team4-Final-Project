#include "NFGA_WeaponZoom.h"

#include "Common/Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "Player/Character/Component/NF_WeaponComponent.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"

UNFGA_WeaponZoom::UNFGA_WeaponZoom()
{
	ActivationBlockedTags.AddTag(NFTag_BossCombat::State_Stunned);
	FGameplayTagContainer AssetTagContainer;
	AssetTagContainer.AddTag(NFTag_Player::Player_Ability_Zoom);
	SetAssetTags(AssetTagContainer);
	
	CancelAbilitiesWithTag.AddTag(NFTag_Player::Player_State_Death);
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Death);
	
	CancelAbilitiesWithTag.AddTag(NFTag_Player::Player_State_Traversal);
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Traversal);
	
	CancelAbilitiesWithTag.AddTag(NFTag_Player::Player_State_Reload);
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Reload);
	
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
}

void UNFGA_WeaponZoom::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	WeaponComponent = Cast<UNF_WeaponComponent>(GetCurrentSourceObject());
	if (!WeaponComponent.IsValid() || !WeaponComponent->CanZoom() ||
		!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	WeaponComponent->SetZoomActive(true);
	
	if (WeaponComponent->GetEquippedWeaponType() == ENF_WeaponType::SR)
	{
		UNF_GASFunctionLibrary::NF_AddLooseGameplayTagToActor(GetOwningActorFromActorInfo(), NFTag_Player::State_Snipe_ZoomIn, true);
		bIsSnipeZoomTagAdded = true;
	}
}

void UNFGA_WeaponZoom::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (WeaponComponent.IsValid()) WeaponComponent->SetZoomActive(false);
	WeaponComponent.Reset();
	
	if (bIsSnipeZoomTagAdded == true)
	{
		UNF_GASFunctionLibrary::NF_RemoveLooseGameplayTagFromActor(GetOwningActorFromActorInfo(), NFTag_Player::State_Snipe_ZoomIn, true);
		bIsSnipeZoomTagAdded = false;
	}
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
