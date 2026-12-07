

#include "NFGA_SlayerAttack.h"


#include "AbilitySystemComponent.h"
#include "Common/Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "GameFramework/Character.h"
#include "Player/Character/Component/NF_WeaponComponent.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "Player/Character/NF_Player.h"
#include "Player/Data/DataAsset/NF_PlayerDataAsset.h"
#include "UpperBodyBlend/UpperBodyLayer.h"

UNFGA_SlayerAttack::UNFGA_SlayerAttack()
{
	// BPToCPP Auto-Generated Tag Setup Begin
	ActivationBlockedTags.AddTag(NFTag_BossCombat::State_Stunned);
	
	ActivationOwnedTags.AddTag(FGameplayTag(NFTag_Player::Player_State_SlayerAttack));
	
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
	
	
	FAbilityTriggerData ComboInputTriggerData;
	ComboInputTriggerData.TriggerTag = NFTag_Player::Player_Event_ComboInput;
	ComboInputTriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
	AbilityTriggers.Add(ComboInputTriggerData);
	
	// 객체 하나를 계속 재사용 → 재실행 시 엔진이 이전 실행을 먼저 EndAbility로 확실히 끝냄
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	
	// 실행 중에 다시 실행되면 현재 타격을 끝내고 다음 타격으로 새로 실행
	bRetriggerInstancedAbility = true;
}


void UNFGA_SlayerAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle,const FGameplayAbilityActorInfo* ActorInfo, 
                                        const FGameplayAbilityActivationInfo ActivationInfo,const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	auto* NF_Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (IsValid(NF_Player) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	auto* NF_PlayerDataAsset = Cast<UNF_PlayerDataAsset>(GetCurrentSourceObject());
	if (IsValid(NF_PlayerDataAsset) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	if (TriggerEventData == nullptr) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	CurrentComboIndex = FMath::RoundToInt(TriggerEventData->EventMagnitude);
	
	if (NF_PlayerDataAsset->SlayerAttackComboMontageArray.IsValidIndex(CurrentComboIndex) == false) 
		return EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	
	UAnimMontage* ComboMontage = NF_PlayerDataAsset->SlayerAttackComboMontageArray[CurrentComboIndex];
	if (IsValid(ComboMontage) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	
	if (NF_Player->IsLocallyControlled() == true)
	{
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(NF_Player, true);
	}
	
	//민웅님 요청 추가
	UNF_GASFunctionLibrary::NF_RefreshCombatReveal(GetAbilitySystemComponentFromActorInfo());
	
	UNF_GASFunctionLibrary::NF_PlayMontageAndWaitWithEndAbility(this, ComboMontage);
}


void UNFGA_SlayerAttack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
                                  const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (IsValid(ASC) == true)
	{
		ASC->SetLooseGameplayTagCount(NFTag_Player::ComboWindow_Open, 0);
	}
	
	auto* NF_Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (IsValid(NF_Player) == false) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled); 
	
	if (NF_Player->IsLocallyControlled() == true)
	{
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(NF_Player, false);
	}
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

