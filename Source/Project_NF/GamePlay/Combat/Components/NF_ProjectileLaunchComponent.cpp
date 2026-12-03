#include "GamePlay/Combat/Components/NF_ProjectileLaunchComponent.h"
#include "GamePlay/Combat/Components/NF_TeamBarrierComponent.h"
#include "Components/SphereComponent.h"
#include "Components/BoxComponent.h"
#include "Components/ShapeComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "HAL/IConsoleManager.h"
#include "DrawDebugHelpers.h"
#include "Project_NF.h"
#include "TimerManager.h"
#include "GamePlay/Combat/Components/NF_DetonationComponent.h"

namespace
{
	TAutoConsoleVariable<int32> CVarProjectileTransformDebug(TEXT("nf.Skill.ProjectileDebug"), 0,
		TEXT("Log projectile collision/mesh transforms at configuration, launch and stop. 0: off, 1: on."));
}

void UNF_ProjectileLaunchComponent::LogProjectileTransforms(const TCHAR* Stage) const
{
	if (CVarProjectileTransformDebug.GetValueOnGameThread() == 0 || !GetOwner()) { return; }
	const auto* Owner = GetOwner();
	const auto* Shape = Collision.Get();
	const auto* Move = Movement.Get();
	UE_LOG(LogProject_NF, Warning, TEXT("[ProjectileDiag] Stage=%s Actor=%s NetMode=%d Authority=%d Root=%s Collision=%s CollisionPos=%s Updated=%s Active=%d Gravity=%.2f Velocity=%s"),
		Stage, *Owner->GetName(), static_cast<int32>(GetNetMode()), Owner->HasAuthority(), *GetNameSafe(Owner->GetRootComponent()),
		*GetNameSafe(Shape), Shape ? *Shape->GetComponentLocation().ToString() : TEXT("None"),
		Move ? *GetNameSafe(Move->UpdatedComponent) : TEXT("None"), Move && Move->IsActive(),
		Move ? Move->ProjectileGravityScale : 0.f, Move ? *Move->Velocity.ToString() : TEXT("None"));
	TArray<UStaticMeshComponent*> Meshes;
	Owner->GetComponents(Meshes);
	for (const auto* Mesh : Meshes)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ProjectileDiag] Actor=%s Mesh=%s Parent=%s Pos=%s Relative=%s BoundsCenter=%s AbsoluteLocation=%d Physics=%d AttachedToCollision=%d"),
			*Owner->GetName(), *Mesh->GetName(), *GetNameSafe(Mesh->GetAttachParent()), *Mesh->GetComponentLocation().ToString(),
			*Mesh->GetRelativeLocation().ToString(), *Mesh->Bounds.Origin.ToString(), Mesh->IsUsingAbsoluteLocation(),
			Mesh->IsSimulatingPhysics(), Shape && Mesh->IsAttachedTo(Shape));
		if (Shape && GetNetMode() != NM_DedicatedServer)
		{
			DrawDebugLine(GetWorld(), Shape->GetComponentLocation(), Mesh->Bounds.Origin, FColor::Yellow, false, 3.f, 0, 1.f);
			DrawDebugSphere(GetWorld(), Shape->GetComponentLocation(), 3.f, 12, FColor::Red, false, 3.f);
		}
	}
}

void UNF_ProjectileLaunchComponent::HandleProjectileStopped(const FHitResult& Hit)
{
	// 바운스가 꺼져 있어도 정지 후 물리로 전환해 낙하와 회전을 계속한다.
	QueueImpactPhysics(Hit, FVector::ZeroVector);
	LogProjectileTransforms(TEXT("Stopped"));
	if (CVarProjectileTransformDebug.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ProjectileDiag] StopHit Actor=%s Component=%s Location=%s Impact=%s Normal=%s"),
			*GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()), *Hit.Location.ToString(),
			*Hit.ImpactPoint.ToString(), *Hit.ImpactNormal.ToString());
	}
}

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
	DOREPLIFETIME(UNF_ProjectileLaunchComponent, bImpactPhysicsActive);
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

void UNF_ProjectileLaunchComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(ImpactPhysicsTimer); }
	Super::EndPlay(Reason);
}

void UNF_ProjectileLaunchComponent::HandleProjectileBounce(const FHitResult& Hit, const FVector& ImpactVelocity)
{
	// 바운스 이벤트는 반사 속도 계산 후 호출된다. 반사와 마찰이 반영된 속도를 보존한다.
	QueueImpactPhysics(Hit, Movement.IsValid() ? Movement->Velocity : FVector::ZeroVector);
}

void UNF_ProjectileLaunchComponent::QueueImpactPhysics(const FHitResult& Hit, FVector Velocity)
{
	AActor* Owner = GetOwner();
	if (!bSimulatePhysicsAfterImpact || !bPrepared || bImpactPhysicsActive || bImpactPhysicsPending
		|| !IsValid(Owner) || !Owner->HasAuthority() || Owner->IsActorBeingDestroyed() || !GetWorld()
		|| !Hit.bBlockingHit || Hit.GetActor() == Owner || Hit.GetActor() == Owner->GetInstigator()
		|| Velocity.ContainsNaN()) { return; }
	const auto* Detonation = Owner->FindComponentByClass<UNF_DetonationComponent>();
	if (Detonation && !Detonation->AllowsPhysicsAfterImpact()) { return; }
	bImpactPhysicsPending = true;
	ImpactLinearVelocity = Velocity;
	// 충돌 처리 중 물리를 켜면 ProjectileMovement의 후속 속도/정지 처리와 충돌한다.
	ImpactPhysicsTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &ThisClass::StartImpactPhysics);
}

void UNF_ProjectileLaunchComponent::StartImpactPhysics()
{
	bImpactPhysicsPending = false;
	AActor* Owner = GetOwner();
	if (!bPrepared || bImpactPhysicsActive || !IsValid(Owner) || !Owner->HasAuthority()
		|| Owner->IsActorBeingDestroyed() || !Collision.IsValid() || !Movement.IsValid()) { return; }
	const auto* Detonation = Owner->FindComponentByClass<UNF_DetonationComponent>();
	if (Detonation && !Detonation->AllowsPhysicsAfterImpact()) { return; }
	Movement->StopMovementImmediately();
	Movement->SetUpdatedComponent(nullptr);
	Movement->Deactivate();
	StopFlightRotation();
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Collision->SetEnableGravity(true);
	Collision->SetSimulatePhysics(true);
	if (!Collision->IsSimulatingPhysics())
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ProjectilePhysics] Physics handoff failed Actor=%s Collision=%s"), *Owner->GetName(), *Collision->GetName());
		Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Movement->SetUpdatedComponent(Collision.Get());
		Movement->Velocity = ImpactLinearVelocity;
		Movement->Activate(true);
		return;
	}
	bImpactPhysicsActive = true;
	Collision->SetPhysicsLinearVelocity(ImpactLinearVelocity);
	Collision->SetPhysicsAngularVelocityInDegrees(Collision->GetComponentQuat().RotateVector(ImpactAngularVelocity));
	Collision->WakeAllRigidBodies();
	Owner->FlushNetDormancy();
	Owner->ForceNetUpdate();
	LogProjectileTransforms(TEXT("ImpactPhysics"));
}

void UNF_ProjectileLaunchComponent::OnRep_ImpactPhysics()
{
	if (!Collision.IsValid()) { return; }
	if (bImpactPhysicsActive)
	{
		if (Movement.IsValid()) { Movement->SetUpdatedComponent(nullptr); Movement->Deactivate(); }
		Collision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Collision->SetEnableGravity(true);
		// 위치·속도와 물리 활성 상태는 액터의 ReplicatedMovement가 동기화한다.
	}
	else
	{
		Collision->SetSimulatePhysics(false);
		Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	OnRep_FlightRotation();
}

void UNF_ProjectileLaunchComponent::OnRep_FlightRotation()
{
	if (GetNetMode() == NM_DedicatedServer) { return; }
	const bool bSpin = bRotateDuringFlight && FlightRotationState.bActive && !bImpactPhysicsActive && ResolveFlightRotationMesh();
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
	const auto* Detonation = GetOwner() ? GetOwner()->FindComponentByClass<UNF_DetonationComponent>() : nullptr;
	if (bSimulatePhysicsAfterImpact && Detonation && !Detonation->AllowsPhysicsAfterImpact()) { return false; }
	return FMath::IsFinite(ThrowSpeed) && ThrowSpeed > 0.0f && FMath::IsFinite(ThrowAngleOffset)
		&& FMath::Abs(ThrowAngleOffset) <= 80.0f && FMath::IsFinite(AimDistance) && AimDistance > 0.0f && !SpawnOffset.ContainsNaN()
		&& (!bUseLaunchRotationOffset || !LaunchRotationOffset.ContainsNaN())
		&& (!bRotateDuringFlight || !FlightRotationRate.ContainsNaN())
		&& (!bSimulatePhysicsAfterImpact || !ImpactAngularVelocity.ContainsNaN());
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
	// Capsule 등 다른 UShapeComponent도 허용한다. 발사 위치/프리뷰는 외접 구로
	// 보수적으로 검사하고, 실제 이동은 원래 충돌체를 그대로 사용한다.
	FTransform BoundsTransform = bTemplate ? FTransform::Identity : Shape->GetComponentTransform();
	if (bTemplate) { BoundsTransform.SetScale3D(Shape->GetRelativeScale3D()); }
	const FBoxSphereBounds Bounds = Shape->CalcBounds(BoundsTransform);
	return !Bounds.BoxExtent.ContainsNaN() && Bounds.BoxExtent.GetMin() > 0.f
		&& FMath::IsFinite(Bounds.SphereRadius) && Bounds.SphereRadius > 0.f
		? static_cast<float>(Bounds.SphereRadius) : 0.f;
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
	const auto* Detonation = Owner->FindComponentByClass<UNF_DetonationComponent>();
	if (bSimulatePhysicsAfterImpact && Detonation && !Detonation->AllowsPhysicsAfterImpact())
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ProjectilePhysics] Simulate Physics After Impact requires Fuse mode with Stick on Impact disabled. Actor=%s"), *Owner->GetName());
		return false;
	}
	Movement->Deactivate();
	Movement->StopMovementImmediately();
	Collision->SetMobility(EComponentMobility::Movable);
	// 클라이언트는 액터의 물리 복제가 도착하기 전에 물리 대응 충돌 모드를 준비한다.
	Collision->SetCollisionEnabled(!Owner->HasAuthority() && bSimulatePhysicsAfterImpact
		? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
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
	// 부모의 SceneRoot를 유지하면서 선택한 충돌체를 실제 이동 루트로 승격한다.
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
	Movement->OnProjectileStop.AddUniqueDynamic(this, &ThisClass::HandleProjectileStopped);
	Movement->OnProjectileBounce.AddUniqueDynamic(this, &ThisClass::HandleProjectileBounce);
	LogProjectileTransforms(TEXT("Configured"));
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
	UNF_TeamBarrierComponent::AddFriendlyBarriersToQuery(Avatar, Params);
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
	UNF_TeamBarrierComponent::RegisterProjectile(Collision.Get(), Avatar);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Movement->SetUpdatedComponent(Collision.Get());
	if (bUseLaunchRotationOffset) { Movement->bRotationFollowsVelocity = false; }
	Movement->Velocity = InitialVelocity;
	Movement->UpdateComponentVelocity();
	Movement->Activate(true);
	StartFlightRotation();
	LogProjectileTransforms(TEXT("Launched"));
	return true;
}

void UNF_ProjectileLaunchComponent::StopProjectile()
{
	bPrepared = false;
	bImpactPhysicsPending = false;
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(ImpactPhysicsTimer); }
	bImpactPhysicsActive = false;
	StopFlightRotation();
	if (Movement.IsValid())
	{
		Movement->StopMovementImmediately();
		Movement->SetUpdatedComponent(nullptr);
		Movement->Deactivate();
	}
	if (Collision.IsValid())
	{
		if (Collision->IsSimulatingPhysics())
		{
			Collision->SetPhysicsLinearVelocity(FVector::ZeroVector);
			Collision->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
			Collision->SetSimulatePhysics(false);
		}
		Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}
