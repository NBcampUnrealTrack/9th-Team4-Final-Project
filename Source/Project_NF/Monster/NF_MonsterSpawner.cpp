#include "Monster/NF_MonsterSpawner.h"

#include "Components/SceneComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Monster/NF_Monster.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "Core/NF_GameState.h"
#include "Data/Struct/NF_MatchState.h"

ANF_MonsterSpawner::ANF_MonsterSpawner()
{
    bReplicates = true;

    SpawnRootComponent =
        CreateDefaultSubobject<USceneComponent>(
            TEXT("SpawnRootComponent"));

    SetRootComponent(SpawnRootComponent);
}

void ANF_MonsterSpawner::BeginPlay()
{
	Super::BeginPlay();

	if (!HasAuthority()) return;

	ANF_GameState* NFGameState = GetWorld()->GetGameState<ANF_GameState>();
	if (!ensureMsgf(IsValid(NFGameState),TEXT("스포너 %s에서 NF_GameState를 찾지 못했습니다."), *GetName()))
	{
		return;
	}

	NFGameState->OnMatchStateChanged.AddUObject(this, &ThisClass::HandleMatchStateChanged);

	// Farming 도중 레벨이 로드되어 이 스포너가 늦게 생성된 경우
	if (NFGameState->GetMatchPhase() == ENF_MatchPhase::Farming)
	{
		StartInitialSpawnOnce();
	}
}

void ANF_MonsterSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (ANF_GameState* NFGameState = World->GetGameState<ANF_GameState>())
		{
			NFGameState->OnMatchStateChanged.RemoveAll(this);
		}

		World->GetTimerManager().ClearAllTimersForObject(this);
	}

	Super::EndPlay(EndPlayReason);
}

void ANF_MonsterSpawner::HandleMatchStateChanged(FNF_MatchState& NewState)
{
	if (NewState.Phase == ENF_MatchPhase::Farming)
	{
		StartInitialSpawnOnce();
	}
}

void ANF_MonsterSpawner::StartInitialSpawnOnce()
{
	if (bInitialSpawnStarted) return;
	bInitialSpawnStarted = true;

	PendingInitialSpawnCount =FMath::Clamp(InitialSpawnCount, 0, FMath::Max(MaxAliveCount, 0));

	if (PendingInitialSpawnCount == 0) return;

	if (FarmingMonsterClasses.IsEmpty())
	{
		UE_LOG(LogTemp, Error,
			TEXT("[MonsterSpawner] %s의 FarmingMonsterClasses가 비어 있습니다."),*GetPathName());
		return;
	}

	for (const TSoftClassPtr<ANF_Monster>& Entry : FarmingMonsterClasses)
	{
		if (!Entry.IsValid())
		{
			UE_LOG(LogTemp, Error,
				TEXT("[MonsterSpawner] %s의 몬스터 클래스가 준비되지 않았습니다. ")
				TEXT("스포너 설정과 파밍 DA를 확인하세요. Class=%s"),
				*GetPathName(), *Entry.ToSoftObjectPath().ToString());
			return;
		}
	}

	SpawnInitialMonsters();
}

void ANF_MonsterSpawner::SpawnInitialMonsters()
{
    if (!HasAuthority()) { return; }
    const int32 SpawnCount = PendingInitialSpawnCount;

    for (int32 Index = 0; Index < SpawnCount; ++Index)
    {
        if (SpawnMonster())
        {
            --PendingInitialSpawnCount;
        }
    }

    // Level instances can register their floor collision after the persistent
    // level's BeginPlay, particularly on dedicated servers. Retry only missing
    // initial monsters; do not turn this into an unconditional population refill.
    if (PendingInitialSpawnCount > 0)
    {
        GetWorldTimerManager().SetTimer(InitialSpawnRetryTimerHandle, this,
            &ThisClass::SpawnInitialMonsters, 0.5f, false);
    }
}

bool ANF_MonsterSpawner::SpawnMonster()
{
	if (!HasAuthority() || FarmingMonsterClasses.IsEmpty()|| AliveMonsters.Num() >= MaxAliveCount)
	{
		return false;
	}

    const TSubclassOf<ANF_Monster> MonsterClass = GetRandomMonsterClass();

    if (!MonsterClass)
    {
        return false;
    }

    FActorSpawnParameters SpawnParameters;

    SpawnParameters.Owner = this;
    SpawnParameters.SpawnCollisionHandlingOverride =
        ESpawnActorCollisionHandlingMethod::
        AdjustIfPossibleButDontSpawnIfColliding;

    for (int32 AttemptIndex = 0;
        AttemptIndex < MaxSpawnLocationAttempts;
        ++AttemptIndex)
    {
        FVector SpawnLocation;
        int32 GuardFormationSlotIndex = INDEX_NONE;

		const bool bUseFormationSpawn = bIsGuardSpawner
			&& bUseGuardFormation
			&& IsValid(GuardFocusActor);

        const bool bFoundSpawnLocation = bUseFormationSpawn
			? FindGuardFormationSpawnLocation(
				MonsterClass,
				AttemptIndex,
				SpawnLocation,
				GuardFormationSlotIndex)
			: FindSafeSpawnLocation(MonsterClass, SpawnLocation);

        if (!bFoundSpawnLocation)
        {
            continue;
        }

        const FRotator SpawnRotation = bUseFormationSpawn
			? (GuardFocusActor->GetActorLocation() - SpawnLocation).Rotation()
			: FRotator(0.0f, FMath::FRandRange(-180.0f, 180.0f), 0.0f);

        ANF_Monster* SpawnedMonster =
            GetWorld()->SpawnActor<ANF_Monster>(
                MonsterClass,
                SpawnLocation,
                SpawnRotation,
                SpawnParameters);

        if (!SpawnedMonster)
        {            
            continue;
        }
        
        SpawnedMonster->SetReplicates(true);
        SpawnedMonster->SetReplicateMovement(true);
        SpawnedMonster->SetNetDormancy(DORM_Awake);
        SpawnedMonster->ForceNetUpdate();

        SpawnedMonster->OnMonsterDied.AddUniqueDynamic(
            this,
            &ThisClass::HandleMonsterDied);

        AliveMonsters.Add(SpawnedMonster);

		if (GuardFormationSlotIndex != INDEX_NONE)
		{
			GuardFormationSlots.Add(SpawnedMonster, GuardFormationSlotIndex);
		}

		if (bIsGuardSpawner)
		{
			SpawnedMonster->SetGuardSpawner(this);
			SpawnedMonster->SetGuardFocusActor(GuardFocusActor.Get());

			if (GroupAggroTarget.IsValid())
			{
				SpawnedMonster->ApplyGroupDamageAggro(
					GroupAggroTarget.Get());
			}
		}
        
        return true;
    }

    UE_LOG(LogTemp, Verbose,
        TEXT("MonsterSpawner %s could not find a safe spawn location after %d attempts."),
        *GetName(), MaxSpawnLocationAttempts);
    return false;
}

bool ANF_MonsterSpawner::IsSpawnLocationSeparated(
    const FVector& CandidateLocation) const
{
    const float MinimumSeparationSquared =
        FMath::Square(MinimumSpawnSeparation);

    for (const TObjectPtr<ANF_Monster>& LivingMonster : AliveMonsters)
    {
        if (IsValid(LivingMonster)
            && FVector::DistSquared2D(
                CandidateLocation,
                LivingMonster->GetActorLocation()) < MinimumSeparationSquared)
        {
            return false;
        }
    }

    return true;
}

bool ANF_MonsterSpawner::FindSafeSpawnLocation(
    TSubclassOf<ANF_Monster> MonsterClass, FVector& OutSpawnLocation) const
{
	UNavigationSystemV1* NavigationSystem =
        UNavigationSystemV1::GetCurrent(GetWorld());

    if (!NavigationSystem)
    {
        return false;
    }

    // A level designer places the spawner visually on the floor, but its actor
    // origin is not guaranteed to sit exactly on the generated NavMesh plane.
    // Project first so the reachable-point query always starts on navigation.
    FNavLocation ProjectedSpawnerLocation;
    const FVector ProjectionExtent(
        FMath::Max(SpawnRadius, 100.0f),
        FMath::Max(SpawnRadius, 100.0f),
        2000.0f);

    if (!NavigationSystem->ProjectPointToNavigation(
        GetActorLocation(),
        ProjectedSpawnerLocation,
        ProjectionExtent))
    {
        UE_LOG(LogTemp, Verbose,
            TEXT("MonsterSpawner %s has no NavMesh near its placed location."),
            *GetName());
        return false;
    }

    FNavLocation NavigationLocation;
    if (!NavigationSystem->GetRandomReachablePointInRadius(
        ProjectedSpawnerLocation.Location,
        SpawnRadius,
        NavigationLocation)
        || !IsSpawnLocationSeparated(NavigationLocation.Location))
    {
        return false;
    }

    const ANF_Monster* MonsterDefaults = MonsterClass.GetDefaultObject();
    const UCapsuleComponent* Capsule = MonsterDefaults ? MonsterDefaults->GetCapsuleComponent() : nullptr;
    const UCharacterMovementComponent* Movement = MonsterDefaults ? MonsterDefaults->GetCharacterMovement() : nullptr;
    if (!Capsule || !Movement)
    {
        return false;
    }

    // A baked NavMesh may already exist while the streamed floor does not.
    // Require a real, walkable blocking surface using the capsule's collision
    // responses. NavMesh locations are foot positions, not capsule centers.
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    const float GroundTolerance = FMath::Max(Movement->MaxStepHeight, 50.0f);
    const FVector TraceStart = NavigationLocation.Location + FVector(0, 0, GroundTolerance);
    const FVector TraceEnd = NavigationLocation.Location - FVector(0, 0, GroundTolerance);
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(MonsterSpawnGround), false, this);
    FHitResult GroundHit;
    if (!GetWorld()->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd,
        Capsule->GetCollisionObjectType(), QueryParams,
        FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()))
        || !Movement->IsWalkable(GroundHit))
    {
        return false;
    }

    OutSpawnLocation = GroundHit.ImpactPoint + FVector(0, 0, HalfHeight + 2.0f);
    return true;
}

bool ANF_MonsterSpawner::FindGuardFormationSpawnLocation(
	TSubclassOf<ANF_Monster> MonsterClass,
	int32 SlotSearchOffset,
	FVector& OutSpawnLocation,
	int32& OutSlotIndex) const
{
	if (!IsValid(GuardFocusActor)) { return false; }

	UNavigationSystemV1* NavigationSystem =
		UNavigationSystemV1::GetCurrent(GetWorld());
	if (!NavigationSystem) { return false; }

	const ANF_Monster* MonsterDefaults = MonsterClass.GetDefaultObject();
	const UCapsuleComponent* Capsule =
		MonsterDefaults ? MonsterDefaults->GetCapsuleComponent() : nullptr;
	const UCharacterMovementComponent* Movement =
		MonsterDefaults ? MonsterDefaults->GetCharacterMovement() : nullptr;
	if (!Capsule || !Movement) { return false; }

	const int32 SlotCount = FMath::Max(MaxAliveCount, 1);
	const FVector GuardLocation = GuardFocusActor->GetActorLocation();
	const FVector ProjectionExtent(100.0f, 100.0f, 2000.0f);

	for (int32 SlotOffset = 0; SlotOffset < SlotCount; ++SlotOffset)
	{
		const int32 SlotIndex = (SlotSearchOffset + SlotOffset) % SlotCount;

		bool bSlotOccupied = false;
		for (const TPair<TObjectPtr<ANF_Monster>, int32>& Pair : GuardFormationSlots)
		{
			if (IsValid(Pair.Key) && Pair.Value == SlotIndex)
			{
				bSlotOccupied = true;
				break;
			}
		}
		if (bSlotOccupied) { continue; }

		const float SlotAngleDegrees = GuardFormationStartAngleDegrees
			+ (360.0f * static_cast<float>(SlotIndex)
				/ static_cast<float>(SlotCount));
		const float SlotAngleRadians = FMath::DegreesToRadians(SlotAngleDegrees);
		const FVector DesiredLocation = GuardLocation + FVector(
			FMath::Cos(SlotAngleRadians) * GuardFormationRadius,
			FMath::Sin(SlotAngleRadians) * GuardFormationRadius,
			0.0f);

		FNavLocation NavigationLocation;
		if (!NavigationSystem->ProjectPointToNavigation(
			DesiredLocation,
			NavigationLocation,
			ProjectionExtent)) { continue; }

		const float RadiusDifference = FMath::Abs(
			FVector::Dist2D(NavigationLocation.Location, GuardLocation)
			- GuardFormationRadius);
		if (RadiusDifference > GuardFormationRadiusTolerance
			|| !IsSpawnLocationSeparated(NavigationLocation.Location)) { continue; }

		const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		const float GroundTolerance = FMath::Max(Movement->MaxStepHeight, 50.0f);
		const FVector TraceStart = NavigationLocation.Location
			+ FVector(0.0f, 0.0f, GroundTolerance);
		const FVector TraceEnd = NavigationLocation.Location
			- FVector(0.0f, 0.0f, GroundTolerance);
		FCollisionQueryParams QueryParams(
			SCENE_QUERY_STAT(MonsterGuardSpawnGround), false, this);
		FHitResult GroundHit;

		if (!GetWorld()->LineTraceSingleByChannel(
			GroundHit,
			TraceStart,
			TraceEnd,
			Capsule->GetCollisionObjectType(),
			QueryParams,
			FCollisionResponseParams(
				Capsule->GetCollisionResponseToChannels()))
			|| !Movement->IsWalkable(GroundHit)) { continue; }

		OutSpawnLocation = GroundHit.ImpactPoint
			+ FVector(0.0f, 0.0f, HalfHeight + 2.0f);
		OutSlotIndex = SlotIndex;
		return true;
	}

	return false;
}

TSubclassOf<ANF_Monster> ANF_MonsterSpawner::GetRandomMonsterClass() const
{
	if (FarmingMonsterClasses.IsEmpty()) {return nullptr;}

	const int32 Index = FMath::RandRange(0, FarmingMonsterClasses.Num() - 1);
	return FarmingMonsterClasses[Index].Get();
}

bool ANF_MonsterSpawner::TryAlertGuardGroup(AActor* DamageSource)
{
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("Monster guard group alert requested: Spawner=%s / IsGuardSpawner=%s / Members=%d / Source=%s"),
		*GetNameSafe(this),
		bIsGuardSpawner ? TEXT("True") : TEXT("False"),
		AliveMonsters.Num(),
		*GetNameSafe(DamageSource));

	if (!HasAuthority())
	{
		UE_LOG(LogTemp, Warning, TEXT("Monster guard group alert skipped: Not Authority."));
		return false;
	}

	if (!bIsGuardSpawner)
	{
		UE_LOG(LogTemp, Warning, TEXT("Monster guard group alert skipped: Is Guard Spawner is false."));
		return false;
	}

	APawn* DamagePawn = Cast<APawn>(DamageSource);
	if (!IsValid(DamagePawn) || !DamagePawn->IsPlayerControlled())
	{
		UE_LOG(LogTemp, Warning, TEXT("Monster guard group alert skipped: Source is not a player pawn."));
		return false;
	}

	if (GroupAggroTarget.IsValid())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Monster guard group aggro ignored: Spawner=%s / LockedTarget=%s / NewSource=%s"),
			*GetNameSafe(this),
			*GetNameSafe(GroupAggroTarget.Get()),
			*GetNameSafe(DamageSource));

		return true;
	}

	GroupAggroTarget = DamageSource;

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("Monster guard group alerted: Spawner=%s / Target=%s / Members=%d"),
		*GetNameSafe(this),
		*GetNameSafe(GroupAggroTarget.Get()),
		AliveMonsters.Num());

	for (const TObjectPtr<ANF_Monster>& LivingMonster : AliveMonsters)
	{
		if (!IsValid(LivingMonster)) { continue; }

		LivingMonster->ApplyGroupDamageAggro(GroupAggroTarget.Get());
	}

	return true;
}

void ANF_MonsterSpawner::HandleMonsterDied(
    ANF_Monster* DeadMonster)
{
    if (!HasAuthority() || !DeadMonster)
    {
        return;
    }

	if (AliveMonsters.Remove(DeadMonster) == 0)
	{
		return;
	}
	GuardFormationSlots.Remove(DeadMonster);

	if (bIsGuardSpawner && AliveMonsters.IsEmpty())
	{
		GroupAggroTarget.Reset();
	}

    if (!bRespawnEnabled
        || AliveMonsters.Num() >= MaxAliveCount)
    {
        return;
    }

	float Delay = RespawnDelay;
	if (DeadMonster->IsEliteMonster())
	{
		Delay *= 2.0f;
	}

	ScheduleRespawn(Delay);
}

void ANF_MonsterSpawner::ScheduleRespawn(float Delay)
{
	if (!FMath::IsFinite(Delay))
	{
		Delay = 6.0f;
	}

	FTimerManager& TimerManager = GetWorldTimerManager();
	if (Delay <= 0.0f)
	{
		TimerManager.SetTimerForNextTick(this, &ThisClass::SpawnPendingMonster);
		return;
	}

	FTimerHandle TimerHandle;
	TimerManager.SetTimer(TimerHandle, this, &ThisClass::SpawnPendingMonster, Delay, false);
}

void ANF_MonsterSpawner::SpawnPendingMonster()
{
	if (!HasAuthority() || !bRespawnEnabled || AliveMonsters.Num() >= MaxAliveCount)
	{
		return;
	}

	if (!SpawnMonster())
	{
		ScheduleRespawn(FMath::Max(RespawnDelay, 0.5f));
	}
}
