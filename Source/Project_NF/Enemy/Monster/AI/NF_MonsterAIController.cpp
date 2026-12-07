#include "NF_MonsterAIController.h"

#include "AIHelpers.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Monster.h"
#include "AISystem.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Enemy/Monster/GAS/Attribute/NF_MonsterAttributeSet.h"
#include "Common/GAS/Tags/NFTag_Consumable.h"
#include "GameplayEffect.h"
#include "NavigationSystem.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Navigation/PathFollowingComponent.h"
#include "TimerManager.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "Enemy/Monster/AI/BehaviorTree/Tasks/BTTask_NF_MonsterReserveCombatSlot.h"

namespace
{
	constexpr float ChaseSampleInterval = 0.25f;
	constexpr float ChaseProgressDistance = 20.0f;
	constexpr float ChaseStuckTime = 2.0f;
	constexpr float ReturnAcceptanceRadius = 60.0f;
	constexpr float ReturnTimeout = 8.0f;
	constexpr float ReturnHealFraction = 0.05f;
}

ANF_MonsterAIController::ANF_MonsterAIController()
{
	MonsterPerceptionComponent =
		CreateDefaultSubobject<UAIPerceptionComponent>(
			TEXT("MonsterPerceptionComponent"));
	
	SetPerceptionComponent(*MonsterPerceptionComponent);

	SightConfig =
		CreateDefaultSubobject<UAISenseConfig_Sight>(
			TEXT("SightConfig"));

	SightConfig->SightRadius = 1200.0f;
	SightConfig->LoseSightRadius = 1500.0f;
	SightConfig->PeripheralVisionAngleDegrees = 70.0f;
	SightConfig->SetMaxAge(3.0f);

	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;

	MonsterPerceptionComponent->ConfigureSense(*SightConfig);

	MonsterPerceptionComponent->SetDominantSense(
		SightConfig->GetSenseImplementation());
	
	MonsterPerceptionComponent->OnTargetPerceptionUpdated.AddDynamic(
	this,
	&ANF_MonsterAIController::HandleTargetPerceptionUpdated);
}

void ANF_MonsterAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (!MonsterBehaviorTree)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Monster AI: Behavior Tree가 지정되지 않았습니다."));

		return;
	}

	const bool bBehaviorTreeStarted =
		RunBehaviorTree(MonsterBehaviorTree);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("Monster AI: Behavior Tree 시작 결과 = %s"),
		bBehaviorTreeStarted ? TEXT("True") : TEXT("False"));

	if (ANF_Monster* Monster = Cast<ANF_Monster>(InPawn))
	{
		SetGuardFocusActor(Monster->GetGuardFocusActor());
		if (HasAuthority() && bBehaviorTreeStarted)
		{
			GetWorldTimerManager().SetTimer(ChaseRecoveryTimer, this,
				&ThisClass::UpdateChaseRecovery, ChaseSampleInterval, true);
		}
	}
}

void ANF_MonsterAIController::SetPendingPatrolDestination(const FVector& Destination)
{
	PendingPatrolDestination = Destination;
}

FPathFollowingRequestResult ANF_MonsterAIController::MoveTo(
	const FAIMoveRequest& MoveRequest, FNavPathSharedPtr* OutPath)
{
	const bool bPatrolRequest = PendingPatrolDestination.IsSet()
		&& !MoveRequest.IsMoveToActorRequest()
		&& MoveRequest.GetGoalLocation().Equals(PendingPatrolDestination.GetValue(), 1.0f);
	PendingPatrolDestination.Reset();

	if (bReturningHome) { return FPathFollowingRequestResult(); }

	if (const ANF_Monster* Monster = Cast<ANF_Monster>(GetPawn()))
	{
		const UAbilitySystemComponent* AbilitySystem = Monster->GetAbilitySystemComponent();
		if (AbilitySystem && AbilitySystem->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Attacking))
		{
			return FPathFollowingRequestResult();
		}
	}

	const FPathFollowingRequestResult Result = Super::MoveTo(MoveRequest, OutPath);
	const UBlackboardComponent* BlackboardComponent = GetBlackboardComponent();
	AActor* Target = GetCurrentTargetActor();
	if (bRecoverFromStuckChase && !bPatrolRequest && IsValid(Target) && BlackboardComponent
		&& BlackboardComponent->GetValueAsBool(HasLineOfSightKeyName))
	{
		const bool bChasingTarget = MoveRequest.GetGoalActor() == Target;
		const bool bMovingToCombatSlot = !MoveRequest.IsMoveToActorRequest()
			&& BlackboardComponent->IsVectorValueSet(CombatSlotLocationKeyName)
			&& MoveRequest.GetGoalLocation().Equals(BlackboardComponent->GetValueAsVector(CombatSlotLocationKeyName), 1.0f);
		if (bChasingTarget || bMovingToCombatSlot)
		{
			if (RecoveryTarget.Get() != Target)
			{
				RecoveryTarget = Target;
				ChaseSampleTime = 0.0f;
				bChaseBlocked = false;
				bRetriedChase = false;
			}
			if (Result.Code == EPathFollowingRequestResult::RequestSuccessful)
			{
				ChaseMoveId = Result.MoveId;
			}
			else if (Result.Code == EPathFollowingRequestResult::Failed && bRetriedChase)
			{
				bChaseBlocked = true;
			}
		}
	}
	if (HasAuthority() && bPatrolRequest && Result.Code == EPathFollowingRequestResult::RequestSuccessful)
	{
		if (const APawn* Monster = GetPawn())
		{
			PatrolMoveId = Result.MoveId;
			LastPatrolYaw = Monster->GetActorRotation().Yaw;
			if (!GetWorldTimerManager().TimerExists(PatrolSightTimer))
			{
				GetWorldTimerManager().SetTimer(PatrolSightTimer, this,
					&ThisClass::UpdatePatrolSight, 0.05f, true);
			}
		}
	}
	return Result;
}

void ANF_MonsterAIController::OnUnPossess()
{
	if (bReturningHome)
	{
		if (ANF_Monster* Monster = Cast<ANF_Monster>(GetPawn()))
		{
			Monster->SetReturnMovementSpeedMultiplier(1.0f);
		}
	}
	DamageAggroLastHitTimes.Reset();
	PersistentAggroTarget.Reset();
	SuppressedSightTargets.Reset();
	UnavailableSightTargets.Reset();
	GetWorldTimerManager().ClearTimer(ChaseRecoveryTimer);
	ChaseMoveId = FAIRequestID::InvalidRequest;
	ReturnMoveId = FAIRequestID::InvalidRequest;
	RecoveryTarget.Reset();
	ChaseSampleTime = 0.0f;
	bChaseBlocked = false;
	bRetriedChase = false;
	bReturningHome = false;
	PendingPatrolDestination.Reset();
	PatrolMoveId = FAIRequestID::InvalidRequest;
	PatrolSightTarget.Reset();
	GetWorldTimerManager().ClearTimer(PatrolSightTimer);
	Super::OnUnPossess();
}

void ANF_MonsterAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	if (RequestID == ChaseMoveId && Result.Code == EPathFollowingResult::Blocked)
	{
		bChaseBlocked = true;
	}
	Super::OnMoveCompleted(RequestID, Result);
}

void ANF_MonsterAIController::UpdateChaseRecovery()
{
	ANF_Monster* Monster = Cast<ANF_Monster>(GetPawn());
	UPathFollowingComponent* PathFollowing = GetPathFollowingComponent();
	if (!IsValid(Monster) || Monster->IsDead() || !PathFollowing) { return; }

	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Location = Monster->GetActorLocation();
	if (!bReturningHome)
	{
		UpdateTargetAvailability(*Monster);
	}

	if (bReturningHome)
	{
		if (ReturnMoveId == FAIRequestID::InvalidRequest)
		{
			if (Monster->GetCharacterMovement()->IsFalling() && Now < ReturnDeadline)
			{
				return;
			}

			FAIMoveRequest ReturnRequest(Monster->GetHomeLocation());
			ReturnRequest.SetAcceptanceRadius(ReturnAcceptanceRadius);
			ReturnRequest.SetAllowPartialPath(false);
			const FPathFollowingRequestResult Result = Super::MoveTo(ReturnRequest);
			if (Result.Code == EPathFollowingRequestResult::RequestSuccessful)
			{
				ReturnMoveId = Result.MoveId;
				ReturnSampleLocation = Location;
			}
			else
			{
				FinishReturnHome(Result.Code != EPathFollowingRequestResult::AlreadyAtGoal);
			}
			return;
		}

		const bool bReturnMoveActive = PathFollowing->GetCurrentRequestId() == ReturnMoveId
			&& PathFollowing->GetStatus() != EPathFollowingStatus::Idle;
		if (!bReturnMoveActive || Now >= ReturnDeadline)
		{
			const bool bOutsideHome = FVector::DistSquared(Location, Monster->GetHomeLocation())
				> FMath::Square(ReturnAcceptanceRadius);
			FinishReturnHome(bOutsideHome);
		}
		else if (PathFollowing->GetStatus() == EPathFollowingStatus::Moving
			&& FVector::DistSquared2D(Location, ReturnSampleLocation) >= FMath::Square(2.0f))
		{
			ApplyReturnHeal(*Monster);
		}
		ReturnSampleLocation = Location;
		return;
	}

	if (!bRecoverFromStuckChase) { return; }

	AActor* Target = GetCurrentTargetActor();
	if (!IsValid(Target) || RecoveryTarget.Get() != Target)
	{
		bRetriedChase = false;
		bChaseBlocked = false;
		ChaseSampleTime = 0.0f;
		RecoveryTarget = Target;
	}

	const UAbilitySystemComponent* ASC = Monster->GetAbilitySystemComponent();
	if (!IsValid(Target) || !ASC || !Monster->GetCharacterMovement()->IsMovingOnGround()
		|| ASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Attacking)
		|| ASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Stunned)
		|| ASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_HitReact))
	{
		ChaseSampleTime = 0.0f;
		bChaseBlocked = false;
		return;
	}

	if (!bChaseBlocked)
	{
		if (ChaseMoveId == FAIRequestID::InvalidRequest
			|| PathFollowing->GetCurrentRequestId() != ChaseMoveId
			|| PathFollowing->GetStatus() != EPathFollowingStatus::Moving)
		{
			ChaseSampleTime = 0.0f;
			return;
		}

		if (ChaseSampleTime <= 0.0f
			|| FVector::DistSquared2D(Location, ChaseSampleLocation) >= FMath::Square(ChaseProgressDistance))
		{
			if (ChaseSampleTime > 0.0f)
			{
				bRetriedChase = false;
			}
			ChaseSampleLocation = Location;
			ChaseSampleTime = Now;
			return;
		}
		if (Now - ChaseSampleTime < ChaseStuckTime) { return; }
	}

	bChaseBlocked = false;
	ChaseSampleTime = 0.0f;
	if (bRetriedChase)
	{
		BeginReturnHome();
		return;
	}

	bRetriedChase = true;
	ChaseMoveId = FAIRequestID::InvalidRequest;
	UBTTask_NF_MonsterReserveCombatSlot::ReleaseReservation(Monster);
	if (UBlackboardComponent* BlackboardComponent = GetBlackboardComponent())
	{
		BlackboardComponent->ClearValue(CombatSlotLocationKeyName);
		BlackboardComponent->ClearValue(CombatSlotAnchorLocationKeyName);
	}
	StopMovement();
}

void ANF_MonsterAIController::BeginReturnHome(bool bDamageAggroExpired)
{
	bReturningHome = true;
	ReturnDeadline = GetWorld()->GetTimeSeconds() + ReturnTimeout;
	ReturnMoveId = FAIRequestID::InvalidRequest;
	ChaseMoveId = FAIRequestID::InvalidRequest;
	if (UBrainComponent* Brain = GetBrainComponent())
	{
		Brain->StopLogic(TEXT("Monster returning home"));
	}
	StopMovement();
	ClearCurrentTargetActor(true);
	ClearFocus(EAIFocusPriority::Gameplay);

	if (bDamageAggroExpired)
	{
		if (ANF_Monster* Monster = Cast<ANF_Monster>(GetPawn()))
		{
			Monster->SetReturnMovementSpeedMultiplier(ReturnMoveSpeedMultiplier);
			ApplyReturnHeal(*Monster);
		}
	}
}

void ANF_MonsterAIController::FinishReturnHome(bool bTryTeleport)
{
	ANF_Monster* Monster = Cast<ANF_Monster>(GetPawn());
	if (!IsValid(Monster) || Monster->IsDead()) { return; }

	StopMovement();
	if (bTryTeleport)
	{
		UNavigationSystemV1* Navigation = UNavigationSystemV1::GetCurrent(GetWorld());
		FNavLocation HomeOnNavMesh;
		if (Navigation && Navigation->ProjectPointToNavigation(Monster->GetHomeLocation(),
			HomeOnNavMesh, FVector(100.0f, 100.0f, 250.0f), &Monster->GetNavAgentPropertiesRef()))
		{
			const float CapsuleHalfHeight = Monster->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Monster->TeleportTo(HomeOnNavMesh.Location + FVector(0.0f, 0.0f, CapsuleHalfHeight),
				Monster->GetActorRotation(), false, false);
		}
	}

	Monster->SetReturnMovementSpeedMultiplier(1.0f);
	bReturningHome = false;
	bRetriedChase = false;
	ReturnMoveId = FAIRequestID::InvalidRequest;
	RecoveryTarget.Reset();
	SetGuardFocusActor(Monster->GetGuardFocusActor());
	if (UBrainComponent* Brain = GetBrainComponent())
	{
		Brain->RestartLogic();
	}
	UpdateDamageAggro(false);
}

void ANF_MonsterAIController::ApplyReturnHeal(ANF_Monster& Monster) const
{
	UAbilitySystemComponent* ASC = Monster.GetAbilitySystemComponent();
	if (!ASC) { return; }

	const UNF_MonsterAttributeSet* Attributes = ASC->GetSet<UNF_MonsterAttributeSet>();
	if (!Attributes || Attributes->GetHealth() <= 0.0f) { return; }

	const float Heal = FMath::Min(Attributes->GetMaxHealth() * ReturnHealFraction,
		Attributes->GetMaxHealth() - Attributes->GetHealth());
	if (Heal <= 0.0f) { return; }

	if (!ReturnHealEffect)
	{
		ASC->ApplyModToAttribute(UNF_MonsterAttributeSet::GetHealthAttribute(), EGameplayModOp::Additive, Heal);
		return;
	}

	FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(ReturnHealEffect, 1.0f, ASC->MakeEffectContext());
	if (!Spec.IsValid()) { return; }

	Spec.Data->SetSetByCallerMagnitude(NFTag_Consumable::Data_Consumable_HealthRestore, Heal);
	ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
}

bool ANF_MonsterAIController::CanSeePatrolTarget(const APawn& Monster, const AActor& Target,
	const FVector& EyesLocation, const FVector& SightDirection, float SightRadius) const
{
	if (!IsValidPlayerTarget(&Target)
		|| !FAISenseAffiliationFilter::ShouldSenseTeam(this, Target,
			SightConfig->DetectionByAffiliation.GetAsFlags()))
	{
		return false;
	}

	const FVector TargetLocation = Target.GetActorLocation();
	const float SightAngleCos = FMath::Cos(FMath::DegreesToRadians(
		FMath::Clamp(SightConfig->PeripheralVisionAngleDegrees, 0.0f, 180.0f)));
	if (!FAISystem::CheckIsTargetInSightCone(EyesLocation, SightDirection, SightAngleCos,
		SightConfig->PointOfViewBackwardOffset, FMath::Square(SightConfig->NearClippingRadius),
		FMath::Square(SightRadius), TargetLocation))
	{
		return false;
	}

	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MonsterPatrolSight), true, &Monster);
	FHitResult Hit;
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, EyesLocation, TargetLocation,
		GET_AI_CONFIG_VAR(DefaultSightCollisionChannel), QueryParams);
	const AActor* HitActor = Hit.GetActor();
	return !bBlocked || HitActor == &Target || (HitActor && HitActor->IsOwnedBy(&Target));
}

void ANF_MonsterAIController::UpdatePatrolSight()
{
	const ANF_Monster* Monster = Cast<ANF_Monster>(GetPawn());
	if (!HasAuthority() || !IsValid(Monster) || Monster->IsDead() || !SightConfig)
	{
		PatrolMoveId = FAIRequestID::InvalidRequest;
		PatrolSightTarget.Reset();
		GetWorldTimerManager().ClearTimer(PatrolSightTimer);
		return;
	}

	const UPathFollowingComponent* PathFollowing = GetPathFollowingComponent();
	if (!PathFollowing || PathFollowing->GetStatus() == EPathFollowingStatus::Idle
		|| PathFollowing->GetCurrentRequestId() != PatrolMoveId)
	{
		PatrolMoveId = FAIRequestID::InvalidRequest;
	}

	FVector EyesLocation;
	FRotator EyesRotation;
	Monster->GetActorEyesViewPoint(EyesLocation, EyesRotation);
	const FVector SightDirection = EyesRotation.Vector();
	if (AActor* Target = PatrolSightTarget.Get())
	{
		// 순찰 이동이 중단된 뒤에도 기본 Sight가 인계받을 때까지 확인
		if (GetCurrentTargetActor() == Target && !HasPersistentDamageAggro())
		{
			if (CanSeePatrolTarget(*Monster, *Target, EyesLocation, SightDirection, SightConfig->LoseSightRadius))
			{
				if (UBlackboardComponent* BlackboardComponent = GetBlackboardComponent())
				{
					BlackboardComponent->SetValueAsVector(LastKnownLocationKeyName, Target->GetActorLocation());
				}
				return;
			}

			PatrolSightTarget.Reset();
			HandleSightLost(Target);
		}
		PatrolSightTarget.Reset();
	}

	if (!PatrolMoveId.IsValid())
	{
		GetWorldTimerManager().ClearTimer(PatrolSightTimer);
		return;
	}
	if (GetCurrentTargetActor() || Monster->RequiresDamageToAggro())
	{
		return;
	}

	const float BodyYaw = Monster->GetActorRotation().Yaw;
	const float YawDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(LastPatrolYaw, BodyYaw));
	LastPatrolYaw = BodyYaw;
	if (YawDelta < 0.5f) { return; }

	AActor* BestTarget = nullptr;
	double BestDistanceSquared = TNumericLimits<double>::Max();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		if (!IsValid(PlayerController)) { continue; }
		APawn* PlayerPawn = PlayerController->GetPawn();
		if (!IsValidPlayerTarget(PlayerPawn) || SuppressedSightTargets.Contains(PlayerPawn)) { continue; }

		const double DistanceSquared = FVector::DistSquared(EyesLocation, PlayerPawn->GetActorLocation());
		if (DistanceSquared < BestDistanceSquared
			&& CanSeePatrolTarget(*Monster, *PlayerPawn, EyesLocation, SightDirection, SightConfig->SightRadius))
		{
			BestTarget = PlayerPawn;
			BestDistanceSquared = DistanceSquared;
		}
	}

	if (IsValid(BestTarget))
	{
		PatrolSightTarget = BestTarget;
		HandleSightGained(BestTarget);
		if (GetCurrentTargetActor() == BestTarget)
		{
			UE_LOG(LogTemp, Log, TEXT("Monster patrol sight acquired: %s -> %s"),
				*GetNameSafe(Monster), *GetNameSafe(BestTarget));
		}
		else
		{
			PatrolSightTarget.Reset();
		}
	}
}

void ANF_MonsterAIController::HandleTargetPerceptionUpdated(
	AActor* UpdatedActor,
	FAIStimulus Stimulus)
{
	if (!IsValid(UpdatedActor)) { return; }
	const bool bSightStimulus = SightConfig && Stimulus.Type == SightConfig->GetSenseID();

	if (Stimulus.WasSuccessfullySensed())
	{
		if (!IsValidPlayerTarget(UpdatedActor))
		{
			const APawn* PlayerPawn = Cast<APawn>(UpdatedActor);
			if (bSightStimulus && PlayerPawn && PlayerPawn->IsPlayerControlled())
			{
				UnavailableSightTargets.Add(UpdatedActor);
			}
			return;
		}
		UnavailableSightTargets.Remove(UpdatedActor);
		if (bSightStimulus && PatrolSightTarget.Get() == UpdatedActor)
		{
			PatrolSightTarget.Reset();
		}
		HandleSightGained(UpdatedActor);
		return;
	}

	if (bSightStimulus)
	{
		UnavailableSightTargets.Remove(UpdatedActor);
		SuppressedSightTargets.Remove(UpdatedActor);
	}
	HandleSightLost(UpdatedActor);
}

void ANF_MonsterAIController::HandleSightGained(AActor* TargetActor)
{
	if (bReturningHome) { return; }
	const ANF_Monster* Monster = Cast<ANF_Monster>(GetPawn());
	UBlackboardComponent* BlackboardComponent = GetBlackboardComponent();
	if (!IsValid(Monster) || Monster->IsDead() || !IsValidPlayerTarget(TargetActor)
		|| !BlackboardComponent || (Monster->RequiresDamageToAggro() && !HasPersistentDamageAggro()))
	{
		return;
	}

	ConsiderTargetActor(TargetActor);
	if (GetCurrentTargetActor() != TargetActor) { return; }

	SetFocus(TargetActor, EAIFocusPriority::Gameplay);
	BlackboardComponent->SetValueAsVector(LastKnownLocationKeyName, TargetActor->GetActorLocation());
	BlackboardComponent->SetValueAsBool(HasLineOfSightKeyName, true);
	UE_LOG(LogTemp, Warning, TEXT("Monster sight gained: %s -> %s / LastKnownLocation: %s"),
		*GetNameSafe(Monster), *GetNameSafe(TargetActor), *TargetActor->GetActorLocation().ToString());
}


void ANF_MonsterAIController::HandleSightLost(AActor* UpdatedActor)
{
	const ANF_Monster* Monster = Cast<ANF_Monster>(GetPawn());
	UBlackboardComponent* BlackboardComponent = GetBlackboardComponent();
	if (!IsValid(Monster) || Monster->IsDead() || !BlackboardComponent
		|| !IsValid(UpdatedActor) || GetCurrentTargetActor() != UpdatedActor)
	{
		return;
	}

	if (HasPersistentDamageAggro())
	{
		BlackboardComponent->SetValueAsVector(
			LastKnownLocationKeyName,
			UpdatedActor->GetActorLocation());
		BlackboardComponent->SetValueAsBool(HasLineOfSightKeyName, true);
		SetFocus(UpdatedActor, EAIFocusPriority::Gameplay);
		return;
	}
	
	AActor* ReplacementTarget =
	FindClosestPerceivedPlayer(UpdatedActor);

	if (IsValid(ReplacementTarget))
	{
		SetCurrentTargetActor(ReplacementTarget);

		BlackboardComponent->SetValueAsVector(
			LastKnownLocationKeyName,
			ReplacementTarget->GetActorLocation());

		BlackboardComponent->SetValueAsBool(
			HasLineOfSightKeyName,
			true);

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Monster target replaced: %s -> %s"),
			*GetNameSafe(UpdatedActor),
			*GetNameSafe(ReplacementTarget));

		return;
	}

	BlackboardComponent->SetValueAsBool(
		HasLineOfSightKeyName,
		false);

	ClearFocus(EAIFocusPriority::Gameplay);

	UE_LOG(
	LogTemp,
	Warning,
	TEXT("Monster sight lost: %s / LastKnownLocation: %s"),
	*GetNameSafe(UpdatedActor),
	*BlackboardComponent->GetValueAsVector(
		LastKnownLocationKeyName).ToString());
}

bool ANF_MonsterAIController::IsValidPlayerTarget(
	const AActor* TargetActor)
{
	const APawn* TargetPawn = Cast<APawn>(TargetActor);
	if (!IsValid(TargetPawn) || !TargetPawn->IsPlayerControlled()) { return false; }
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetPawn);
	return IsValid(ASC)
		&& !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed)
		&& !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
}

// 타깃 교체 조건 함수
bool ANF_MonsterAIController::ShouldSwitchTarget(
	AActor* CandidateActor) const
{
	if (!IsValidPlayerTarget(CandidateActor) || SuppressedSightTargets.Contains(CandidateActor))
	{
		return false;
	}

	AActor* CurrentTargetActor = GetCurrentTargetActor();

	// 현재 타깃이 없거나 유효하지 않다면 즉시 새 타깃 선택
	if (!IsValidPlayerTarget(CurrentTargetActor))
	{
		return true;
	}

	if (HasPersistentDamageAggro())
	{
		return false;
	}

	// 현재 타깃과 후보가 같으면 변경할 필요 x
	if (CurrentTargetActor == CandidateActor)
	{
		return false;
	}

	const UBlackboardComponent* BlackboardComponent =
		GetBlackboardComponent();

	const bool bCurrentTargetHasLineOfSight =
		BlackboardComponent
		&& BlackboardComponent->GetValueAsBool(
			HasLineOfSightKeyName);

	// 현재 타깃을 이미 놓쳤다면, 보이는 새 플레이어로 즉시 교체
	if (!bCurrentTargetHasLineOfSight)
	{
		return true;
	}

	const UWorld* World = GetWorld();

	// 타깃 잠금 시간 동안에는 새 후보가 보여도 현재 타깃 유지
	if (World
		&& World->GetTimeSeconds() < TargetLockEndTime)
	{
		return false;
	}

	APawn* MonsterPawn = GetPawn();

	if (!IsValid(MonsterPawn))
	{
		return false;
	}

	const float CurrentTargetDistance =
		FVector::Dist2D(
			MonsterPawn->GetActorLocation(),
			CurrentTargetActor->GetActorLocation());

	const float CandidateDistance =
		FVector::Dist2D(
			MonsterPawn->GetActorLocation(),
			CandidateActor->GetActorLocation());

	// 새 후보가 충분히 더 가까울 때만 타깃 바꿈
	return CandidateDistance
		+ TargetSwitchDistanceMargin
		< CurrentTargetDistance;
}

void ANF_MonsterAIController::ConsiderTargetActor(
	AActor* CandidateActor)
{
	if (!ShouldSwitchTarget(CandidateActor)) { return; }

	SetCurrentTargetActor(CandidateActor);
}

void ANF_MonsterAIController::ApplyDamageAggro(AActor* DamageSource)
{
	if (!HasAuthority() || !GetBlackboardComponent() || !IsValidPlayerTarget(DamageSource))
	{
		return;
	}

	DamageAggroLastHitTimes.Add(DamageSource, GetWorld()->GetTimeSeconds());
	SuppressedSightTargets.Remove(DamageSource);
	if (!bReturningHome)
	{
		UpdateDamageAggro();
	}
}

bool ANF_MonsterAIController::TryInheritDamageAggro(const ANF_MonsterAIController& Source)
{
	if (!HasAuthority() || bReturningHome || Source.bReturningHome
		|| !GetBlackboardComponent() || HasPersistentDamageAggro())
	{
		return false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const float SharedDuration = FMath::Min(DamageAggroReleaseDelay, Source.DamageAggroReleaseDelay);
	for (const auto& Entry : Source.DamageAggroLastHitTimes)
	{
		if (IsValidPlayerTarget(Entry.Key.Get()) && Now - Entry.Value < SharedDuration)
		{
			DamageAggroLastHitTimes.Add(Entry.Key, Entry.Value);
		}
	}
	if (DamageAggroLastHitTimes.IsEmpty()) { return false; }

	PersistentAggroTarget = Source.PersistentAggroTarget;
	UpdateDamageAggro();
	return HasPersistentDamageAggro();
}

void ANF_MonsterAIController::SetDamageAggroTarget(AActor* TargetActor)
{
	UBlackboardComponent* BlackboardComponent = GetBlackboardComponent();
	if (!BlackboardComponent) { return; }

	PersistentAggroTarget = TargetActor;
	SetCurrentTargetActor(TargetActor);
	BlackboardComponent->SetValueAsVector(LastKnownLocationKeyName, TargetActor->GetActorLocation());
	BlackboardComponent->SetValueAsBool(HasLineOfSightKeyName, true);
	SetFocus(TargetActor, EAIFocusPriority::Gameplay);
}

void ANF_MonsterAIController::SetGuardFocusActor(AActor* InGuardFocusActor)
{
	UBlackboardComponent* BlackboardComponent = GetBlackboardComponent();
	if (!BlackboardComponent) { return; }

	BlackboardComponent->SetValueAsObject(
		GuardFocusActorKeyName,
		InGuardFocusActor);

	if (!GetCurrentTargetActor() && IsValid(InGuardFocusActor))
	{
		SetFocus(InGuardFocusActor, EAIFocusPriority::Gameplay);
	}
}

AActor* ANF_MonsterAIController::GetGuardFocusActor() const
{
	const UBlackboardComponent* BlackboardComponent = GetBlackboardComponent();
	if (!BlackboardComponent) { return nullptr; }

	return Cast<AActor>(
		BlackboardComponent->GetValueAsObject(GuardFocusActorKeyName));
}

AActor* ANF_MonsterAIController::FindClosestPerceivedPlayer(
	AActor* ExcludedActor) const
{
	if (!MonsterPerceptionComponent || !SightConfig)
	{
		return nullptr;
	}

	TArray<AActor*> PerceivedActors;

	MonsterPerceptionComponent->GetCurrentlyPerceivedActors(
		SightConfig->GetSenseImplementation(),
		PerceivedActors);

	APawn* MonsterPawn = GetPawn();

	if (!IsValid(MonsterPawn))
	{
		return nullptr;
	}

	AActor* ClosestPlayer = nullptr;

	float ClosestDistanceSquared = TNumericLimits<float>::Max();

	for (AActor* PerceivedActor : PerceivedActors)
	{
		if (PerceivedActor == ExcludedActor
			|| !IsValidPlayerTarget(PerceivedActor)
			|| SuppressedSightTargets.Contains(PerceivedActor))
		{
			continue;
		}

		const float DistanceSquared =
			FVector::DistSquared2D(
				MonsterPawn->GetActorLocation(),
				PerceivedActor->GetActorLocation());

		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;

			ClosestPlayer = PerceivedActor;
		}
	}

	return ClosestPlayer;
}

AActor* ANF_MonsterAIController::GetCurrentTargetActor() const
{
	AActor* Target = GetTrackedTargetActor();
	if (!IsValidPlayerTarget(Target)) { return nullptr; }
	return Target;
}

AActor* ANF_MonsterAIController::GetTrackedTargetActor() const
{
	const UBlackboardComponent* BlackboardComponent = GetBlackboardComponent();

	if (!BlackboardComponent)
	{
		return nullptr;
	}

	return Cast<AActor>(
		BlackboardComponent->GetValueAsObject(TargetActorKeyName));
}

void ANF_MonsterAIController::SetCurrentTargetActor(
	AActor* NewTargetActor)
{
	if (bReturningHome) { return; }
	if (!IsValidPlayerTarget(NewTargetActor)) { return; }

	UBlackboardComponent* BlackboardComponent =
		GetBlackboardComponent();

	if (!BlackboardComponent) { return; }

	AActor* PreviousTarget = GetTrackedTargetActor();
	if (PreviousTarget != NewTargetActor)
	{
		if (PreviousTarget && !IsValidPlayerTarget(PreviousTarget))
		{
			StopTargetedCombat();
		}

		// A slot is only valid for the target and combat session that created it.
		// Do not let a new target inherit an old movement destination.
		UBTTask_NF_MonsterReserveCombatSlot::ReleaseReservation(GetPawn());

		BlackboardComponent->SetValueAsBool(
			HasLineOfSightKeyName,
			false);

		BlackboardComponent->ClearValue(
			LastKnownLocationKeyName);

		BlackboardComponent->ClearValue(
			CombatSlotLocationKeyName);

		BlackboardComponent->ClearValue(
			CombatSlotAnchorLocationKeyName);

		if (UWorld* World = GetWorld())
		{
			TargetLockEndTime =
				World->GetTimeSeconds()
				+ TargetLockDuration;
		}

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Monster target changed: %s / Lock: %.2f seconds"),
			*GetNameSafe(NewTargetActor),
			TargetLockDuration);

		BlackboardComponent->SetValueAsObject(
			TargetActorKeyName,
			NewTargetActor);

		SetFocus(NewTargetActor);
	}
}

void ANF_MonsterAIController::UpdateTargetAvailability(const ANF_Monster& Monster)
{
	AActor* Target = GetTrackedTargetActor();
	const bool bLostUnavailableTarget = Target && !IsValidPlayerTarget(Target);
	if (bLostUnavailableTarget)
	{
		const APawn* PlayerPawn = Cast<APawn>(Target);
		if (IsValid(PlayerPawn) && PlayerPawn->IsPlayerControlled() && MonsterPerceptionComponent && SightConfig
			&& MonsterPerceptionComponent->HasActiveStimulus(*Target, SightConfig->GetSenseID()))
		{
			UnavailableSightTargets.Add(Target);
		}
		DamageAggroLastHitTimes.Remove(Target);
		if (DamageAggroLastHitTimes.IsEmpty())
		{
			ClearCurrentTargetActor(true);
		}
	}

	UpdateDamageAggro(!bLostUnavailableTarget);
	
	if (bLostUnavailableTarget
		&& Monster.RequiresDamageToAggro()
		&& !GetCurrentTargetActor())
	{
		BeginReturnHome();
		return;
	}

	// 소생한 플레이어가 시야 안에 그대로 있으면 새 감지 이벤트 없이도 다시 선택한다.
	bool bPerceivedTargetBecameAvailable = false;
	for (auto It = UnavailableSightTargets.CreateIterator(); It; ++It)
	{
		AActor* Candidate = It->Get();
		if (!IsValid(Candidate) || !MonsterPerceptionComponent || !SightConfig
			|| !MonsterPerceptionComponent->HasActiveStimulus(*Candidate, SightConfig->GetSenseID()))
		{
			It.RemoveCurrent();
		}
		else if (IsValidPlayerTarget(Candidate))
		{
			bPerceivedTargetBecameAvailable = true;
			It.RemoveCurrent();
		}
	}

	if ((bLostUnavailableTarget || bPerceivedTargetBecameAvailable)
		&& !Monster.RequiresDamageToAggro() && !GetCurrentTargetActor())
	{
		HandleSightGained(FindClosestPerceivedPlayer(nullptr));
	}
}

void ANF_MonsterAIController::StopTargetedCombat()
{
	StopMovement();
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetPawn()))
	{
		FGameplayTagContainer AttackTags;
		AttackTags.AddTag(NFTag_Monster::Ability_Monster_BasicAttack);
		AttackTags.AddTag(NFTag_Monster::Ability_Monster_RangedAttack);
		AttackTags.AddTag(NFTag_Monster::Ability_Monster_LeapAttack);
		AttackTags.AddTag(NFTag_Monster::Ability_Monster_LightningRoar);
		ASC->CancelAbilities(&AttackTags);
	}
}

void ANF_MonsterAIController::UpdateDamageAggro(bool bAllowReturnHome)
{
	if (DamageAggroLastHitTimes.IsEmpty()) { return; }

	const double Now = GetWorld()->GetTimeSeconds();
	AActor* LatestAttacker = nullptr;
	double LatestHitTime = -1.0;
	for (auto It = DamageAggroLastHitTimes.CreateIterator(); It; ++It)
	{
		AActor* Attacker = It.Key().Get();
		if (!IsValidPlayerTarget(Attacker))
		{
			It.RemoveCurrent();
			continue;
		}
		if (Now - It.Value() >= DamageAggroReleaseDelay)
		{
			if (MonsterPerceptionComponent && SightConfig
				&& MonsterPerceptionComponent->HasActiveStimulus(*Attacker, SightConfig->GetSenseID()))
			{
				SuppressedSightTargets.Add(Attacker);
			}
			It.RemoveCurrent();
			continue;
		}

		if (It.Value() > LatestHitTime)
		{
			LatestHitTime = It.Value();
			LatestAttacker = Attacker;
		}
	}

	if (LatestAttacker)
	{
		AActor* Target = LatestAttacker;
		if (DamageAggroLastHitTimes.Contains(PersistentAggroTarget))
		{
			Target = PersistentAggroTarget.Get();
		}
		if (Target != PersistentAggroTarget.Get() || Target != GetCurrentTargetActor())
		{
			SetDamageAggroTarget(Target);
		}
		return;
	}

	const ANF_Monster* Monster = Cast<ANF_Monster>(GetPawn());
	if (bAllowReturnHome && Monster && Monster->IsOutsideSpawnPatrolArea())
	{
		BeginReturnHome(true);
		return;
	}
	ClearCurrentTargetActor(true);
}

void ANF_MonsterAIController::ClearCurrentTargetActor(bool bForceClear)
{
	if (HasPersistentDamageAggro() && !bForceClear)
	{ return; }

	DamageAggroLastHitTimes.Reset();
	PersistentAggroTarget.Reset();

	UBlackboardComponent* BlackboardComponent =
		GetBlackboardComponent();

	if (!BlackboardComponent) { return; }

	if (AActor* Target = GetTrackedTargetActor(); Target && !IsValidPlayerTarget(Target))
	{
		StopTargetedCombat();
	}

	ClearFocus(EAIFocusPriority::Gameplay);
	UBTTask_NF_MonsterReserveCombatSlot::ReleaseReservation(GetPawn());
		
	TargetLockEndTime = 0.0f;

	BlackboardComponent->SetValueAsBool(
		HasLineOfSightKeyName,
		false);

	BlackboardComponent->ClearValue(
		LastKnownLocationKeyName);

	BlackboardComponent->ClearValue(
		CombatSlotLocationKeyName);

	BlackboardComponent->ClearValue(
		CombatSlotAnchorLocationKeyName);

	BlackboardComponent->ClearValue(
		TargetActorKeyName);

	if (AActor* GuardFocusActor = GetGuardFocusActor())
	{
		SetFocus(GuardFocusActor, EAIFocusPriority::Gameplay);
	}
}

void ANF_MonsterAIController::UpdateLastKnownLocation()
{
	UBlackboardComponent* BlackboardComponent =
		GetBlackboardComponent();

	if (!BlackboardComponent) { return; }

	const bool bHasLineOfSight =
		BlackboardComponent->GetValueAsBool(
			HasLineOfSightKeyName);

	if (!bHasLineOfSight && !HasPersistentDamageAggro()) { return; }

	AActor* TargetActor = GetCurrentTargetActor();

	if (!IsValid(TargetActor)) { return; }

	BlackboardComponent->SetValueAsVector(
		LastKnownLocationKeyName,
		TargetActor->GetActorLocation());
}
