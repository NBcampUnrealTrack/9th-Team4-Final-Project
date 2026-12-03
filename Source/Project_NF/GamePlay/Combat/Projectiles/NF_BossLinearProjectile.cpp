#include "GamePlay/Combat/Projectiles/NF_BossLinearProjectile.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GamePlay/Combat/GameplayCue/NF_BossNiagaraBurst.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "Net/UnrealNetwork.h"
#include "Player/Character/NF_Player.h"
#include "UObject/ConstructorHelpers.h"

ANF_BossLinearProjectile::ANF_BossLinearProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	// Clients extrapolate the straight path themselves from the replicated Velocity.
	SetReplicateMovement(false);

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(SceneRoot);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded()) Mesh->SetStaticMesh(Sphere.Object);
	Mesh->SetRelativeScale3D(FVector(0.4f));
}

void ANF_BossLinearProjectile::InitializeProjectile(const FVector& InDirection, const float InSpeed,
	const float InMaxDistance, const float InHitRadius, const FGameplayEffectSpecHandle& InDamageSpec)
{
	if (!HasAuthority()) return;
	Velocity = InDirection.GetSafeNormal() * FMath::Max(InSpeed, 1.0f);
	MaxDistance = FMath::Max(InMaxDistance, 1.0f);
	HitRadius = FMath::Max(InHitRadius, 1.0f);
	DamageSpec = InDamageSpec;
}

void ANF_BossLinearProjectile::EnableGroundFollow(const float HeightAboveGround, const float MaxStepHeight)
{
	if (!HasAuthority()) return;
	bFollowGround = true;
	GroundHeight = FMath::Max(HeightAboveGround, 0.0f);
	GroundMaxStepHeight = FMath::Max(MaxStepHeight, 0.0f);
}

void ANF_BossLinearProjectile::EnableProximityHoming(const float TriggerRadius, const float TurnRateDegPerSec)
{
	if (!HasAuthority()) return;
	HomingTriggerRadius = FMath::Max(TriggerRadius, 0.0f);
	HomingTurnRate = FMath::Max(TurnRateDegPerSec, 0.0f);
}

void ANF_BossLinearProjectile::UpdateHoming(const float DeltaSeconds)
{
	if (HomingTriggerRadius <= 0.0f || HomingTurnRate <= 0.0f) return;
	const FVector CurrentVelocity = Velocity;
	const float Speed2D = CurrentVelocity.Size2D();
	if (Speed2D <= KINDA_SMALL_NUMBER) return;
	const FVector Location = GetActorLocation();
	const float RadiusSq = FMath::Square(HomingTriggerRadius);

	if (HasAuthority())
	{
		ANF_Player* const Previous = HomingTarget;
		// Keep the lock only while the target is alive, unhit and still inside the radius.
		if (!IsLivingPlayer(HomingTarget) || HitPlayers.Contains(HomingTarget)
			|| FVector::DistSquared2D(HomingTarget->GetActorLocation(), Location) > RadiusSq)
		{
			HomingTarget = nullptr;
			const FVector Forward = CurrentVelocity.GetSafeNormal2D();
			float BestDistSq = RadiusSq;
			for (TActorIterator<ANF_Player> It(GetWorld()); It; ++It)
			{
				ANF_Player* Player = *It;
				if (!IsLivingPlayer(Player) || HitPlayers.Contains(Player)) continue;
				const FVector ToPlayer = Player->GetActorLocation() - Location;
				const float DistSq = ToPlayer.SizeSquared2D();
				// Only players ahead, so a player behind the spawn point does not pull the shot back.
				if (DistSq > BestDistSq || FVector::DotProduct(ToPlayer.GetSafeNormal2D(), Forward) <= 0.0f) continue;
				BestDistSq = DistSq;
				HomingTarget = Player;
			}
		}
		if (HomingTarget != Previous) ForceNetUpdate();
	}

	if (!IsValid(HomingTarget)) return;
	const FVector ToTarget = (HomingTarget->GetActorLocation() - Location).GetSafeNormal2D();
	if (ToTarget.IsNearlyZero()) return;
	const FVector NewDirection = FMath::VInterpNormalRotationTo(CurrentVelocity.GetSafeNormal2D(), ToTarget,
		DeltaSeconds, HomingTurnRate);
	Velocity = NewDirection * Speed2D + FVector(0.0f, 0.0f, CurrentVelocity.Z);
	SetActorRotation(FVector(Velocity).Rotation());
}

FVector ANF_BossLinearProjectile::FollowGround(const FVector& Start, const FVector& End) const
{
	UWorld* World = GetWorld();
	if (!bFollowGround || !World) return End;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossLinearProjectileGround), false, this);
	Params.AddIgnoredActor(GetOwner());
	// Look down from at most one step above the current floor: a step/pit edge within MaxStepHeight is found from
	// above and climbed; a taller wall starts the trace inside it, finds the floor behind and the wall check stops it.
	const float CurrentFloorZ = Start.Z - GroundHeight;
	const FVector TraceStart(End.X, End.Y, CurrentFloorZ + GroundMaxStepHeight);
	const FVector TraceEnd(End.X, End.Y, CurrentFloorZ - 5000.0f);
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, TraceStart, TraceEnd, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return FVector(End.X, End.Y, Hit.ImpactPoint.Z + GroundHeight);
	}
	return End;
}

void ANF_BossLinearProjectile::BeginPlay()
{
	Super::BeginPlay();
	if (!FVector(Velocity).IsNearlyZero())
	{
		SetActorRotation(FVector(Velocity).Rotation());
	}
	if (HasAuthority())
	{
		// Hard cap so a projectile can never outlive its range even if ticking stalls.
		SetLifeSpan(MaxDistance / FMath::Max(FVector(Velocity).Size(), 1.0f) + 1.0f);
	}
}

bool ANF_BossLinearProjectile::IsLivingPlayer(const ANF_Player* Player)
{
	if (!IsValid(Player)) return false;
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(
		const_cast<ANF_Player*>(Player));
	return !ASC || !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
}

void ANF_BossLinearProjectile::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFinished) return;
	UpdateHoming(DeltaSeconds);
	if (HasAuthority())
	{
		ServerStep(DeltaSeconds);
		return;
	}
	// Client: cosmetic straight-line extrapolation; the server destroys the actor.
	if (!FVector(Velocity).IsNearlyZero())
	{
		const FVector Start = GetActorLocation();
		SetActorLocation(FollowGround(Start, Start + FVector(Velocity) * DeltaSeconds));
	}
}

void ANF_BossLinearProjectile::ServerStep(const float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World || FVector(Velocity).IsNearlyZero()) return;

	const FVector Start = GetActorLocation();
	const float StepLength = FMath::Min(FVector(Velocity).Size() * DeltaSeconds, MaxDistance - TravelledDistance);
	FVector End = FollowGround(Start, Start + FVector(Velocity).GetSafeNormal() * FMath::Max(StepLength, 0.0f));

	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossLinearProjectile), false, this);
	Params.AddIgnoredActor(GetOwner());

	// Walls cut the step short; the floor is ignored because this is a centre line, not a sphere.
	bool bHitWall = false;
	if (bStopOnWorldStatic)
	{
		// Ground follow: check at the higher of the two heights (rise first when climbing, drop after when descending),
		// otherwise the diagonal line would clip the edge of the step it is climbing.
		const double CheckZ = bFollowGround ? FMath::Max(Start.Z, End.Z) : 0.0;
		const FVector WallStart = bFollowGround ? FVector(Start.X, Start.Y, CheckZ) : Start;
		const FVector WallEnd = bFollowGround ? FVector(End.X, End.Y, CheckZ) : End;
		FHitResult WallHit;
		if (World->LineTraceSingleByObjectType(WallHit, WallStart, WallEnd, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			End = bFollowGround ? FVector(WallHit.ImpactPoint.X, WallHit.ImpactPoint.Y, Start.Z) : FVector(WallHit.ImpactPoint);
			bHitWall = true;
		}
	}

	// Sweep the hit sphere over this step so fast projectiles cannot skip a player on a long frame.
	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(HitRadius), Params);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Time < B.Time; });
	for (const FHitResult& Hit : Hits)
	{
		ANF_Player* Player = Cast<ANF_Player>(Hit.GetActor());
		if (!IsLivingPlayer(Player) || HitPlayers.Contains(Player)) continue;
		const FVector HitLocation = FMath::Lerp(Start, End, Hit.Time);
		HitPlayer(Player, HitLocation);
		if (bDestroyOnPlayerHit || bFinished || IsActorBeingDestroyed())
		{
			if (!bFinished)
			{
				SetActorLocation(HitLocation);
				FinishProjectile(true);
			}
			return;
		}
	}

	// Range is horizontal when following the ground, so climbing a step does not eat into it.
	TravelledDistance += bFollowGround ? FVector::Dist2D(Start, End) : FVector::Distance(Start, End);
	SetActorLocation(End);
	if (bHitWall)
	{
		FinishProjectile(true);
	}
	else if (TravelledDistance >= MaxDistance - KINDA_SMALL_NUMBER)
	{
		FinishProjectile(false);
	}
}

void ANF_BossLinearProjectile::HitPlayer(ANF_Player* Player, const FVector& HitLocation)
{
	HitPlayers.Add(Player);
	if (DamageSpec.IsValid())
	{
		if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Player))
		{
			FGameplayEffectSpec Copy(*DamageSpec.Data.Get());
			FGameplayEffectContextHandle Context = Copy.GetContext().Duplicate();
			Context.AddOrigin(HitLocation);
			Copy.SetContext(Context);
			ASC->ApplyGameplayEffectSpecToSelf(Copy);
		}
	}
	OnLinearProjectileHit(Player, HitLocation);
}

void ANF_BossLinearProjectile::FinishProjectile(const bool bPlayHitEffect)
{
	if (bFinished || IsActorBeingDestroyed()) return;
	bFinished = true;
	if (bPlayHitEffect && HitNiagaraSystem)
	{
		ANF_BossNiagaraBurst::SpawnBurst(this, HitNiagaraSystem, GetActorLocation(), GetActorRotation(), HitNiagaraScale);
	}
	Destroy();
}

void ANF_BossLinearProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ANF_BossLinearProjectile, Velocity, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossLinearProjectile, bFollowGround, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossLinearProjectile, GroundHeight, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossLinearProjectile, GroundMaxStepHeight, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossLinearProjectile, HomingTriggerRadius, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossLinearProjectile, HomingTurnRate, COND_InitialOnly);
	DOREPLIFETIME(ANF_BossLinearProjectile, HomingTarget);
}
