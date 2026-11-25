#include "GAS/Abilities/NFGA_WeaponFire.h"
#include "AbilitySystemComponent.h"
#include "GAS/Tags/NFTag_BossCombat.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayTag.h"
#include "GameFramework/Character.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "GAS/Tags/NFTag_Player.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "UpperBodyBlend/UpperBodyLayer.h"

UNFGA_WeaponFire::UNFGA_WeaponFire()
{
	FGameplayTagContainer AssetTagContainer;
	AssetTagContainer.AddTag(NFTag_Player::Player_Ability_Fire);
	SetAssetTags(AssetTagContainer);

	ActivationBlockedTags.AddTag(NFTag_BossCombat::State_Stunned);
	ActivationBlockedTags.AddTag(NFTag_LifeState::State_Life_Downed);
	ActivationBlockedTags.AddTag(NFTag_LifeState::State_Life_Dead);
	
	CancelAbilitiesWithTag.AddTag(NFTag_Player::Player_State_Death);
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Death);
	
	CancelAbilitiesWithTag.AddTag(NFTag_Player::Player_State_Traversal);
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Traversal);
	
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Reload);
	
	ActivationOwnedTags.AddTag(NFTag_Player::Player_State_Attack);
	
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;
	ReplicationPolicy = EGameplayAbilityReplicationPolicy::ReplicateYes;
}

void UNFGA_WeaponFire::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	if (ActorInfo->IsNetAuthority() == false)
	{
		return;
	}

	WeaponComponent = Cast<UNF_WeaponComponent>(GetCurrentSourceObject());
	Weapon = WeaponComponent.IsValid() ? WeaponComponent->GetEquippedWeapon() : nullptr;
	if (!Weapon.IsValid())
	{
		FinishFire();
		return;
	}
	if (Weapon->GetCurrentAmmo() <= 0)
	{
		Weapon->PlayEmptyFireSound();
		FinishFire();
		return;
	}
	if (!Weapon->CanFire() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		FinishFire();
		return;
	}
	bAutomatic = Weapon->GetWeaponData()->FireMode == ENF_FireMode::Automatic;
	
	//김명현 추가 start
	bIsFirstShotPending = true;
	SetCanBeCanceled(false);
	//김명현 추가 end

	// 첫 발 대기와 점사 중에도 발사 금지 상태가 생기면 즉시 종료한다.
	for (const FGameplayTag& BlockedTag : ActivationBlockedTags)
	{
		auto* Task = UAbilityTask_WaitGameplayTagAdded::WaitGameplayTagAdd(this, BlockedTag, nullptr, true);
		Task->Added.AddDynamic(this, &UNFGA_WeaponFire::FinishFire);
		Task->ReadyForActivation();
		if (!IsActive()) return;
	}
	
	TryFire();
}

void UNFGA_WeaponFire::TryFire()
{
	if (IsActive() == false)
		return;
	
	// 안전 검사, 첫 발 대기 중에도 무기가 없어지거나, 교체되거나, 발사 불가 상태가 되면 즉시 종료
	if (WeaponComponent.IsValid() == false || Weapon.IsValid() == false ||
		WeaponComponent->GetEquippedWeapon() != Weapon.Get() ||
		Weapon->CanFire() == false)
	{
		FinishFire();
		return;
	}

	// 입력 유지 검사, 첫 발 대기 중이면 버튼을 뗐어도 발사 준비
	if (!bIsFirstShotPending && !Weapon->HasPendingShots() && !WeaponComponent->IsFireInputHeld())
	{
		FinishFire();
		return;
	}
	
	const float Remaining = Weapon->GetRemainingFireDelay();
	if (Remaining > 0.f)
	{
		WaitForNextShot(Remaining);
		return;
	}
	
	// 점사는 첫 탄에서 조준 준비를 마친다. 입력 해제로 자세가 풀려도 후속 탄은 진행한다.
	if (!Weapon->HasPendingShots() &&
		!UUpperBodyLayerLibrary::IsUpperBodyAimReady(Cast<ACharacter>(GetAvatarActorFromActorInfo())))
	{
		WaitForNextShot(0.02f);
		return;
	}
	
	
	if (Weapon->FireProjectile() == false)
	{
		FinishFire();
		return;
	}

	if (!IsActive() || !Weapon.IsValid()) return;

	//김명현 추가
	bIsFirstShotPending = false;
	SetCanBeCanceled(true);
	
	PlayFireAnimation();
	if (!IsActive() || !Weapon.IsValid()) return;
	if (!CurrentActorInfo->IsLocallyControlled())
	{
		ClientPlayFireAnimation();
	}
	if (!IsActive() || !Weapon.IsValid() || !WeaponComponent.IsValid()) return;

	// 입력을 놓아도 진행 중인 점사의 남은 탄은 발사한다.
	if (Weapon->HasPendingShots())
	{
		WaitForNextShot(Weapon->GetFireInterval());
		return;
	}

	//김명현 추가 (|| WeaponComponent->IsFireInputHeld() == false)
	if (bAutomatic == false || Weapon->CanFire() == false || WeaponComponent->IsFireInputHeld() == false)
	{
		FinishFire();
		return;
	}
	
	WaitForNextShot(Weapon->GetFireInterval());
}

void UNFGA_WeaponFire::ClientPlayFireAnimation_Implementation()
{
	if (IsActive())
	{
		PlayFireAnimation();
	}
}

void UNFGA_WeaponFire::WaitForNextShot(float Delay)
{
	auto* Task = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(Delay, 0.001f));
	Task->OnFinish.AddDynamic(this, &UNFGA_WeaponFire::TryFire);
	Task->ReadyForActivation();
}

void UNFGA_WeaponFire::FinishFire()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UNFGA_WeaponFire::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	//김명현 추가 start
	bIsFirstShotPending = false;
	SetCanBeCanceled(true);
	//김명현 추가 end
	
	if (ActorInfo && ActorInfo->IsNetAuthority() && Weapon.IsValid())
	{
		Weapon->CancelPendingShots();
	}
	Weapon.Reset();
	WeaponComponent.Reset();
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
