#include "GamePlay/Combat/Skill/Active/Attack/NF_AirStrike.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GamePlay/Combat/Components/NF_AreaIndicatorComponent.h"
#include "GamePlay/Combat/Projectiles/NF_AirStrikeBomb.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

ANF_AirStrike::ANF_AirStrike()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = false;
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	WarningArea = CreateDefaultSubobject<UNF_AreaIndicatorComponent>(TEXT("WarningArea"));
	BombClass = ANF_AirStrikeBomb::StaticClass();
}

bool ANF_AirStrike::IsStrikeConfigured() const
{
	return BombClass != nullptr;
}

void ANF_AirStrike::InitializeStrike(FVector Center, FVector Direction, const FGameplayEffectSpecHandle& InDamageSpec)
{
	if (!HasAuthority())
	{
		return;
	}
	// 기존 GA 호출 계약을 유지한다. 수직 낙하에는 조준 방향이 필요하지 않다.
	StrikeCenter = Center;
	ReplicatedRadius = GetStrikeRadius();
	DamageSpec = InDamageSpec;
}

void ANF_AirStrike::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_AirStrike, StrikeCenter);
	DOREPLIFETIME(ANF_AirStrike, ReplicatedRadius);
}

void ANF_AirStrike::BeginPlay()
{
	Super::BeginPlay();
	RefreshVisuals();
	if (HasAuthority())
	{
		if (WarningDelay > 0.0f)
		{
			GetWorldTimerManager().SetTimer(StartTimer, this, &ANF_AirStrike::StartStrike, WarningDelay, false);
		}
		else
		{
			StartStrike();
		}
	}
}

void ANF_AirStrike::RefreshVisuals()
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		WarningArea->ShowArea(StrikeCenter, ReplicatedRadius, FVector::UpVector);
	}
}

void ANF_AirStrike::StartStrike()
{
	if (!HasAuthority())
	{
		return;
	}
	StrikeEndTime = GetWorld()->GetTimeSeconds() + FMath::Max(StrikeDuration, 0.1f);
	SpawnWave();
}

void ANF_AirStrike::SpawnWave()
{
	if (!HasAuthority())
	{
		return;
	}
	// 단발 타이머를 재예약하여 낮은 FPS에서 한 프레임에 여러 회차가 몰리는 것을 방지한다.
	if (GetWorld()->GetTimeSeconds() >= StrikeEndTime)
	{
		SetLifeSpan(FMath::Max(FallDuration, 0.1f) + 0.5f);
		return;
	}
	DroppedBombs.RemoveAll([](const TWeakObjectPtr<ANF_AirStrikeBomb>& Bomb)
	{
		return !Bomb.IsValid();
	});
	FCollisionQueryParams Query(SCENE_QUERY_STAT(NF_AirStrikeTargets), false, this);
	Query.AddIgnoredActor(GetOwner());
	// 앞서 낙하 중인 미사일을 지면으로 잘못 검출하지 않는다.
	for (const TWeakObjectPtr<ANF_AirStrikeBomb>& Bomb : DroppedBombs)
	{
		Query.AddIgnoredActor(Bomb.Get());
	}
	// 이번 회차의 목표점을 먼저 확정한 후 미사일을 생성한다.
	TArray<FVector> Targets;
	for (int32 Index = 0; Index < FMath::Clamp(MissilesPerWave, 1, 128); ++Index)
	{
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const float Distance = ReplicatedRadius * FMath::Sqrt(FMath::FRand());
		const FVector Point = StrikeCenter + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);
		FHitResult Ground;
		const FVector Top = Point + FVector::UpVector * FMath::Max(SpawnHeight, 100.0f);
		if (GetWorld()->LineTraceSingleByChannel(Ground, Top,
			Point - FVector::UpVector * FMath::Max(GroundSearchDepth, 100.0f), ECC_Visibility, Query)
			&& Ground.ImpactNormal.Z >= 0.3f)
		{
			Targets.Add(Ground.ImpactPoint);
		}
	}
	for (const FVector& Target : Targets)
	{
		DropBomb(Target);
	}
	const float Interval = FMath::Max(SpawnInterval, 0.01f);
	const double Remaining = StrikeEndTime - GetWorld()->GetTimeSeconds();
	if (Remaining > static_cast<double>(Interval) + KINDA_SMALL_NUMBER)
	{
		GetWorldTimerManager().SetTimer(WaveTimer, this, &ANF_AirStrike::SpawnWave, Interval, false);
	}
	else
	{
		// 전체 공습 시간과 마지막 미사일의 낙하가 끝날 때까지 경고를 유지한다.
		SetLifeSpan(static_cast<float>(FMath::Max(Remaining, 0.0)) + FMath::Max(FallDuration, 0.1f) + 0.5f);
	}
}

void ANF_AirStrike::DropBomb(FVector Target)
{
	if (!BombClass)
	{
		return;
	}
	const FVector Start = Target + FVector::UpVector * FMath::Max(SpawnHeight, 100.0f);
	const float Duration = FMath::Max(FallDuration, 0.1f);
	const FVector Velocity = (Target - Start) / Duration;
	const FTransform Transform(Velocity.Rotation(), Start);
	ANF_AirStrikeBomb* Bomb = GetWorld()->SpawnActorDeferred<ANF_AirStrikeBomb>(BombClass,
		Transform, GetOwner(), GetInstigator(), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Bomb)
	{
		return;
	}
	for (const TWeakObjectPtr<ANF_AirStrikeBomb>& Other : DroppedBombs)
	{
		if (Other.IsValid())
		{
			Bomb->IgnoreOtherBomb(Other.Get());
			Other->IgnoreOtherBomb(Bomb);
		}
	}
	Bomb->InitializeBomb(Velocity, DamageSpec, Duration);
	Bomb->FinishSpawning(Transform);
	DroppedBombs.Add(Bomb);
}

void ANF_AirStrike::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(StartTimer);
	GetWorldTimerManager().ClearTimer(WaveTimer);
	WarningArea->HideArea();
	Super::EndPlay(EndPlayReason);
}
