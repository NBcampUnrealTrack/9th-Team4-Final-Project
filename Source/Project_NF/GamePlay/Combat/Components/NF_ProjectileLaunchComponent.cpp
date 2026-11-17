#include "GamePlay/Combat/Components/NF_ProjectileLaunchComponent.h"
#include "Components/SphereComponent.h"
#include "Components/BoxComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

UNF_ProjectileLaunchComponent::UNF_ProjectileLaunchComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(true);
}

void UNF_ProjectileLaunchComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNF_ProjectileLaunchComponent, FlightRotationState);
}

double UNF_ProjectileLaunchComponent::GetFlightRotationTime() const
{
	if (!GetWorld()) { return 0.f; }
	const auto* State = GetWorld()->GetGameState();
	return State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

bool UNF_ProjectileLaunchComponent::ResolveFlightRotationMesh()
{
	if (FlightRotationMesh.IsValid()) { return true; }
	AActor* Owner = GetOwner();
	if (!Owner) { return false; }
	TArray<USceneComponent*> Components;
	Owner->GetComponents(Components);
	for (auto* Component : Components)
	{
		if (!IsValid(Component) || Component == Owner->GetRootComponent()) { continue; }
		const bool bMatches = FlightRotationMeshName.IsNone() ? Component->IsA<UStaticMeshComponent>() : Component->GetFName() == FlightRotationMeshName;
		if (bMatches)
		{
			FlightRotationMesh = Component;
			InitialMeshRotation = Component->GetRelativeRotation().Quaternion();
			return true;
		}
	}
	return false;
}

void UNF_ProjectileLaunchComponent::BeginPlay()
{
	Super::BeginPlay();
	if (bRotateDuringFlight && GetNetMode() != NM_DedicatedServer) { ResolveFlightRotationMesh(); }
	OnRep_FlightRotation();
}

void UNF_ProjectileLaunchComponent::OnRep_FlightRotation()
{
	if (GetNetMode() == NM_DedicatedServer) { return; }
	const bool bSpin = bRotateDuringFlight && FlightRotationState.bActive && ResolveFlightRotationMesh();
	SetComponentTickEnabled(bSpin);
	if (!bSpin && FlightRotationMesh.IsValid()) { FlightRotationMesh->SetRelativeRotation(InitialMeshRotation); }
}

void UNF_ProjectileLaunchComponent::StartFlightRotation()
{
	if (!bRotateDuringFlight || !GetOwner() || !GetOwner()->HasAuthority()) { return; }
	FlightRotationState.bActive = true;
	FlightRotationState.StartServerTime = GetFlightRotationTime();
	OnRep_FlightRotation();
	GetOwner()->ForceNetUpdate();
}

void UNF_ProjectileLaunchComponent::StopFlightRotation()
{
	if (!GetOwner() || !GetOwner()->HasAuthority()) { return; }
	FlightRotationState.bActive = false;
	OnRep_FlightRotation();
	GetOwner()->FlushNetDormancy();
	GetOwner()->ForceNetUpdate();
}

void UNF_ProjectileLaunchComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!FlightRotationState.bActive || !FlightRotationMesh.IsValid()) { SetComponentTickEnabled(false); return; }
	const double Elapsed = FMath::Max(0.0, GetFlightRotationTime() - FlightRotationState.StartServerTime);
	const FVector Degrees(FMath::Fmod(FlightRotationRate.X * Elapsed, 360.0),
		FMath::Fmod(FlightRotationRate.Y * Elapsed, 360.0), FMath::Fmod(FlightRotationRate.Z * Elapsed, 360.0));
	FlightRotationMesh->SetRelativeRotation(InitialMeshRotation * FRotator(Degrees.Y, Degrees.Z, Degrees.X).Quaternion());
}

bool UNF_ProjectileLaunchComponent::HasValidSettings() const
{
	return FMath::IsFinite(ThrowSpeed) && ThrowSpeed > 0.0f && FMath::IsFinite(ThrowAngleOffset)
		&& FMath::Abs(ThrowAngleOffset) <= 80.0f && FMath::IsFinite(AimDistance) && AimDistance > 0.0f && !SpawnOffset.ContainsNaN()
		&& (!bUseLaunchRotationOffset || !LaunchRotationOffset.ContainsNaN())
		&& (!bRotateDuringFlight || !FlightRotationRate.ContainsNaN());
}

float UNF_ProjectileLaunchComponent::GetCollisionRadius(const UShapeComponent* Shape, bool bTemplate)
{
	if (!Shape) { return 0.f; }
	if (const auto* Sphere = Cast<USphereComponent>(Shape))
	{
		return bTemplate ? Sphere->GetUnscaledSphereRadius() * Sphere->GetRelativeScale3D().GetAbsMin() : Sphere->GetScaledSphereRadius();
	}
	if (const auto* Box = Cast<UBoxComponent>(Shape))
	{
		const FVector Extent = bTemplate ? Box->GetUnscaledBoxExtent() * Box->GetRelativeScale3D().GetAbs() : Box->GetScaledBoxExtent();
		return !Extent.ContainsNaN() && Extent.GetMin() > 0.f ? static_cast<float>(Extent.Size()) : 0.f;
	}
	return 0.f;
}

bool UNF_ProjectileLaunchComponent::ConfigureComponents()
{
	AActor* Owner = GetOwner();
	if (!Owner) { return false; }
	TArray<UShapeComponent*> Shapes;
	Owner->GetComponents(Shapes);
	if (Shapes.Num() != 1) { return false; }
	const float Radius = GetCollisionRadius(Shapes[0]);
	if (!FMath::IsFinite(Radius) || Radius <= 0.f) { return false; }
	Collision = Shapes[0];
	Movement = Owner->FindComponentByClass<UProjectileMovementComponent>();
	if (!Collision.IsValid() || !Movement.IsValid()) { return false; }
	Movement->Deactivate();
	Movement->StopMovementImmediately();
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Collision->SetSimulatePhysics(false);
	if (bConfigureCollision)
	{
		Collision->SetCollisionObjectType(ECC_WorldDynamic);
		Collision->SetCollisionResponseToAllChannels(ECR_Block);
		Collision->SetGenerateOverlapEvents(false);
	}
	Collision->SetNotifyRigidBodyCollision(true);
	Collision->SetCanEverAffectNavigation(false);
	TArray<UStaticMeshComponent*> Meshes;
	Owner->GetComponents(Meshes);
	for (auto* Mesh : Meshes) { Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	// 부모의 SceneRoot를 유지하면서 Sphere/Box를 실제 이동 루트로 승격한다.
	USceneComponent* OldRoot = Owner->GetRootComponent();
	if (OldRoot != Collision.Get())
	{
		FTransform Transform = Owner->GetActorTransform();
		Transform.SetScale3D(Collision->GetComponentScale());
		Collision->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		Owner->SetRootComponent(Collision.Get());
		Collision->SetWorldTransform(Transform);
		if (OldRoot) { OldRoot->AttachToComponent(Collision.Get(), FAttachmentTransformRules::KeepWorldTransform); }
	}
	Movement->SetUpdatedComponent(Collision.Get());
	Movement->bInitialVelocityInLocalSpace = false;
	Movement->InitialSpeed = 0.0f;
	return true;
}

bool UNF_ProjectileLaunchComponent::CalculateLaunch(AActor* Avatar, FVector AimDirection, float CollisionRadius,
	float MaxSpeed, FVector& Location, FVector& Velocity) const
{
	if (!HasValidSettings() || !IsValid(Avatar) || !Avatar->GetWorld() || AimDirection.ContainsNaN()
		|| AimDirection.IsNearlyZero() || !FMath::IsFinite(CollisionRadius) || CollisionRadius <= 0.0f
		|| !FMath::IsFinite(MaxSpeed) || MaxSpeed < 0.0f) { return false; }
	FVector Eyes;
	FRotator EyeRotation;
	Avatar->GetActorEyesViewPoint(Eyes, EyeRotation);
	const FRotator Aim = AimDirection.GetSafeNormal().Rotation();
	Location = Eyes + Aim.RotateVector(SpawnOffset);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NF_ComposedThrow), false, Avatar);
	if (GetOwner() && GetOwner() != Avatar) { Params.AddIgnoredActor(GetOwner()); }
	FHitResult Hit;
	const FVector AimEnd = Eyes + Aim.Vector() * AimDistance;
	const FVector AimPoint = Avatar->GetWorld()->LineTraceSingleByChannel(Hit, Eyes, AimEnd, ECC_Visibility, Params) ? Hit.ImpactPoint : AimEnd;
	FRotator Rotation = (AimPoint - Location).Rotation();
	Rotation.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch) + ThrowAngleOffset, -80.0f, 80.0f);
	Velocity = Rotation.Vector() * (MaxSpeed > 0.0f ? FMath::Min(ThrowSpeed, MaxSpeed) : ThrowSpeed);
	return !Avatar->GetWorld()->SweepSingleByChannel(Hit, Eyes, Location, FQuat::Identity,
		ECC_Visibility, FCollisionShape::MakeSphere(CollisionRadius), Params);
}

bool UNF_ProjectileLaunchComponent::PrepareLaunch(AActor* Avatar, FVector AimDirection)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !Collision.IsValid() || !Movement.IsValid()) { return false; }
	FVector Location;
	if (!CalculateLaunch(Avatar, AimDirection, GetCollisionRadius(Collision.Get()), Movement->MaxSpeed, Location, InitialVelocity)) { return false; }
	const FQuat Rotation = InitialVelocity.Rotation().Quaternion()
		* (bUseLaunchRotationOffset ? LaunchRotationOffset.Quaternion() : FQuat::Identity);
	GetOwner()->SetActorLocationAndRotation(Location, Rotation);
	bPrepared = true;
	return true;
}

bool UNF_ProjectileLaunchComponent::Launch(AActor* Avatar)
{
	if (!bPrepared || !GetOwner() || !GetOwner()->HasAuthority() || !Collision.IsValid() || !Movement.IsValid()) { return false; }
	if (IsValid(Avatar)) { Collision->IgnoreActorWhenMoving(Avatar, true); }
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Movement->SetUpdatedComponent(Collision.Get());
	if (bUseLaunchRotationOffset) { Movement->bRotationFollowsVelocity = false; }
	Movement->Velocity = InitialVelocity;
	Movement->UpdateComponentVelocity();
	Movement->Activate(true);
	StartFlightRotation();
	return true;
}

void UNF_ProjectileLaunchComponent::StopProjectile()
{
	StopFlightRotation();
	if (Movement.IsValid())
	{
		Movement->StopMovementImmediately();
		Movement->SetUpdatedComponent(nullptr);
		Movement->Deactivate();
	}
	if (Collision.IsValid()) { Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
}
