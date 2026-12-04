#include "GamePlay/Combat/Projectiles/NF_BossAirHomingMissile.h"

#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "Player/Character/NF_Player.h"

ANF_BossAirHomingMissile::ANF_BossAirHomingMissile()
{
	// The root sphere stays as the (collision-free) root; the rocket visuals hang off it.
	Mesh->SetStaticMesh(nullptr);
	RocketMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RocketMesh"));
	RocketMesh->SetupAttachment(Mesh);
	RocketMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RocketMesh->SetGenerateOverlapEvents(false);
	RocketMesh->SetCanEverAffectNavigation(false);
	Trail = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Trail"));
	Trail->SetupAttachment(Mesh);
	Trail->bAutoActivate = true;
	bExplodeOnWorldHit = true;
}

void ANF_BossAirHomingMissile::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority()) return;
	// Up and toward the target; straight up if the target is directly above/below or missing.
	FVector Horizontal = FVector::ZeroVector;
	if (const ANF_Player* Target = GetLivingTarget())
	{
		Horizontal = Target->GetActorLocation() - GetActorLocation();
		Horizontal.Z = 0.0f;
		Horizontal = Horizontal.GetSafeNormal();
	}
	const float Pitch = FMath::DegreesToRadians(Horizontal.IsNearlyZero() ? 90.0f : LaunchPitch);
	Velocity = (Horizontal * FMath::Cos(Pitch) + FVector::UpVector * FMath::Sin(Pitch)).GetSafeNormal() * GetMoveSpeed();
	SetActorRotation(Velocity.Rotation());
}

FVector ANF_BossAirHomingMissile::CalculateNextLocation(const FVector& Start, const float DeltaSeconds)
{
	FlightTime += DeltaSeconds;
	const float Speed = GetMoveSpeed();
	if (Velocity.IsNearlyZero()) Velocity = GetActorForwardVector() * Speed;

	const ANF_Player* Target = GetLivingTarget();
	if (Target && FlightTime >= AscendTime)
	{
		const FVector TargetLocation = Target->GetActorLocation();
		const bool bDive = FVector::Dist2D(Start, TargetLocation) <= DiveDistance;
		const FVector AimPoint = bDive ? TargetLocation : TargetLocation + FVector(0.0f, 0.0f, CruiseHeight);
		const FVector Desired = (AimPoint - Start).GetSafeNormal();
		if (!Desired.IsNearlyZero())
		{
			// Constant speed, limited turn rate.
			const FVector NewDirection = FMath::VInterpNormalRotationTo(Velocity.GetSafeNormal(), Desired, DeltaSeconds, TurnRate);
			Velocity = NewDirection * Speed;
		}
	}
	// No living target: keep flying straight until the lifetime explosion.
	return Start + Velocity * DeltaSeconds;
}
