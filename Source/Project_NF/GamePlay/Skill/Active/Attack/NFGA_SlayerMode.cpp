#include "NFGA_SlayerMode.h"

#include "AbilitySystemComponent.h"
#include "Common/Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "GamePlay/Weapons/WeaponBase/NF_WeaponBase.h"
#include "Player/Character/Component/NF_WeaponComponent.h"
#include "Common/GAS/GEManager/Data/NF_SkillGEDataAsset.h"
#include "Common/GAS/GameplayEffect/NFGE_TacticalSkills.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Player/Character/NF_Player.h"
#include "Player/Data/DataAsset/NF_PlayerDataAsset.h"
#include "Player/State/NF_PlayerState.h"
#include "UpperBodyBlend/UpperBodyLayer.h"

UNFGA_SlayerMode::UNFGA_SlayerMode()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	
	//변경: 지속 중 재입력으로 끄기 위해 SlayerMode 태그로는 막지 않음
	//ActivationBlockedTags.AddTag(NFTag_Player::Player_State_SlayerMode);
	
	//추가: 근접공격(무기를 등으로 옮겨 둔 상태) 중에는 진입 불가
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Attack);
	
	//추가: 재장전·사망·기절·파쿠르 중 진입 불가 (근접공격 GA와 같은 기준)
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Reload);
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Death);
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Traversal);
	ActivationBlockedTags.AddTag(NFTag_LifeState::State_Life_Downed);
	
	//추가: 진입 순간 줌·재장전 GA 취소
	CancelAbilitiesWithTag.AddTag(NFTag_Player::Player_Ability_Zoom);
	CancelAbilitiesWithTag.AddTag(NFTag_Player::Player_Ability_Reload);
	
	//추가: 진입 몽타주 동안 사격·재장전·줌 차단
	BlockAbilitiesWithTag.AddTag(NFTag_Player::Player_Ability_Fire);
	BlockAbilitiesWithTag.AddTag(NFTag_Player::Player_Ability_Reload);
	BlockAbilitiesWithTag.AddTag(NFTag_Player::Player_Ability_Zoom);
}

bool UNFGA_SlayerMode::CheckCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (IsValid(ASC) == true && ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_SlayerMode) == true) return true;
	
	return Super::CheckCooldown(Handle, ActorInfo, OptionalRelevantTags);
}


void UNFGA_SlayerMode::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (IsValid(ASC) == true && ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_SlayerMode) == true)
	{
		if (ActorInfo->IsNetAuthority() == true)
		{
			FScopedPredictionWindow ClearPredictionWindow(ASC, FPredictionKey(), false);
			ASC->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(NFTag_Player::Player_State_SlayerMode));
		}
		
		return EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	}
	
	SlayerMode_On(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

void UNFGA_SlayerMode::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	SlayerMode_Off(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}


#pragma region 수정하시면 안됩니다.
void UNFGA_SlayerMode::SlayerMode_On(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	auto* NF_Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (IsValid(NF_Player) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	
	auto* NF_PlayerState = Cast<ANF_PlayerState>(GetOwningActorFromActorInfo());
	if (IsValid(NF_PlayerState) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	
	UNF_PlayerDataAsset* NF_PlayerDataAsset = NF_PlayerState->NF_PlayerDataAsset;
	if (NF_PlayerDataAsset == nullptr) return EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	
	const auto& NF_WeaponComponent = NF_Player->NF_WeaponComponent;
	if (IsValid(NF_WeaponComponent) == true && IsValid(NF_WeaponComponent->GetEquippedWeapon()) == true)
	{
		NF_WeaponComponent->StopFire();
		
		NF_Player->SetPreviousWeaponMesh(NF_WeaponComponent->GetEquippedWeaponMesh());
		NF_Player->SetPreviousWeaponType(NF_WeaponComponent->GetEquippedWeaponType());
		NF_Player->SetPreviousWeaponSocketName(NF_WeaponComponent->GetEquippedWeaponSocketName());
		
		AttachWeaponToSocket(NF_WeaponComponent->GetEquippedWeaponMesh(), NF_PlayerDataAsset->GunKeepSocket);
	}
	else return EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	
	NF_Player->SetNF_WeaponType(ENF_WeaponType::Sword);
	
	
	AttachWeaponToSocket(NF_Player->SwordMeshComponent, NF_PlayerDataAsset->SwordAttackSocket);

	if (NF_Player->IsLocallyControlled() == true)
	{
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(NF_Player, false);
	}
	
	UNF_GASFunctionLibrary::NF_PlayMontageAndWaitWithEndAbility(this, NF_PlayerDataAsset->SlayerMode);
}


void UNFGA_SlayerMode::SlayerMode_Off(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (bWasCancelled == true) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
	
	const auto& NF_SlayerModeDuration_GEClass = 
			UNF_GEManagerSubsystem::FindEffect(this, &UNF_SkillGEDataAsset::NF_SlayerModeDuration_GEClass);
	if (NF_SlayerModeDuration_GEClass == nullptr) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	const auto* NF_ActiveSkillDataAsset = Cast<UNF_ActiveSkillDataAsset>(GetSkillData());
	if (IsValid(NF_ActiveSkillDataAsset) == false) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	auto* NF_Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (IsValid(NF_Player) == false) return Super::EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	NF_Player->SwordMeshComponent->SetVisibility(true);
	
	if (NF_Player->HasAuthority() == true)
	{
		UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
		if (IsValid(ASC) == true)
		{
			
			ASC->ExecuteGameplayCue(NFTag_Player::GameplayCue_Slayer_Equip, ASC->MakeEffectContext());
		}
	}
	
	UNF_GASFunctionLibrary::NF_ApplyGameplayEffectToSelfWithSetByCaller(
		GetAbilitySystemComponentFromActorInfo(),
		NF_SlayerModeDuration_GEClass,
		NF_ActiveSkillDataAsset->ExecutionDuration,
		NFTacticalTags::Duration);
	
	CommitAbilityCooldown(Handle, ActorInfo, ActivationInfo, true);
	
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
#pragma endregion 