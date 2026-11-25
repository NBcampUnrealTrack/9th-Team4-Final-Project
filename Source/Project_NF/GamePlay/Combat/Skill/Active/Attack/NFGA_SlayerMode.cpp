#include "NFGA_SlayerMode.h"

#include "AbilitySystemComponent.h"
#include "Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GAS/Data/NF_SkillGEDataAsset.h"
#include "GAS/Manager/NF_GEManagerSubsystem.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "GAS/Tags/NFTag_Player.h"
#include "Player/Character/NF_Player.h"
#include "Player/Data/NF_PlayerDataAsset.h"
#include "Player/State/NF_PlayerState.h"
#include "UpperBodyBlend/UpperBodyLayer.h"

UNFGA_SlayerMode::UNFGA_SlayerMode()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_SlayerMode);
	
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

void UNFGA_SlayerMode::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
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
	
	//정준님 이 부분의 몽타주 변수 위치는 본인 스킬 꾸러미 데이터어셋이 있다면 그걸로 사용하셔도 됩니다.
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
	
	if (NF_Player->HasAuthority() == true)
	{
		UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
		if (IsValid(ASC) == true)
		{
			
			ASC->ExecuteGameplayCue(NFTag_Player::GameplayCue_Slayer_Equip, ASC->MakeEffectContext());
		}
	}
	
	
	//이게 지금 모드의 지속시간을 결정하는 GE 클래스 입니다.
	//정준님이 리팩토링 하신 내용으로 지속시간 및 쿨타임 반영하시면 됩니다.
	//GE클래스는 GE매니저의 Skill데이터어셋에 있습니다. (에디터 경로도 마찬가지입니다.)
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
