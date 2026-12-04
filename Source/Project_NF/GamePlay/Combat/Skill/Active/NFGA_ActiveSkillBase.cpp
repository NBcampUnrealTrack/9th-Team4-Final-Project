#include "GamePlay/Combat/Skill/Active/NFGA_ActiveSkillBase.h"
#include "Animation/AnimMontage.h"
#include "GAS/Foundation/NF_AbilitySystemComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GamePlay/Combat/Skill/Preview/NF_SkillViewPoint.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "Engine/World.h"
#include "AbilitySystemComponent.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "TimerManager.h"
#include "Project_NF.h"
#include "GameFramework/Pawn.h"
#include "GamePlay/Combat/Skill/Preview/NF_SkillPreviewActor.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "GamePlay/Combat/Components/NF_GroundTargetingComponent.h"
#include "GamePlay/Combat/Components/NF_DetonationComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillVisualActor.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillSoundActor.h"
#include "Player/Character/NF_Player.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCameraActor.h"

UNFGA_ActiveSkillBase::UNFGA_ActiveSkillBase()
{
	ActivationBlockedTags.AddTag(NFTag_BossCombat::State_Stunned);
	InitializeNativeSkillDefaults(CreateDefaultSubobject<UNF_ActiveSkillDataAsset>(TEXT("NativeActiveSkillDefaults"), true));
}

void UNFGA_ActiveSkillBase::PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
	const FGameplayEventData* TriggerEventData)
{
	Super::PreActivate(Handle, ActorInfo, ActivationInfo, OnGameplayAbilityEndedDelegate, TriggerEventData);
	if (IsActive() && ActorInfo && ActorInfo->IsNetAuthority()) { EquipSkillWeapon(); }
}

void UNFGA_ActiveSkillBase::EquipSkillWeapon()
{
	if (SkillWeaponPlayer.IsValid() || (SkillWeaponType != ENF_WeaponType::Sword && SkillWeaponType != ENF_WeaponType::Laser
		&& SkillWeaponType != ENF_WeaponType::Grenade && SkillWeaponType != ENF_WeaponType::StickyBomb)) { return; }
	auto* Player = Cast<ANF_Player>(GetAvatarActorFromActorInfo());
	if (!IsValid(Player) || !Player->HasAuthority() || Player->IsActorBeingDestroyed()) { return; }
	const ENF_WeaponType PreviousType = Player->GetNF_WeaponType();
	if (PreviousType < ENF_WeaponType::AR || PreviousType > ENF_WeaponType::SR) { return; }
	Player->SwitchToSubWeapon(SkillWeaponType);
	// SwitchToSubWeapon은 무기/메시가 없으면 아무 작업 없이 반환하므로 성공을 확인한다.
	if (Player->GetNF_WeaponType() != SkillWeaponType) { return; }
	SkillWeaponPlayer = Player;
	EquippedSkillWeaponType = SkillWeaponType;
	Player->ForceNetUpdate();
	if (!IsActive()) { RestoreSkillWeapon(); }
}

void UNFGA_ActiveSkillBase::RestoreSkillWeapon()
{
	auto* Player = SkillWeaponPlayer.Get();
	const ENF_WeaponType Type = EquippedSkillWeaponType;
	SkillWeaponPlayer.Reset();
	EquippedSkillWeaponType = ENF_WeaponType::None;
	// 자신이 실제로 교체한 플레이어/무기만 복구한다. 다른 스킬의 교체는 건드리지 않는다.
	if (IsValid(Player) && Player->HasAuthority() && !Player->IsActorBeingDestroyed()
		&& Player->GetNF_WeaponType() == Type)
	{
		Player->RestorePreviousWeapon();
		Player->ForceNetUpdate();
	}
}

void UNFGA_ActiveSkillBase::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	if (SkillWeaponPlayer.IsValid() && (!ActorInfo || SkillWeaponPlayer.Get() != ActorInfo->AvatarActor.Get()))
	{
		RestoreSkillWeapon();
	}
	Super::OnAvatarSet(ActorInfo, Spec);
}

bool UNFGA_ActiveSkillBase::BeginLocalPreview()
{
	const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
	if (!ActorInfo || !ActorInfo->IsLocallyControlled() || !GetActiveSettings().PreviewActorClass
		|| IsActive() || !CanActivateAbility(CurrentSpecHandle, ActorInfo))
	{
		return false;
	}
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!IsValid(Avatar) || !Avatar->GetWorld())
	{
		return false;
	}
	EndLocalPreview();
	FActorSpawnParameters Params;
	Params.Owner = Avatar;
	Params.Instigator = Cast<APawn>(Avatar);
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	LocalPreviewActor = Avatar->GetWorld()->SpawnActor<ANF_SkillPreviewActor>(GetActiveSettings().PreviewActorClass, FTransform::Identity, Params);
	if (!IsValid(LocalPreviewActor) || !LocalPreviewActor->InitializePreview(Avatar, this))
	{
		EndLocalPreview();
		return false;
	}
	return true;
}

void UNFGA_ActiveSkillBase::CommitExecute(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	StopChargeVisual(true);
	Super::CommitExecute(Handle, ActorInfo, ActivationInfo);
	if (IsActive() && GetSkillType() == ENF_SkillType::Active) { StartCastCamera(); }
	if (IsActive() && GetSkillType() == ENF_SkillType::Active && ActorInfo && ActorInfo->IsNetAuthority()
		&& !bActivationSoundRequested)
	{
		bActivationSoundRequested = true;
		const bool bLoop = GetActiveSettings().bLoopActivationSound && GetSkillExecutionMode() != ENF_SkillExecutionMode::Instant;
		const float SoundDuration = bLoop && GetSkillExecutionMode() == ENF_SkillExecutionMode::Timed
			? GetExecutionDuration() : 0.f;
		auto* Sound = ANF_SkillSoundActor::SpawnForSkill(GetAvatarActorFromActorInfo(),
			GetActiveSettings().ActivationSound, SoundDuration, bLoop);
		if (bLoop) { ActiveActivationSound = Sound; }
	}
	// All native active skills commit at effect execution, after targeting/cast delay checks.
	// Do not wait for the animation or bind animation completion to EndAbility.
	if (IsActive() && GetSkillType() == ENF_SkillType::Active) { PlayCastMontage(ActorInfo); }
	if (IsActive() && GetSkillType() == ENF_SkillType::Active) { StartSkillVisual(); }
}

void UNFGA_ActiveSkillBase::StartSkillVisual()
{
	const auto* Info = GetCurrentActorInfo();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	FNF_SkillVisualSettings Settings = GetActiveSettings().VisualSettings;
	if (!IsActive() || bSkillVisualRequested || !Info || !Info->IsNetAuthority() || !IsValid(Avatar)
		|| !Avatar->GetWorld() || !Settings.VisualActorClass || !Settings.IsValid()
		|| Settings.VisualActorClass->HasAnyClassFlags(CLASS_Abstract)) { return; }
	bSkillVisualRequested = true;
	bSkillVisualInstant = GetSkillExecutionMode() == ENF_SkillExecutionMode::Instant;
	if (Settings.MeshName.IsNone() && Info->SkeletalMeshComponent.IsValid())
	{
		Settings.MeshName = Info->SkeletalMeshComponent->GetFName();
	}
	const FTransform Offset(Settings.RotationOffset, Settings.LocationOffset, Settings.Scale);
	const FTransform SpawnTransform = Offset * Avatar->GetActorTransform();
	auto* Visual = Avatar->GetWorld()->SpawnActorDeferred<ANF_SkillVisualActor>(Settings.VisualActorClass,
		SpawnTransform, Avatar, Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!IsValid(Visual)) { return; }
	// BP BeginPlay/VisualStarted가 동기적으로 GA를 취소해도 종료 경로가 이 액터를 찾는다.
	ActiveSkillVisual = Visual;
	auto* PreviousVisual = ActiveChargeVisualActor.Get();
	if (!Visual->InitializeVisual(Avatar, Settings, bSkillVisualInstant, false, PreviousVisual))
	{
		ActiveSkillVisual = nullptr;
		Visual->Destroy();
		return;
	}
	Visual->FinishSpawning(SpawnTransform);
	if (IsValid(PreviousVisual)) { PreviousVisual->StopVisualAfter(Visual); }
	ActiveChargeVisualActor = nullptr;
	if (!IsActive() && IsValid(Visual)) { Visual->StopVisual(); }
}

void UNFGA_ActiveSkillBase::StopSkillVisual()
{
	auto* Visual = ActiveSkillVisual.Get();
	ActiveSkillVisual = nullptr;
	if (IsValid(Visual)) { Visual->StopVisual(); }
}

void UNFGA_ActiveSkillBase::StartChargeVisual()
{
	const auto* Info = GetCurrentActorInfo();
	const auto& Settings = GetActiveSettings();
	if (!IsActive() || !Info || !Info->IsNetAuthority()
		|| !FMath::IsFinite(GetCastTime()) || GetCastTime() <= 0.f) { return; }
	if (!IsValid(ActiveSkillCamera) && Settings.VisualSettings.ChargeFOVCurve)
	{
		ActiveSkillCamera = ANF_SkillCameraActor::SpawnForSkill(GetAvatarActorFromActorInfo(), Settings.VisualSettings, true, GetCastTime());
	}
	// 사운드는 몽타주/Niagara 지정 여부와 독립적으로 시작한다.
	if (!IsValid(ActiveChargeSound))
	{
		ActiveChargeSound = ANF_SkillSoundActor::SpawnForSkill(GetAvatarActorFromActorInfo(), Settings.ChargeSound, GetCastTime());
	}
	if (Settings.ChargeMontage && !IsValid(ActiveChargeMontageVisual) && Info->SkeletalMeshComponent.IsValid())
	{
		auto* Visual = ANF_SkillCastVisual::SpawnForCast(GetAvatarActorFromActorInfo(), Info->SkeletalMeshComponent->GetFName(),
			Settings.ChargeMontage, Settings.ChargeMontagePlayRate, Settings.ChargeMontageStartSection,
			Info->AffectedAnimInstanceTag, Settings.bLoopChargeMontage, true, Settings.ChargeMontagePlayRateCurve);
		ActiveChargeMontageVisual = Visual;
		if (IsValid(Visual))
		{
			Visual->SetLifeSpan(GetCastTime());
			if (!IsActive()) { Visual->Destroy(); ActiveChargeMontageVisual = nullptr; }
		}
	}
	const auto& ActorSettings = Settings.ChargeVisual.ActorVisualSettings;
	if (IsActive() && !IsValid(ActiveChargeVisualActor) && ActorSettings.VisualActorClass && ActorSettings.IsValid()
		&& !ActorSettings.VisualActorClass->HasAnyClassFlags(CLASS_Abstract))
	{
		AActor* Avatar = GetAvatarActorFromActorInfo();
		if (IsValid(Avatar) && Avatar->GetWorld())
		{
			FNF_SkillVisualSettings ChargeSettings = ActorSettings;
			ChargeSettings.InstantDuration = GetCastTime();
			const FTransform Transform = FTransform(ChargeSettings.RotationOffset, ChargeSettings.LocationOffset, ChargeSettings.Scale)
				* Avatar->GetActorTransform();
			auto* Visual = Avatar->GetWorld()->SpawnActorDeferred<ANF_SkillVisualActor>(ChargeSettings.VisualActorClass,
				Transform, Avatar, Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (IsValid(Visual))
			{
				ActiveChargeVisualActor = Visual;
				if (!Visual->InitializeVisual(Avatar, ChargeSettings, false, true))
				{
					ActiveChargeVisualActor = nullptr;
					Visual->Destroy();
				}
				else
				{
					Visual->FinishSpawning(Transform);
					if (!IsActive()) { Visual->StopVisual(); ActiveChargeVisualActor = nullptr; }
				}
			}
		}
	}
	if (!IsActive() || !Settings.ChargeVisual.NiagaraSystem || IsValid(ActiveChargeVisual)) { return; }
	FNF_SkillChargeVisualSettings VisualSettings = Settings.ChargeVisual;
	if (VisualSettings.MeshName.IsNone() && Info->SkeletalMeshComponent.IsValid())
	{
		VisualSettings.MeshName = Info->SkeletalMeshComponent->GetFName();
	}
	ActiveChargeVisual = ANF_SkillCastVisual::SpawnForCharge(GetAvatarActorFromActorInfo(), VisualSettings, GetCastTime());
}

void UNFGA_ActiveSkillBase::StopChargeVisual(bool bKeepMaterialActor)
{
	if (!bKeepMaterialActor)
	{
		if (IsValid(ActiveChargeVisualActor)) { ActiveChargeVisualActor->StopVisual(); }
		ActiveChargeVisualActor = nullptr;
	}
	if (IsValid(ActiveSkillCamera)) { ActiveSkillCamera->StopCharge(); }
	if (IsValid(ActiveChargeSound)) { ActiveChargeSound->Destroy(); }
	ActiveChargeSound = nullptr;
	if (IsValid(ActiveChargeVisual)) { ActiveChargeVisual->Destroy(); }
	ActiveChargeVisual = nullptr;
	if (IsValid(ActiveChargeMontageVisual)) { ActiveChargeMontageVisual->Destroy(); }
	ActiveChargeMontageVisual = nullptr;
}

void UNFGA_ActiveSkillBase::StartCastCamera()
{
	const auto* Info = GetCurrentActorInfo();
	if (bCastCameraRequested || !Info || !Info->IsNetAuthority() || !IsActive()) { return; }
	bCastCameraRequested = true;
	if (IsValid(ActiveSkillCamera)) { ActiveSkillCamera->StartCast(); }
	else if (GetActiveSettings().VisualSettings.CastFOVCurve)
	{
		ActiveSkillCamera = ANF_SkillCameraActor::SpawnForSkill(GetAvatarActorFromActorInfo(), GetActiveSettings().VisualSettings, false, 0.f);
	}
}

void UNFGA_ActiveSkillBase::StopSkillCamera(bool bAllowCastToFinish)
{
	if (IsValid(ActiveSkillCamera) && !(bAllowCastToFinish && bCastCameraRequested)) { ActiveSkillCamera->StopCamera(); }
	ActiveSkillCamera = nullptr;
	bCastCameraRequested = false;
}

void UNFGA_ActiveSkillBase::PlayCastMontage(const FGameplayAbilityActorInfo* ActorInfo)
{
	if (!GetActiveSettings().CastMontage || bCastMontageRequested || !ActorInfo || !ActorInfo->IsNetAuthority()) { return; }
	bCastMontageRequested = true;
	AActor* Avatar = ActorInfo->AvatarActor.Get();
	// Dedicated servers need not initialize an AnimInstance to relay a cosmetic to clients.
	USkeletalMeshComponent* Mesh = ActorInfo->SkeletalMeshComponent.Get();
	if (!IsValid(Avatar) || !Avatar->GetWorld() || !IsValid(Mesh))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[SkillAnimation] 시전 모션 생략: ASC의 애니메이션 메시가 없습니다. GA=%s"), *GetName());
		return;
	}
	const bool bLoop = GetActiveSettings().bLoopCastMontage;
	auto* Visual = ANF_SkillCastVisual::SpawnForCast(Avatar, Mesh->GetFName(), GetActiveSettings().CastMontage, GetActiveSettings().CastMontagePlayRate,
		GetActiveSettings().CastMontageStartSection, ActorInfo->AffectedAnimInstanceTag, bLoop, false, GetActiveSettings().CastMontagePlayRateCurve);
	if (bLoop)
	{
		ActiveCastMontageVisual = Visual;
		if (!IsActive() && IsValid(Visual)) { Visual->Destroy(); ActiveCastMontageVisual = nullptr; }
	}
}

bool UNFGA_ActiveSkillBase::DeferExecutionForCastMontage(FSimpleDelegate Execution)
{
	const auto& Settings = GetActiveSettings();
	if ((!Settings.bExecuteAfterCastMontage && !Settings.bExecuteOnCastMontageNotify) || bCastMontageCompleted) { return false; }
	if (bWaitingForCastMontage) { return true; }
	const auto* Info = GetCurrentActorInfo();
	if (!IsActive() || !Info || !Info->IsNetAuthority() || !Execution.IsBound()
		|| !CanContinueSkillExecution() || !Settings.HasValidMontageCompletionSettings())
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[SkillAnimation] Montage wait rejected GA=%s: check authority/state, montage, loop, section links and play rate. Notify mode requires Instant, completion option off and exactly one named montage notify."), *GetName());
		if (IsActive()) { EndAbility(CurrentSpecHandle, Info, CurrentActivationInfo, true, true); }
		return true;
	}
	StopChargeVisual(true);
	bWaitingForCastMontage = true;
	bCastMontageRequested = true; // CommitExecute must not replay the completed montage.
	PendingMontageExecution = MoveTemp(Execution);
	AActor* Avatar = GetAvatarActorFromActorInfo();
	USkeletalMeshComponent* Mesh = Info->SkeletalMeshComponent.Get();
	if (!IsValid(Avatar) || !IsValid(Mesh))
	{
		HandleCastMontageFinished(true);
		return true;
	}
	StartCastCamera();
	ActiveCastMontageVisual = ANF_SkillCastVisual::SpawnForCast(Avatar, Mesh->GetFName(), Settings.CastMontage,
		Settings.CastMontagePlayRate, Settings.CastMontageStartSection, Info->AffectedAnimInstanceTag,
		false, true, Settings.CastMontagePlayRateCurve);
	if (!IsValid(ActiveCastMontageVisual))
	{
		HandleCastMontageFinished(true);
		return true;
	}
	UE_LOG(LogProject_NF, Log, TEXT("[SkillAnimation] Waiting for cast montage GA=%s Montage=%s"), *GetName(), *GetNameSafe(Settings.CastMontage));
	if (Settings.bExecuteOnCastMontageNotify)
	{
		float NotifyTime = 0.f;
		if (!Settings.GetCastExecutionNotifyTime(NotifyTime)) { HandleCastMontageFinished(true); return true; }
		ActiveCastMontageVisual->TrackExecutionNotify(NotifyTime, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleCastExecutionNotify));
	}
	ActiveCastMontageVisual->BeginCompletionTracking(FNF_SkillMontageFinished::CreateUObject(this, &ThisClass::HandleCastMontageFinished));
	return true;
}

bool UNFGA_ActiveSkillBase::DeferActivationForCastMontage(const FGameplayEventData* TriggerEventData)
{
	if ((!GetActiveSettings().bExecuteAfterCastMontage && !GetActiveSettings().bExecuteOnCastMontageNotify) || bCastMontageCompleted) { return false; }
	const bool bHasEvent = TriggerEventData != nullptr;
	if (!bWaitingForCastMontage) { DeferredActivationEvent = bHasEvent ? *TriggerEventData : FGameplayEventData(); }
	return DeferExecutionForCastMontage(FSimpleDelegate::CreateWeakLambda(this, [this, bHasEvent]()
	{
		// Keep the copied event referenced until this resumed activation returns.
		ActivateAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, bHasEvent ? &DeferredActivationEvent : nullptr);
	}));
}

void UNFGA_ActiveSkillBase::HandleCastExecutionNotify()
{
	if (!bWaitingForCastMontage || !IsActive() || !GetActiveSettings().bExecuteOnCastMontageNotify) { return; }
	if (!CanContinueSkillExecution())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	bWaitingForCastMontage = false;
	bCastMontageCompleted = true; // 실행 콜백의 Defer 호출은 통과시키고 몽타주는 재시작하지 않는다.
	bWaitingForCastRecovery = true;
	FSimpleDelegate Execution = MoveTemp(PendingMontageExecution);
	PendingMontageExecution.Unbind();
	UE_LOG(LogProject_NF, Log, TEXT("[SkillAnimation] Execution notify reached GA=%s Notify=%s"),
		*GetName(), *GetActiveSettings().CastMontageExecutionNotify.ToString());
	Execution.ExecuteIfBound();
}

void UNFGA_ActiveSkillBase::HandleCastMontageFinished(bool bInterrupted)
{
	if (bWaitingForCastRecovery)
	{
		bWaitingForCastRecovery = false;
		if (IsActive() && (bInterrupted || bEndAfterCastRecovery))
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bInterrupted);
		}
		return;
	}
	if (!bWaitingForCastMontage) { return; }
	// Notify 없이 끝난 경우 완료 시점에 대신 투척하지 않는다.
	if (GetActiveSettings().bExecuteOnCastMontageNotify) { bInterrupted = true; }
	bWaitingForCastMontage = false;
	FSimpleDelegate Execution = MoveTemp(PendingMontageExecution);
	PendingMontageExecution.Unbind();
	if (!IsActive()) { return; }
	if (bInterrupted || !CanContinueSkillExecution())
	{
		UE_LOG(LogProject_NF, Log, TEXT("[SkillAnimation] Cast montage wait canceled GA=%s Interrupted=%d"), *GetName(), bInterrupted);
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	bCastMontageCompleted = true;
	UE_LOG(LogProject_NF, Log, TEXT("[SkillAnimation] Cast montage completed; executing GA=%s"), *GetName());
	Execution.ExecuteIfBound();
}

void UNFGA_ActiveSkillBase::CancelCastMontageWait()
{
	bWaitingForCastRecovery = false;
	bEndAfterCastRecovery = false;
	bWaitingForCastMontage = false;
	bCastMontageCompleted = false;
	PendingMontageExecution.Unbind();
	if (IsValid(ActiveCastMontageVisual)) { ActiveCastMontageVisual->CancelCompletionTracking(); }
}

void UNFGA_ActiveSkillBase::EndLocalPreview()
{
	if (IsValid(LocalPreviewActor))
	{
		LocalPreviewActor->Destroy();
	}
	LocalPreviewActor = nullptr;
}

bool UNFGA_ActiveSkillBase::GetSkillPreviewData_Implementation(AActor* SourceAvatar, FNF_SkillPreviewData& OutData) const
{
	if (UsesProjectileExecution()) { return GetActiveSettings().ExecutionActorClass->GetDefaultObject<ANF_SkillExecutionActor>()->GetProjectilePreviewData(SourceAvatar, OutData); }
	OutData = GetActiveSettings().PreviewData;
	return IsValid(SourceAvatar);
}

void UNFGA_ActiveSkillBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	if (!CanContinueSkillExecution() || ((GetActiveSettings().bRequiresConfirmedTargetData || UsesProjectileExecution())
		&& (!ActorInfo || !ActorInfo->IsNetAuthority()
			|| !UNFGA_ActiveSkillBase::ValidateConfirmedTargetData_Implementation(ConfirmedTargetData)
			|| !ValidateConfirmedTargetData(ConfirmedTargetData))))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (GetActiveSettings().ExecutionActorClass)
	{
		if (!ActorInfo || !ActorInfo->IsNetAuthority()) { EndAbility(Handle, ActorInfo, ActivationInfo, true, true); return; }
		if (GetCastTime() > 0.0f) { StartChargeVisual(); GetWorld()->GetTimerManager().SetTimer(AutomaticCastTimer, this, &UNFGA_ActiveSkillBase::StartAutomaticExecution, GetCastTime(), false); }
		else { StartAutomaticExecution(); }
		return;
	}
	// 실행 클래스 미지정 GA의 기존 BP 실행은 유지한다.
	if (DeferActivationForCastMontage(TriggerEventData)) { return; }
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
}

void UNFGA_ActiveSkillBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (!IsEndAbilityValid(Handle, ActorInfo)) { return; }
	if (ScopeLockCount > 0)
	{
		Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
		return;
	}
	// 투척 결과는 이미 분리되어 유지된다. 정상 종료만 후속 모션 완료까지 미룬다.
	if (!bWasCancelled && bWaitingForCastRecovery)
	{
		bEndAfterCastRecovery = true;
		return;
	}
	RestoreSkillWeapon();
	if (bWasCancelled || !bSkillVisualInstant) { StopSkillVisual(); }
	else { ActiveSkillVisual = nullptr; } // Instant 연출은 자체 타이머로 종료한다.
	bSkillVisualRequested = false;
	bSkillVisualInstant = false;
	CancelCastMontageWait();
	bCastMontageRequested = false;
	bActivationSoundRequested = false;
	if (IsValid(ActiveActivationSound)) { ActiveActivationSound->Destroy(); }
	ActiveActivationSound = nullptr;
	if (IsValid(ActiveCastMontageVisual)) { ActiveCastMontageVisual->Destroy(); }
	ActiveCastMontageVisual = nullptr;
	StopChargeVisual();
	StopSkillCamera(!bWasCancelled && GetSkillExecutionMode() == ENF_SkillExecutionMode::Instant);
	RuntimeExecutionDuration = -1.f;
	CancelLocalInput();
	ClearConfirmedTargetData();
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(AutomaticCastTimer);
		GetWorld()->GetTimerManager().ClearTimer(AutomaticEndTimer);
	}
	ANF_SkillExecutionActor* Actor = ActiveExecutionActor;
	ActiveExecutionActor = nullptr;
	if (IsValid(Actor))
	{
		Actor->OnExecutionEnded.RemoveAll(this);
		// Also protect launched/deployed results from EMP when their GA was configured as Timed.
		if (!(bWasCancelled && IsBlockedByEMP() && Actor->SurvivesCasterEMP())) { Actor->StopExecution(); }
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UNFGA_ActiveSkillBase::RequestLocalSkillExecution(const FGameplayAbilityTargetDataHandle& TargetData)
{
	auto* ASC = Cast<UNF_AbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
	const auto* Info = GetCurrentActorInfo();
	const auto* Spec = ASC ? ASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (!ASC || !Info || !Info->IsLocallyControlled() || !Spec || Spec->GetPrimaryInstance() != this) { return false; }
	return TargetData.Num() > 0 ? ASC->RequestSkillActivationWithTarget(CurrentSpecHandle, TargetData)
		: ASC->TryActivateAbility(CurrentSpecHandle);
}

bool UNFGA_ActiveSkillBase::HandleLocalSkillPressed()
{
	const auto* Info = GetCurrentActorInfo();
	if (!Info || !Info->IsLocallyControlled() || IsActive()) { return false; }
	if (IsLocalInputHolding()) { return true; } // A second skill-key press does not confirm.
	if (RequiresMouseConfirmation())
	{
		if (!BeginLocalInput()) { return false; }
		if (!InstallMouseConfirmationInput()) { CancelLocalInput(); return false; }
		return true;
	}
	if (auto* ASC = Cast<UNF_AbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo())) { ASC->CancelPendingSkillInput(); }
	FGameplayAbilityTargetDataHandle TargetData;
	return CanActivateAbility(CurrentSpecHandle, Info) && BuildConfirmedTargetData(TargetData)
		&& RequestLocalSkillExecution(TargetData);
}

bool UNFGA_ActiveSkillBase::ConfirmLocalSkillClick()
{
	FGameplayAbilityTargetDataHandle TargetData;
	if (!ConfirmLocalInput(TargetData))
	{
		UE_LOG(LogProject_NF, Log, TEXT("[Skill] Mouse confirmation failed: target invalid or aim canceled. GA=%s"), *GetName());
		return false;
	}
	return RequestLocalSkillExecution(TargetData);
}

bool UNFGA_ActiveSkillBase::InstallMouseConfirmationInput()
{
	const auto* Info = GetCurrentActorInfo();
	auto* PC = Info ? Info->PlayerController.Get() : nullptr;
	auto* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	auto* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!PC || !PC->IsLocalController() || !Subsystem) { return false; }
	ConfirmationMapping = NewObject<UInputMappingContext>(this);
	ConfirmationInput = NewObject<UEnhancedInputComponent>(PC);
	ConfirmationInput->RegisterComponent();
	ConfirmMouseAction = NewObject<UInputAction>(this);
	CancelMouseAction = NewObject<UInputAction>(this);
	ConfirmMouseAction->ValueType = EInputActionValueType::Boolean;
	CancelMouseAction->ValueType = EInputActionValueType::Boolean;
	ConfirmMouseAction->bConsumeInput = true;
	CancelMouseAction->bConsumeInput = true;
	ConfirmationMapping->MapKey(ConfirmMouseAction, EKeys::LeftMouseButton);
	ConfirmationMapping->MapKey(CancelMouseAction, EKeys::RightMouseButton);
	ConfirmationInput->BindAction(ConfirmMouseAction, ETriggerEvent::Started, this, &ThisClass::OnConfirmMouseInput);
	ConfirmationInput->BindAction(CancelMouseAction, ETriggerEvent::Started, this, &ThisClass::OnCancelMouseInput);
	ConfirmationController = PC; ConfirmationSubsystem = Subsystem;
	PC->PushInputComponent(ConfirmationInput);
	// Only reserve mouse buttons during aiming; movement and other key mappings stay available.
	FModifyContextOptions Options;
	Options.bIgnoreAllPressedKeysUntilRelease = true;
	Options.bForceImmediately = true;
	Subsystem->AddMappingContext(ConfirmationMapping, 10000, Options);
	return true;
}

void UNFGA_ActiveSkillBase::RemoveMouseConfirmationInput()
{
	if (auto* Subsystem = ConfirmationSubsystem.Get(); Subsystem && ConfirmationMapping)
	{
		FModifyContextOptions Options;
		Options.bIgnoreAllPressedKeysUntilRelease = true;
		Subsystem->RemoveMappingContext(ConfirmationMapping, Options);
	}
	if (auto* PC = ConfirmationController.Get(); PC && ConfirmationInput) { PC->PopInputComponent(ConfirmationInput); }
	if (ConfirmationInput) { ConfirmationInput->DestroyComponent(); }
	ConfirmationInput = nullptr; ConfirmationMapping = nullptr;
	ConfirmMouseAction = nullptr; CancelMouseAction = nullptr;
	ConfirmationController.Reset(); ConfirmationSubsystem.Reset();
}

void UNFGA_ActiveSkillBase::OnConfirmMouseInput() { ConfirmLocalSkillClick(); }
void UNFGA_ActiveSkillBase::OnCancelMouseInput() { CancelLocalInput(); }

bool UNFGA_ActiveSkillBase::BeginLocalInput()
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Info || !Info->IsLocallyControlled() || !ASC || !IsValid(Avatar) || !Avatar->GetWorld()
		|| GetSkillType() != ENF_SkillType::Active || IsActive() || !CanContinueSkillExecution()
		|| !CanActivateAbility(CurrentSpecHandle, Info))
	{
		return false;
	}
	TArray<TWeakObjectPtr<UNFGA_SkillBase>> HoldingSkills;
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		if (UNFGA_SkillBase* Other = Cast<UNFGA_SkillBase>(Spec.GetPrimaryInstance()))
		{
			HoldingSkills.Add(Other);
		}
	}
	// BP 취소 이벤트가 GA 목록을 수정할 수 있으므로 목록 순회가 끝난 뒤 호출한다.
	for (const TWeakObjectPtr<UNFGA_SkillBase>& Other : HoldingSkills)
	{
		if (Other.IsValid()) { Other->CancelLocalInput(); }
	}
	const FGameplayAbilitySpec* CurrentSpec = ASC->FindAbilitySpecFromHandle(CurrentSpecHandle);
	if (!CurrentSpec || CurrentSpec->GetPrimaryInstance() != this || !Info->IsLocallyControlled()
		|| GetAvatarActorFromActorInfo() != Avatar || IsActive() || !CanContinueSkillExecution()
		|| !CanActivateAbility(CurrentSpecHandle, Info)) { return false; }
	bLocalInputHolding = true;
	Avatar->GetWorld()->GetTimerManager().SetTimer(LocalInputTimer, this,
		&UNFGA_ActiveSkillBase::CheckLocalInputValidity, 0.05f, true);
	if (GetActiveSettings().PreviewActorClass)
	{
		BeginLocalPreview(); // 표시 실패는 입력 자체를 막지 않는다.
	}
	return bLocalInputHolding;
}

bool UNFGA_ActiveSkillBase::ConfirmLocalInput(FGameplayAbilityTargetDataHandle& OutTargetData)
{
	OutTargetData.Clear();
	CheckLocalInputValidity();
	if (!bLocalInputHolding)
	{
		return false;
	}
	const bool bValid = BuildConfirmedTargetData(OutTargetData);
	// 정상 확정은 취소 이벤트를 발생시키지 않는다.
	bLocalInputHolding = false;
	CancelLocalInput();
	return bValid;
}

void UNFGA_ActiveSkillBase::CancelLocalInput()
{
	const bool bWasHolding = bLocalInputHolding;
	bLocalInputHolding = false;
	RemoveMouseConfirmationInput();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LocalInputTimer);
	}
	EndLocalPreview();
	if (bWasHolding)
	{
		LocalInputCanceled();
	}
}

void UNFGA_ActiveSkillBase::CheckLocalInputValidity()
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	if (bLocalInputHolding && (!Info || !Info->IsLocallyControlled()
		|| (ConfirmationInput && Info->PlayerController.Get() != ConfirmationController.Get())
		|| !IsValid(GetAvatarActorFromActorInfo()) || IsActive() || !CanContinueSkillExecution()
		|| !CanActivateAbility(CurrentSpecHandle, Info)))
	{
		CancelLocalInput();
	}
}





bool UNFGA_ActiveSkillBase::BuildConfirmedTargetData_Implementation(FGameplayAbilityTargetDataHandle& OutTargetData) const
{
	OutTargetData.Clear();
	if (UsesProjectileExecution())
	{
		AActor* Avatar = GetAvatarActorFromActorInfo();
		if (!IsValid(Avatar)) { return false; }
		FVector Eyes;
		FRotator Aim;
		NFGetSkillViewPoint(Avatar, Eyes, Aim);
		OutTargetData = MakeSkillTargetData(ENF_SkillTargetKind::Direction, FVector::ZeroVector, Aim.Vector());
		return true;
	}
	if (GetActiveSettings().bRequiresConfirmedTargetData && GetActiveSettings().ExecutionActorClass)
	{
		FNF_SkillPreviewData Data;
		FHitResult Hit;
		FVector Direction;
		if (!GetSkillPreviewData(GetAvatarActorFromActorInfo(), Data)
			|| !UNF_GroundTargetingComponent::CalculateGroundTarget(GetAvatarActorFromActorInfo(), Data.TargetRange, Data.GroundSearchDepth, Hit, Direction)) { return false; }
		OutTargetData = MakeSkillTargetData(ENF_SkillTargetKind::GroundPoint, Hit.ImpactPoint, Direction);
		return true;
	}
	return !GetActiveSettings().bRequiresConfirmedTargetData;
}

bool UNFGA_ActiveSkillBase::ValidateConfirmedTargetData_Implementation(const FGameplayAbilityTargetDataHandle& TargetData) const
{
	if (TargetData.Num() == 0) { return !GetActiveSettings().bRequiresConfirmedTargetData && !UsesProjectileExecution(); }
	const FNF_SkillTargetData* Data = FNF_SkillTargetData::Get(TargetData);
	if (!Data || Data->Location.ContainsNaN() || Data->AimDirection.ContainsNaN()
		|| !FMath::IsNearlyEqual(Data->AimDirection.SizeSquared(), 1.0, 0.02)) { return false; }
	if (UsesProjectileExecution())
	{
		return Data->Kind == ENF_SkillTargetKind::Direction
			&& GetActiveSettings().ExecutionActorClass->GetDefaultObject<ANF_SkillExecutionActor>()->ValidateProjectileDirection(GetAvatarActorFromActorInfo(), Data->AimDirection);
	}
	if (GetActiveSettings().ExecutionActorClass && GetActiveSettings().bRequiresConfirmedTargetData)
	{
		FNF_SkillPreviewData Preview;
		if (!Data || Data->Kind != ENF_SkillTargetKind::GroundPoint || !GetSkillPreviewData(GetAvatarActorFromActorInfo(), Preview)
			|| !UNF_GroundTargetingComponent::ValidateGroundTarget(GetAvatarActorFromActorInfo(), Data->Location, Preview.TargetRange, Preview.GroundSearchDepth)) { return false; }
	}
	return Data && (Data->Kind == ENF_SkillTargetKind::Direction || Data->Kind == ENF_SkillTargetKind::GroundPoint)
		&& !Data->Location.ContainsNaN() && !Data->AimDirection.ContainsNaN()
		&& FMath::IsNearlyEqual(Data->AimDirection.SizeSquared(), 1.0, 0.02);
}

bool UNFGA_ActiveSkillBase::ShouldEndOnInputRelease() const
{
	return GetActiveSettings().ExecutionActorClass && GetSkillExecutionMode() == ENF_SkillExecutionMode::Continuous && !RequiresMouseConfirmation();
}

void UNFGA_ActiveSkillBase::ReleaseSkillInput()
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	if (Info && Info->IsNetAuthority() && ShouldEndOnInputRelease() && IsActive())
	{
		EndAbility(CurrentSpecHandle, Info, CurrentActivationInfo, true, false);
	}
}

void UNFGA_ActiveSkillBase::StartAutomaticExecution()
{
	if (DeferExecutionForCastMontage(FSimpleDelegate::CreateUObject(this, &ThisClass::StartAutomaticExecution))) { return; }
	if (!IsActive()) { return; }
	StopChargeVisual(true);
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!Info || !Info->IsNetAuthority() || !IsValid(Avatar) || !GetActiveSettings().ExecutionActorClass || !CanContinueSkillExecution()
		|| !FMath::IsFinite(GetExecutionDuration()) || (GetSkillExecutionMode() == ENF_SkillExecutionMode::Timed && GetExecutionDuration() <= 0.0f)
		|| ((GetActiveSettings().bRequiresConfirmedTargetData || UsesProjectileExecution()) && !ValidateConfirmedTargetData(ConfirmedTargetData)))
	{
		EndAbility(CurrentSpecHandle, Info, CurrentActivationInfo, true, true); return;
	}
	FTransform Transform = Avatar->GetActorTransform();
	if (const FNF_SkillTargetData* Target = FNF_SkillTargetData::Get(ConfirmedTargetData))
	{
		if (Target->Kind == ENF_SkillTargetKind::GroundPoint) { Transform = FTransform(FVector(Target->AimDirection).Rotation(), Target->Location); }
	}
	ANF_SkillExecutionActor* Actor = GetWorld()->SpawnActorDeferred<ANF_SkillExecutionActor>(GetActiveSettings().ExecutionActorClass,
		Transform, Avatar, Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Actor) { EndAbility(CurrentSpecHandle, Info, CurrentActivationInfo, true, true); return; }
	Actor->InitializeExecution(Avatar, this);
	Actor->FinishSpawning(Transform);
	// 조합 검증까지 마친 뒤 Commit한다. 설치/공격 시작은 그 이후다.
	if (!IsValid(Actor) || !Actor->PrepareExecution()
		|| (GetSkillExecutionMode() == ENF_SkillExecutionMode::Instant && !Actor->CanRunIndependently())
		|| !CommitAbility(CurrentSpecHandle, Info, CurrentActivationInfo))
	{
		if (IsValid(Actor)) { Actor->Destroy(); }
		EndAbility(CurrentSpecHandle, Info, CurrentActivationInfo, true, true); return;
	}
	if (!IsActive() || GetAvatarActorFromActorInfo() != Avatar || !CanContinueSkillExecution())
	{
		Actor->Destroy();
		if (IsActive()) { EndAbility(CurrentSpecHandle, Info, CurrentActivationInfo, true, true); }
		return;
	}
	ActiveExecutionActor = Actor;
	Actor->OnExecutionEnded.AddUObject(this, &UNFGA_ActiveSkillBase::FinishAutomaticExecution);
	if (!Actor->StartExecution())
	{
		if (IsActive()) { EndAbility(CurrentSpecHandle, Info, CurrentActivationInfo, true, true); }
		return;
	}
	if (IsValid(Actor) && !Actor->IsActorBeingDestroyed())
	{
		if (auto* ASC = Cast<UNF_AbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
		{
			ASC->RegisterRemoteDetonation(CurrentSpecHandle, Actor->FindComponentByClass<UNF_DetonationComponent>());
		}
	}
	if (!IsActive()) { return; }
	if (GetSkillExecutionMode() == ENF_SkillExecutionMode::Instant)
	{
		// 설치 액터는 생성 후 자신의 수명으로 유지된다.
		Actor->OnExecutionEnded.RemoveAll(this);
		ActiveExecutionActor = nullptr;
		EndAbility(CurrentSpecHandle, Info, CurrentActivationInfo, true, false);
	}
	else if (GetSkillExecutionMode() == ENF_SkillExecutionMode::Timed)
	{
		GetWorld()->GetTimerManager().SetTimer(AutomaticEndTimer, this, &UNFGA_ActiveSkillBase::FinishAutomaticExecution, GetExecutionDuration(), false);
	}
}

void UNFGA_ActiveSkillBase::FinishAutomaticExecution()
{
	if (IsActive()) { EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), CurrentActivationInfo, true, false); }
}

bool UNFGA_ActiveSkillBase::UsesProjectileExecution() const
{
	return GetActiveSettings().ExecutionActorClass && (GetActiveSettings().ExecutionActorClass->GetDefaultObject<ANF_SkillExecutionActor>()->HasProjectileLaunch()
		|| GetActiveSettings().ExecutionActorClass->GetDefaultObject<ANF_SkillExecutionActor>()->HasGroundTravel());
}

bool UNFGA_ActiveSkillBase::PrepareConfirmedTargetData(const FGameplayAbilityTargetDataHandle& TargetData)
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	ClearConfirmedTargetData();
	if (!Info || !Info->IsNetAuthority() || !CanContinueSkillExecution()
		|| !UNFGA_ActiveSkillBase::ValidateConfirmedTargetData_Implementation(TargetData)
		|| !ValidateConfirmedTargetData(TargetData))
	{
		return false;
	}
	ConfirmedTargetData = TargetData;
	return true;
}

void UNFGA_ActiveSkillBase::ClearConfirmedTargetData()
{
	ConfirmedTargetData.Clear();
}


const UNF_ActiveSkillDataAsset* UNFGA_ActiveSkillBase::GetActiveData() const
{
	return Cast<UNF_ActiveSkillDataAsset>(GetSkillData());
}
const UNF_ActiveSkillDataAsset& UNFGA_ActiveSkillBase::GetActiveSettings() const
{
	const auto* Data = GetActiveData();
	return Data ? *Data : *GetDefault<UNF_ActiveSkillDataAsset>();
}
UNF_ActiveSkillDataAsset& UNFGA_ActiveSkillBase::GetMutableActiveDefaults()
{
	return *CastChecked<UNF_ActiveSkillDataAsset>(&GetMutableSkillDefaults());
}
void UNFGA_ActiveSkillBase::SetRuntimeExecutionDuration(float Duration)
{
	RuntimeExecutionDuration = FMath::IsFinite(Duration) && Duration >= 0.f ? Duration : -1.f;
}
bool UNFGA_ActiveSkillBase::CanContinueSkillExecution() const
{
	return GetActiveData() && Super::CanContinueSkillExecution();
}
bool UNFGA_ActiveSkillBase::IsBlockedByEMP() const
{
	const auto* ASC = GetAbilitySystemComponentFromActorInfo();
	return IsAffectedByEMP() && ASC && ASC->HasMatchingGameplayTag(NFTag_Skill::State_Debuff_EMP);
}
bool UNFGA_ActiveSkillBase::IsAffectedByEMP() const
{
	if (GetSkillType() != ENF_SkillType::Active) { return false; }
	const auto* Data = GetActiveData();
	if (!Data) { return false; }
	for (const auto& Rule : Data->StateRules)
	{
		if (Rule.StateTag.MatchesTag(NFTag_Skill::State_Debuff_EMP) && (Rule.bBlockActivation || Rule.bCancelRunning)) { return true; }
	}
	return false;
}
bool UNFGA_ActiveSkillBase::CanActivateAbility(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const auto* Data = Cast<UNF_ActiveSkillDataAsset>(ResolveSkillData(Handle, ActorInfo));
	if (!Data || !Data->HasValidSettings() || ((Data->ExecutionActorClass || Data->bExecuteAfterCastMontage || Data->bExecuteOnCastMontageNotify)
		&& NetExecutionPolicy != EGameplayAbilityNetExecutionPolicy::ServerOnly)) { return false; }
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}
void UNFGA_ActiveSkillBase::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	RestoreSkillWeapon();
	if (IsValid(ActiveActivationSound)) { ActiveActivationSound->Destroy(); }
	ActiveActivationSound = nullptr;
	CancelCastMontageWait();
	if (IsValid(ActiveCastMontageVisual)) { ActiveCastMontageVisual->Destroy(); }
	ActiveCastMontageVisual = nullptr;
	StopSkillVisual();
	StopChargeVisual();
	StopSkillCamera(false);
	CancelLocalInput(); ClearConfirmedTargetData();
	Super::OnRemoveAbility(ActorInfo, Spec);
}
