

#include "NFGA_SlayerAttack.h"


#include "Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "GameFramework/Character.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "GAS/Tags/NFTag_Player.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "Player/Character/NF_Player.h"
#include "Player/Data/NF_PlayerDataAsset.h"
#include "UpperBodyBlend/UpperBodyLayer.h"

UNFGA_SlayerAttack::UNFGA_SlayerAttack()
{
	// BPToCPP Auto-Generated Tag Setup Begin
	ActivationBlockedTags.AddTag(NFTag_BossCombat::State_Stunned);
	
	ActivationOwnedTags.AddTag(FGameplayTag(NFTag_Player::Player_State_MeleeAttack));
	ActivationOwnedTags.AddTag(FGameplayTag(NFTag_Player::Player_State_Attack));
	
	CancelAbilitiesWithTag.AddTag(FGameplayTag(NFTag_Player::Player_State_Death));
	CancelAbilitiesWithTag.AddTag(FGameplayTag(NFTag_Player::Player_State_Traversal));
	CancelAbilitiesWithTag.AddTag(FGameplayTag(NFTag_Player::Player_Ability_Zoom));

	ActivationRequiredTags.AddTag(NFTag_Player::Player_State_SlayerMode);

	BlockAbilitiesWithTag.AddTag(FGameplayTag(NFTag_Player::Player_Ability_Fire));
	BlockAbilitiesWithTag.AddTag(FGameplayTag(NFTag_Player::Player_Ability_Reload));
	BlockAbilitiesWithTag.AddTag(FGameplayTag(NFTag_Player::Player_Ability_Zoom));
	
	ActivationBlockedTags.AddTag(FGameplayTag(NFTag_Player::Player_State_Reload));
	ActivationBlockedTags.AddTag(FGameplayTag(NFTag_Player::Player_State_Death));
	ActivationBlockedTags.AddTag(FGameplayTag(NFTag_Player::Player_State_Attack));
	ActivationBlockedTags.AddTag(FGameplayTag(NFTag_Player::Player_State_Traversal));
	ActivationBlockedTags.AddTag(FGameplayTag(NFTag_LifeState::State_Life_Downed));
	// BPToCPP Auto-Generated Tag Setup End
}


void UNFGA_SlayerAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,const FGameplayAbilityActorInfo* ActorInfo, 
                                        const FGameplayAbilityActivationInfo ActivationInfo,const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	auto* NF_Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (IsValid(NF_Player) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	auto* NF_PlayerDataAsset = Cast<UNF_PlayerDataAsset>(GetCurrentSourceObject());
	if (IsValid(NF_PlayerDataAsset) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	/*SwordKeepSocketLocation = NF_Player->SwordMeshComponent->GetSocketLocation(NF_PlayerDataAsset->SwordKeepSocket);
	
	const auto& NF_WeaponComponent = NF_Player->NF_WeaponComponent;
	if (IsValid(NF_WeaponComponent) == true && IsValid(NF_WeaponComponent->GetEquippedWeapon()) == true)
	{
		EquippedWeaponType = NF_WeaponComponent->GetEquippedWeaponType();
		EquippedWeaponSocketName = NF_WeaponComponent->GetEquippedWeaponSocketName();
		AttachWeaponToSocket(NF_WeaponComponent->GetEquippedWeaponMesh(), NF_PlayerDataAsset->GunKeepSocket);
	}
	else return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	NF_Player->SetNF_WeaponType(ENF_WeaponType::Sword);
	
	if (IsValid(NF_Player->SwordMeshComponent) == false) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	AttachWeaponToSocket(NF_Player->SwordMeshComponent, NF_PlayerDataAsset->SwordAttackSocket);*/
	
	if (NF_Player->IsLocallyControlled() == true)
	{
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(NF_Player, true);
	}
	
	// InstancedPerActor라 이전 실행 값이 남아 있으므로 실행마다 초기화
	CurrentComboIndex = 0;
	bIsComboWindowOpen = false;
	
	auto* ComboWindowOpenTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, NFTag_Player::ComboWindow_Open, nullptr, false, true);
	ComboWindowOpenTask->EventReceived.AddDynamic(this, &ThisClass::OnComboWindowOpen);
	ComboWindowOpenTask->ReadyForActivation();
	
	auto* ComboWindowCloseTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, NFTag_Player::ComboWindow_Close, nullptr, false, true);
	ComboWindowCloseTask->EventReceived.AddDynamic(this, &ThisClass::OnComboWindowClose);
	ComboWindowCloseTask->ReadyForActivation();
	
	auto* ComboInputTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, NFTag_Player::Player_Event_ComboInput, nullptr, false, true);
	ComboInputTask->EventReceived.AddDynamic(this, &ThisClass::OnComboInput);
	ComboInputTask->ReadyForActivation();
	
	//AttackMontage에서 노티파이로 히트체크GA 호출함
	UNF_GASFunctionLibrary::NF_PlayMontageAndWaitWithEndAbility(this, NF_PlayerDataAsset->SwordAttackMontage);
}


void UNFGA_SlayerAttack::OnComboWindowOpen(FGameplayEventData Payload)
{
	bIsComboWindowOpen = true;
}


void UNFGA_SlayerAttack::OnComboWindowClose(FGameplayEventData Payload)
{
	bIsComboWindowOpen = false;
}


void UNFGA_SlayerAttack::OnComboInput(FGameplayEventData Payload)
{
	if (bIsComboWindowOpen == false) return;
	if (CurrentComboIndex >= 2) return;
	
	const FName FromSectionName = FName(*FString::Printf(TEXT("Combo%d"), CurrentComboIndex));
	const FName ToSectionName = FName(*FString::Printf(TEXT("Combo%d"), CurrentComboIndex + 1));
	
	// 현재 섹션이 끝나면 다음 섹션으로 이어지게 예약 (한 창에서 여러 번 눌러도 한 번만 넘어가도록 창을 닫음)
	MontageSetNextSectionName(FromSectionName, ToSectionName);
	bIsComboWindowOpen = false;
	++CurrentComboIndex;
}


void UNFGA_SlayerAttack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                                  const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	/*auto* NF_PlayerDataAsset = Cast<UNF_PlayerDataAsset>(GetCurrentSourceObject());
	if (IsValid(NF_PlayerDataAsset) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);*/
	
	auto* NF_Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (IsValid(NF_Player) == false) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled); 
	//if (IsValid(NF_Player->SwordMeshComponent) == false) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
	
	if (NF_Player->IsLocallyControlled() == true)
	{
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(NF_Player, false);
	}
	
	/*const auto& NF_WeaponComponent = NF_Player->NF_WeaponComponent;
	if (IsValid(NF_WeaponComponent) == true && IsValid(NF_WeaponComponent->GetEquippedWeapon()) == true)
	{
		AttachWeaponToSocket(NF_WeaponComponent->GetEquippedWeaponMesh(), EquippedWeaponSocketName);
		AttachWeaponToSocket(NF_Player->SwordMeshComponent, NF_PlayerDataAsset->SwordKeepSocket);
		NF_Player->SetNF_WeaponType(EquippedWeaponType);
		return Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
	}
	
	AttachWeaponToSocket(NF_Player->SwordMeshComponent, NF_PlayerDataAsset->SwordKeepSocket);*/
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

