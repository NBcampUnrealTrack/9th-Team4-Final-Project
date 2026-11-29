#include "GamePlay/Combat/Skill/Active/Attack/NFGA_SlayerMode.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GAS/Data/NF_SkillGEDataAsset.h"
#include "GAS/Manager/NF_GEManagerSubsystem.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "GAS/Tags/NFTag_Player.h"
#include "Player/Character/NF_Player.h"
#include "Player/Data/NF_PlayerDataAsset.h"
#include "Player/State/NF_PlayerState.h"
#include "TimerManager.h"
#include "UpperBodyBlend/UpperBodyLayer.h"

UNFGA_SlayerMode::UNFGA_SlayerMode()
{
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Attack;
	// 자신의 모드 태그로 진입 GA가 취소되지 않도록 재진입은 CanActivateAbility에서 검사한다.
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Attack);
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Reload);
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Death);
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Traversal);
	ActivationBlockedTags.AddTag(NFTag_LifeState::State_Life_Downed);
	CancelAbilitiesWithTag.AddTag(NFTag_Player::Player_Ability_Zoom);
	CancelAbilitiesWithTag.AddTag(NFTag_Player::Player_Ability_Reload);
	BlockAbilitiesWithTag.AddTag(NFTag_Player::Player_Ability_Fire);
	BlockAbilitiesWithTag.AddTag(NFTag_Player::Player_Ability_Reload);
	BlockAbilitiesWithTag.AddTag(NFTag_Player::Player_Ability_Zoom);
}

UAbilitySystemComponent* UNFGA_SlayerMode::ResolveModeASC(AActor* Avatar) const
{
	const auto* Player = Cast<ANF_Player>(Avatar);
	const auto* State = Player ? Player->GetPlayerState<ANF_PlayerState>() : nullptr;
	return State ? State->GetAbilitySystemComponent() : nullptr;
}

bool UNFGA_SlayerMode::CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* RelevantTags) const
{
	const auto* Player = Info ? Cast<ANF_Player>(Info->AvatarActor.Get()) : nullptr;
	const auto* State = Player ? Player->GetPlayerState<ANF_PlayerState>() : nullptr;
	auto* Receiver = ResolveModeASC(Info ? Info->AvatarActor.Get() : nullptr);
	const auto* Settings = Info ? Cast<UNF_ActiveSkillDataAsset>(ResolveSkillData(Handle, Info)) : nullptr;
	const auto Effect = UNF_GEManagerSubsystem::FindEffect(Player, &UNF_SkillGEDataAsset::NF_SlayerModeDuration_GEClass);
	return Player && State && State->NF_PlayerDataAsset && Receiver && Player->NF_WeaponComponent
		&& IsValid(Player->NF_WeaponComponent->GetEquippedWeapon()) && IsValid(Player->SwordMeshComponent)
		&& !Receiver->HasMatchingGameplayTag(NFTag_Player::Player_State_SlayerMode)
		&& !Receiver->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
		&& !Receiver->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed)
		&& Settings && !Settings->ExecutionActorClass && !Settings->bRequiresConfirmedTargetData && !Settings->bLoopCastMontage
		&& (Settings->ExecutionMode != ENF_SkillExecutionMode::Timed || Settings->ExecutionDuration > 0.f)
		&& Effect && Effect->GetDefaultObject<UGameplayEffect>()->DurationPolicy == EGameplayEffectDurationType::HasDuration
		&& Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, RelevantTags);
}

void UNFGA_SlayerMode::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
	bWeaponsPrepared = false;
	bModeApplied = false;
	EntryPlayer = Info ? Cast<ANF_Player>(Info->AvatarActor.Get()) : nullptr;
	if (!Info || !Info->IsNetAuthority() || !EntryPlayer.IsValid() || !CanContinueSkillExecution())
	{
		EndAbility(Handle, Info, Activation, true, true);
		return;
	}
	// 자체 진입 처리를 사용하며, 공통 베이스의 실행 액터 자동 생성은 호출하지 않는다.
	StartChargeVisual();
	if (GetCastTime() > 0.f) { GetWorld()->GetTimerManager().SetTimer(CastTimer, this, &ThisClass::ExecuteEntry, GetCastTime(), false); }
	else { ExecuteEntry(); }
}

bool UNFGA_SlayerMode::PrepareWeapons()
{
	if (bWeaponsPrepared) { return EntryWeapon.IsValid(); }
	auto* Player = EntryPlayer.Get();
	const auto* State = Player ? Player->GetPlayerState<ANF_PlayerState>() : nullptr;
	const auto* Data = State ? State->NF_PlayerDataAsset.Get() : nullptr;
	auto* Weapons = Player ? Player->NF_WeaponComponent.Get() : nullptr;
	auto* Weapon = Weapons ? Weapons->GetEquippedWeapon() : nullptr;
	if (!Data || !IsValid(Weapon) || !IsValid(Player->VisualMesh) || !IsValid(Player->SwordMeshComponent)) { return false; }
	Weapons->StopFire();
	EntryWeapon = Weapon;
	OriginalWeaponMesh = Weapons->GetEquippedWeaponMesh();
	OriginalWeaponType = Weapons->GetEquippedWeaponType();
	OriginalWeaponSocket = Weapons->GetEquippedWeaponSocketName();
	OriginalSwordSocket = Player->SwordMeshComponent->GetAttachSocketName();
	if (!OriginalWeaponMesh.IsValid()) { return false; }
	Player->SetPreviousWeaponMesh(OriginalWeaponMesh.Get());
	Player->SetPreviousWeaponType(OriginalWeaponType);
	Player->SetPreviousWeaponSocketName(OriginalWeaponSocket);
	bWeaponsPrepared = true;
	if (!OriginalWeaponMesh->AttachToComponent(Player->VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Data->GunKeepSocket)
		|| !Player->SwordMeshComponent->AttachToComponent(Player->VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Data->SwordAttackSocket)) { return false; }
	Player->SetNF_WeaponType(ENF_WeaponType::Sword);
	if (Player->IsLocallyControlled()) { UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(Player, false); }
	return true;
}

void UNFGA_SlayerMode::ExecuteEntry()
{
	if (!IsActive()) { return; }
	auto* Player = EntryPlayer.Get();
	auto* Receiver = ResolveModeASC(Player);
	if (!IsValid(Player) || Player != GetAvatarActorFromActorInfo() || !Receiver || !CanContinueSkillExecution()
		|| Receiver->HasMatchingGameplayTag(NFTag_Player::Player_State_SlayerMode) || !PrepareWeapons())
	{
		CancelModeEntry();
		return;
	}
	// DA의 완료 후 실행 옵션을 사용하면 공통 몽타주 완료 알림 뒤 이 함수로 돌아온다.
	if (DeferExecutionForCastMontage(FSimpleDelegate::CreateUObject(this, &ThisClass::ExecuteEntry))) { return; }
	if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo) || !IsActive())
	{
		if (IsActive()) { CancelModeEntry(); }
		return;
	}
	if (GetActiveSettings().CastMontage)
	{
		// 완료 대기 여부와 재생 속도·섹션은 공통 액티브 베이스가 처리한다. 중복 재생하지 않는다.
		FinishModeEntry();
		return;
	}
	// 새 DA에 몽타주를 지정하지 않은 기존 BP는 플레이어 DA의 진입 몽타주를 계속 사용한다.
	const auto* State = Player->GetPlayerState<ANF_PlayerState>();
	auto* Montage = State && State->NF_PlayerDataAsset ? State->NF_PlayerDataAsset->SlayerMode.Get() : nullptr;
	if (!Montage) { FinishModeEntry(); return; }
	LegacyMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage,
		GetActiveSettings().CastMontagePlayRate, GetActiveSettings().CastMontageStartSection, true);
	if (!LegacyMontageTask) { CancelModeEntry(); return; }
	LegacyMontageTask->OnCompleted.AddDynamic(this, &ThisClass::FinishModeEntry);
	LegacyMontageTask->OnInterrupted.AddDynamic(this, &ThisClass::CancelModeEntry);
	LegacyMontageTask->OnCancelled.AddDynamic(this, &ThisClass::CancelModeEntry);
	LegacyMontageTask->ReadyForActivation();
}

void UNFGA_SlayerMode::FinishModeEntry()
{
	if (!IsActive()) { return; }
	auto* Player = EntryPlayer.Get();
	auto* Receiver = ResolveModeASC(Player);
	const auto Effect = UNF_GEManagerSubsystem::FindEffect(Player, &UNF_SkillGEDataAsset::NF_SlayerModeDuration_GEClass);
	if (!IsValid(Player) || Player != GetAvatarActorFromActorInfo() || !Receiver || !CanContinueSkillExecution() || !Effect
		|| !Player->NF_WeaponComponent || Player->NF_WeaponComponent->GetEquippedWeapon() != EntryWeapon.Get())
	{
		CancelModeEntry();
		return;
	}
	auto Spec = Receiver->MakeOutgoingSpec(Effect, GetAbilityLevel(), Receiver->MakeEffectContext());
	if (!Spec.IsValid()) { CancelModeEntry(); return; }
	if (GetSkillExecutionMode() == ENF_SkillExecutionMode::Timed) { Spec.Data->SetDuration(GetExecutionDuration(), true); }
	// GE 적용 콜백에서 GA가 종료되더라도 성공한 검 전환을 복구하지 않는다.
	bModeApplied = true;
	const TWeakObjectPtr<UAbilitySystemComponent> ModeASC = Receiver;
	const auto Applied = Receiver->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	bModeApplied = ModeASC.IsValid() && Applied.IsValid() && ModeASC->GetActiveGameplayEffect(Applied) != nullptr;
	if (!bModeApplied) { RestoreWeapons(); if (IsActive()) { CancelModeEntry(); } return; }
	Player = EntryPlayer.Get();
	if (IsValid(Player) && IsValid(Player->SwordMeshComponent)) { Player->SwordMeshComponent->SetVisibility(true); }
	ModeASC->ExecuteGameplayCue(NFTag_Player::GameplayCue_Slayer_Equip, ModeASC->MakeEffectContext());
	if (IsActive()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false); }
}

void UNFGA_SlayerMode::CancelModeEntry()
{
	if (IsActive()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); }
}

void UNFGA_SlayerMode::RestoreWeapons()
{
	auto* Player = EntryPlayer.Get();
	if (!bWeaponsPrepared || bModeApplied || !IsValid(Player) || !IsValid(Player->VisualMesh)) { return; }
	if (OriginalWeaponMesh.IsValid() && Player->NF_WeaponComponent && Player->NF_WeaponComponent->GetEquippedWeapon() == EntryWeapon.Get())
	{
		OriginalWeaponMesh->AttachToComponent(Player->VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, OriginalWeaponSocket);
		Player->SetNF_WeaponType(OriginalWeaponType);
	}
	if (IsValid(Player->SwordMeshComponent))
	{
		Player->SwordMeshComponent->AttachToComponent(Player->VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, OriginalSwordSocket);
		Player->SwordMeshComponent->SetVisibility(false);
	}
	bWeaponsPrepared = false;
}

void UNFGA_SlayerMode::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
	FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled)
{
	if (!IsEndAbilityValid(Handle, Info)) { return; }
	if (ScopeLockCount > 0) { Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled); return; }
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(CastTimer); }
	if (LegacyMontageTask)
	{
		LegacyMontageTask->OnCompleted.RemoveDynamic(this, &ThisClass::FinishModeEntry);
		LegacyMontageTask->OnInterrupted.RemoveDynamic(this, &ThisClass::CancelModeEntry);
		LegacyMontageTask->OnCancelled.RemoveDynamic(this, &ThisClass::CancelModeEntry);
	}
	LegacyMontageTask = nullptr;
	RestoreWeapons();
	Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled);
}
