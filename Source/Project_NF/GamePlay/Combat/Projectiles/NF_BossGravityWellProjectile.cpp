#include "GamePlay/Combat/Projectiles/NF_BossGravityWellProjectile.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ANF_BossGravityWellProjectile::ANF_BossGravityWellProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(20.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Collision->SetGenerateOverlapEvents(false);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeScale3D(FVector(0.6f));
	// Placeholder so the native class is visible without a Blueprint child.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded())
	{
		Mesh->SetStaticMesh(SphereMesh.Object);
	}

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->SetUpdatedComponent(Collision);
	ProjectileMovement->InitialSpeed = 0.0f;
	ProjectileMovement->MaxSpeed = 0.0f;
	ProjectileMovement->bInitialVelocityInLocalSpace = false;
	ProjectileMovement->ProjectileGravityScale = 0.0f;
	ProjectileMovement->bShouldBounce = false;
	ProjectileMovement->bRotationFollowsVelocity = true;
}

void ANF_BossGravityWellProjectile::InitializeProjectile(const FVector& InDestination, const float InSpeed)
{
	if (!HasAuthority()) return;
	Destination = InDestination;
	const FVector Direction = (FVector(Destination) - GetActorLocation()).GetSafeNormal();
	ProjectileMovement->Velocity = Direction * FMath::Max(InSpeed, 1.0f);
}

void ANF_BossGravityWellProjectile::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		// Clients follow replicated movement.
		ProjectileMovement->Deactivate();
		return;
	}
	const float TravelTime = FVector::Distance(GetActorLocation(), FVector(Destination)) /
		FMath::Max(ProjectileMovement->Velocity.Size(), 1.0f);
	GetWorldTimerManager().SetTimer(ArrivalTimer, this, &ThisClass::ReachDestination,
		FMath::Max(TravelTime, 0.01f), false);
}

void ANF_BossGravityWellProjectile::ReachDestination()
{
	if (!HasAuthority() || bLanded) return;
	bLanded = true;
	SetActorLocation(Destination, false, nullptr, ETeleportType::TeleportPhysics);
	ProjectileMovement->StopMovementImmediately();
	OnProjectileLanded(Destination);
	OnLanded.Broadcast(this, Destination);
	Destroy();
}

void ANF_BossGravityWellProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_BossGravityWellProjectile, Destination);
}
