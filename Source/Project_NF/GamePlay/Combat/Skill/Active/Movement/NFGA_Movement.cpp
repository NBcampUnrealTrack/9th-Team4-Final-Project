#include "GamePlay/Combat/Skill/Active/Movement/NFGA_Movement.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillMovementCleanup.h"
#include "GamePlay/Combat/Skill/Execution/NF_DashRootMotionSource.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GAS/Tags/NFTag_Skill.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "Engine/World.h"
#include "TimerManager.h"

UNFGA_Movement::UNFGA_Movement()
{
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Movement;
	GetMutableSkillDefaults().BuildCost = 4;
	AfterimageSettings.SpawnInterval = 0.03f;
	AfterimageSettings.Lifetime = 0.25f;
	AfterimageSettings.MaxAfterimages = 8;
}

void UNFGA_Movement::SetMovementTarget(AActor* Target)
{
	const FGameplayAbilityActorInfo* Info = GetCurrentActorInfo();
	if (Info && Info->IsNetAuthority() && !IsActive()) { PendingTarget = Target; }
}

bool UNFGA_Movement::HasValidMovementSettings() const
{
	return !GetActiveSettings().ExecutionActorClass && !GetActiveSettings().bRequiresConfirmedTargetData
		&& NetExecutionPolicy == EGameplayAbilityNetExecutionPolicy::ServerOnly
		&& GetSkillType() == ENF_SkillType::Active && GetSkillExecutionMode() == ENF_SkillExecutionMode::Instant
		&& !DirectionAxis.ContainsNaN() && !DirectionAxis.IsNearlyZero()
		&& FMath::IsFinite(MovementSpeed) && MovementSpeed > 0.0f
		&& FMath::IsFinite(GetCastTime()) && GetCastTime() >= 0.0f
		&& (MovementMethod == ENF_MovementMethod::Launch ||
			(FMath::IsFinite(MovementDuration) && MovementDuration > 0.0f
				&& FMath::IsFinite(DecelerationDuration) && DecelerationDuration >= 0.f
				&& FMath::IsFinite(MovementDuration + DecelerationDuration)));
}

bool UNFGA_Movement::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Character && Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsActive()
		&& Character->GetCharacterMovement()->MovementMode != MOVE_None
		&& HasValidMovementSettings() && Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

bool UNFGA_Movement::ResolveDirection(ACharacter* Character, const AActor* Target, FVector& OutDirection) const
{
	FRotator Basis = FRotator::ZeroRotator;
	switch (DirectionSource)
	{
	case ENF_MovementDirection::Avatar: Basis = Character->GetActorRotation(); break;
	case ENF_MovementDirection::Aim:
		Basis = Character->GetBaseAimRotation(); break;
	case ENF_MovementDirection::Target:
	{
		if (!IsValid(Target) || Target == Character || Target->GetWorld() != Character->GetWorld()) { return false; }
		FVector ToTarget = Target->GetActorLocation() - Character->GetActorLocation();
		if (bHorizontalOnly) { ToTarget.Z = 0.0f; }
		if (ToTarget.IsNearlyZero()) { return false; }
		Basis = ToTarget.Rotation(); break;
	}
	default: break;
	}
	if (bHorizontalOnly) { Basis.Pitch = 0.0f; Basis.Roll = 0.0f; }
	OutDirection = Basis.RotateVector(DirectionAxis);
	if (bHorizontalOnly) { OutDirection.Z = 0.0f; }
	return !OutDirection.ContainsNaN() && OutDirection.Normalize();
}

void UNFGA_Movement::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	const AActor* Target = TriggerEventData && TriggerEventData->Target ? TriggerEventData->Target.Get() : PendingTarget.Get();
	PendingTarget.Reset();
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !Character || !HasValidMovementSettings()
		|| !CanContinueSkillExecution() || !ResolveDirection(Character, Target, ActiveDirection))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true); return;
	}
	MovingCharacter = Character;
	if (MovementMethod == ENF_MovementMethod::Launch && bPrepareLaunch && !PrepareLaunch())
	{
		if (IsActive()) { EndAbility(Handle, ActorInfo, ActivationInfo, true, true); }
		return;
	}
	StartChargeVisual();
	if (GetCastTime() > 0.0f) { GetWorld()->GetTimerManager().SetTimer(MovementCastTimer, this, &ThisClass::StartMovement, GetCastTime(), false); }
	else { StartMovement(); }
}

bool UNFGA_Movement::PrepareLaunch()
{
	ACharacter* Character = MovingCharacter.Get();
	auto* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	auto* ASC = Character ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character) : nullptr;
	if (!ASC) { ASC = GetAbilitySystemComponentFromActorInfo(); }
	if (!Movement || !ASC || Movement->Velocity.ContainsNaN()) { return false; }
	SavedLaunchHorizontalVelocity = FVector(Movement->Velocity.X, Movement->Velocity.Y, 0.f);
	bLaunchPrepared = true;
	// Preserve gravity/jump/fall velocity. Input blocking is implemented separately by the player.
	Movement->ClearAccumulatedForces();
	Movement->Velocity.X = 0.f;
	Movement->Velocity.Y = 0.f;
	Movement->UpdateComponentVelocity();
	MovementBlockASC = ASC;
	bOwnsMovementBlockTag = true;
	ASC->AddLooseGameplayTag(NFTag_Skill::State_Skill_BlockMovement, 1, EGameplayTagReplicationState::CountToOwner);
	// Adding a tag can synchronously cancel an ability through other registered listeners.
	return IsActive();
}

void UNFGA_Movement::ReleaseLaunchPreparation()
{
	auto* ASC = MovementBlockASC.Get();
	const bool bRemoveTag = bOwnsMovementBlockTag;
	bOwnsMovementBlockTag = false;
	MovementBlockASC.Reset();
	bLaunchPrepared = false;
	SavedLaunchHorizontalVelocity = FVector::ZeroVector;
	if (bRemoveTag && ASC)
	{
		ASC->RemoveLooseGameplayTag(NFTag_Skill::State_Skill_BlockMovement, 1, EGameplayTagReplicationState::CountToOwner);
	}
}

void UNFGA_Movement::StartMovement()
{
	if (DeferExecutionForCastMontage(FSimpleDelegate::CreateUObject(this, &ThisClass::StartMovement))) { return; }
	ACharacter* Character = MovingCharacter.Get();
	if (!IsActive() || !IsValid(Character) || Character != GetAvatarActorFromActorInfo()
		|| !Character->GetCharacterMovement()->IsActive() || Character->GetCharacterMovement()->MovementMode == MOVE_None || !CanContinueSkillExecution()
		|| !CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
	{
		if (IsActive()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); }
		return;
	}
	if (!IsActive()) { return; }
	if (MovementMethod == ENF_MovementMethod::Launch)
	{
		const bool bRestoreHorizontal = bLaunchPrepared;
		const FVector LaunchVelocity = ActiveDirection * MovementSpeed
			+ (bRestoreHorizontal ? SavedLaunchHorizontalVelocity : FVector::ZeroVector);
		ReleaseLaunchPreparation();
		if (!IsActive()) { return; }
		if (!IsValid(Character) || !CanContinueSkillExecution())
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return;
		}
		Character->LaunchCharacter(LaunchVelocity, bRestoreHorizontal || bOverrideLaunchXY, bOverrideLaunchZ);
		FinishMovement(); return;
	}
	// Record the departure location before applying any dash impulse.
	if (AfterimageSettings.IsValid())
	{
		FActorSpawnParameters Params;
		Params.Owner = Character;
		AfterimageEffect = GetWorld()->SpawnActor<ANF_AccelerationAfterimage>(Params);
		if (IsValid(AfterimageEffect))
		{
			AfterimageEffect->Initialize(Character, AfterimageSettings);
		}
	}
	auto* Movement = Character->GetCharacterMovement();
	const bool bUseDeceleration = bHorizontalOnly && DecelerationDuration > 0.f;
	float TotalDuration = MovementDuration;
	bDashStarted = true;
	if (bUseDeceleration)
	{
		// CharacterMovement handles collision and network correction; do not write actor locations
		// or change the character's shared friction/braking settings.
		auto Motion = MakeShared<FNF_DashRootMotionSource>();
		DashMotionName = FName(*FString::Printf(TEXT("NF_Dash_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
		Motion->InstanceName = DashMotionName;
		Motion->Priority = 500;
		Motion->AccumulateMode = ERootMotionAccumulateMode::Override;
		Motion->Force = FVector(Movement->Velocity.X, Movement->Velocity.Y, 0.f) + ActiveDirection * MovementSpeed;
		const float NormalSpeed = FMath::Max(0.f, Movement->GetMaxSpeed());
		Motion->EndVelocity = Motion->Force.GetClampedToMaxSize(NormalSpeed);
		Motion->HoldDuration = MovementDuration;
		Motion->Duration = TotalDuration = MovementDuration + DecelerationDuration;
		Motion->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::MaintainLastRootMotionVelocity;
		if (Movement->ApplyRootMotionSource(Motion) == MAX_uint16)
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return;
		}
	}
	else
	{
		// Legacy impulse path: friction and existing velocity determine travel distance.
		Movement->AddImpulse(ActiveDirection * MovementSpeed, true);
	}
	if (bStopOnBlockingHit) { Character->OnActorHit.AddUniqueDynamic(this, &ThisClass::HandleBlockingHit); }
	GetWorld()->GetTimerManager().SetTimer(MovementEndTimer, this, &ThisClass::FinishMovement, TotalDuration, false);
}

void UNFGA_Movement::HandleBlockingHit(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit)
{
	// Floor contacts must not end a horizontal dash.
	if (IsActive() && Hit.bBlockingHit && FVector::DotProduct(ActiveDirection, Hit.ImpactNormal) < -0.1f) { FinishMovement(); }
}

void UNFGA_Movement::FinishMovement()
{
	if (IsActive()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false); }
}

void UNFGA_Movement::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	RemoveDashRootMotion();
	ReleaseLaunchPreparation();
	Super::OnRemoveAbility(ActorInfo, Spec);
}

void UNFGA_Movement::RemoveDashRootMotion()
{
	if (ACharacter* Character = MovingCharacter.Get(); Character && !DashMotionName.IsNone())
	{
		Character->GetCharacterMovement()->RemoveRootMotionSource(DashMotionName);
	}
	DashMotionName = NAME_None;
}

void UNFGA_Movement::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (!IsEndAbilityValid(Handle, ActorInfo)) { return; }
	if (ScopeLockCount > 0) { Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled); return; }
	RemoveDashRootMotion();
	// Canceling a preparation removes only our tag count; it never restores the saved momentum.
	ReleaseLaunchPreparation();
	// Stop producing new snapshots, but let the existing ones finish fading out.
	if (IsValid(AfterimageEffect)) { AfterimageEffect->StopAfterimages(); }
	AfterimageEffect = nullptr;
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(MovementCastTimer);
		GetWorld()->GetTimerManager().ClearTimer(MovementEndTimer);
	}
	if (ACharacter* Character = MovingCharacter.Get())
	{
		Character->OnActorHit.RemoveDynamic(this, &ThisClass::HandleBlockingHit);
		if (bDashStarted && (bStopVelocityOnEnd || (bWasCancelled && IsBlockedByEMP())))
		{
			// Explicit hard-stop also clears an impulse queued before the first movement tick.
			Character->GetCharacterMovement()->ClearAccumulatedForces();
			Character->GetCharacterMovement()->StopMovementImmediately();
		}
		else if (bDashStarted)
		{
			// Dash impulses must not survive the skill through repeated airborne jumps.
			auto* Movement = Character->GetCharacterMovement();
			if (Movement)
			{
				Movement->ClearAccumulatedForces();
				NFClampSkillHorizontalVelocity(Movement, Movement->GetMaxSpeed());
			}
		}
	}
	bDashStarted = false;
	MovingCharacter.Reset(); ActiveDirection = FVector::ZeroVector;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
