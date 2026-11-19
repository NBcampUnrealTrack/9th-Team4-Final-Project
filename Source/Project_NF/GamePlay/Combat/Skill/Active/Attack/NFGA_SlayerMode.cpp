#include "NFGA_SlayerMode.h"

#include "Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GAS/Data/NF_SkillGEDataAsset.h"
#include "GAS/Manager/NF_GEManagerSubsystem.h"
#include "GAS/Tags/NFTag_Player.h"
#include "Player/Character/NF_Player.h"
#include "Player/Data/NF_PlayerDataAsset.h"
#include "Player/State/NF_PlayerState.h"

UNFGA_SlayerMode::UNFGA_SlayerMode()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_SlayerMode);
}

void UNFGA_SlayerMode::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	auto* NF_Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (IsValid(NF_Player) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	auto* NF_PlayerState = Cast<ANF_PlayerState>(GetOwningActorFromActorInfo());
	if (IsValid(NF_PlayerState) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	UNF_PlayerDataAsset* NF_PlayerDataAsset = NF_PlayerState->NF_PlayerDataAsset;
	if (NF_PlayerDataAsset == nullptr) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	const auto& NF_WeaponComponent = NF_Player->NF_WeaponComponent;
	if (IsValid(NF_WeaponComponent) == true && IsValid(NF_WeaponComponent->GetEquippedWeapon()) == true)
	{
		NF_Player->SetPreviousWeaponMesh(NF_WeaponComponent->GetEquippedWeaponMesh());
		NF_Player->SetPreviousWeaponType(NF_WeaponComponent->GetEquippedWeaponType());
		NF_Player->SetPreviousWeaponSocketName(NF_WeaponComponent->GetEquippedWeaponSocketName());
		
		AttachWeaponToSocket(NF_WeaponComponent->GetEquippedWeaponMesh(), NF_PlayerDataAsset->GunKeepSocket);
	}
	else return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	NF_Player->SetNF_WeaponType(ENF_WeaponType::Sword);
	
	
	AttachWeaponToSocket(NF_Player->SwordMeshComponent, NF_PlayerDataAsset->SwordAttackSocket);

	UNF_GASFunctionLibrary::NF_PlayMontageAndWaitWithEndAbility(this, NF_PlayerDataAsset->SlayerMode);
}


void UNFGA_SlayerMode::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (bWasCancelled == true) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
	
	const auto& NF_SlayerModeDuration_GEClass = 
			UNF_GEManagerSubsystem::FindEffect(this, &UNF_SkillGEDataAsset::NF_SlayerModeDuration_GEClass);
	if (NF_SlayerModeDuration_GEClass == nullptr) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	auto* NF_Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (IsValid(NF_Player) == false) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	NF_Player->SwordMeshComponent->SetVisibility(true);
	
	UNF_GASFunctionLibrary::NF_ApplyGameplayEffectToSelf(GetAbilitySystemComponentFromActorInfo(), NF_SlayerModeDuration_GEClass);
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}


void UNFGA_SlayerMode::AttachWeaponToSocket(UStaticMeshComponent* WeaponMeshComponent, FName WeaponSocketNameToUsed)
{
	auto* NF_Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (IsValid(NF_Player) == false) return;
	
	const auto& VisualMesh = NF_Player->VisualMesh;
	if (IsValid(VisualMesh) == false) return;
	
	if (IsValid(WeaponMeshComponent) == false) return;
	WeaponMeshComponent->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponSocketNameToUsed);
}
