#include "GamePlay/Combat/Components/NF_DetonationComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "Math/RotationMatrix.h"
#include "GamePlay/Combat/Components/NF_ProjectileLaunchComponent.h"
#include "Net/UnrealNetwork.h"
#include "GAS/Foundation/NF_AbilitySystemComponent.h"

UNF_DetonationComponent::UNF_DetonationComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UNF_DetonationComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNF_DetonationComponent, StuckWorldScale);
}

void UNF_DetonationComponent::BeginPlay()
{
	Super::BeginPlay();
	OnRep_StuckWorldScale();
}

void UNF_DetonationComponent::OnRep_StuckWorldScale()
{
	auto* Root = GetOwner() ? GetOwner()->GetRootComponent() : nullptr;
	if (!Root || StuckWorldScale.ContainsNaN() || StuckWorldScale.GetAbsMin() <= SMALL_NUMBER) { return; }
	// 위치/회전은 부모를 따르고, 크기만 월드 기준으로 유지한다.
	Root->SetAbsolute(Root->IsUsingAbsoluteLocation(), Root->IsUsingAbsoluteRotation(), true);
	Root->SetWorldScale3D(StuckWorldScale);
}
bool UNF_DetonationComponent::HasValidSettings() const
{
	return (Mode == ENF_DetonationMode::Fuse || Mode == ENF_DetonationMode::Impact || Mode == ENF_DetonationMode::FuseOrImpact)
		&& FMath::IsFinite(FuseTime) && FuseTime >= 0.01f && FMath::IsFinite(MaxLifetime) && MaxLifetime >= 0.01f
		&& (!bStickOnImpact || Mode == ENF_DetonationMode::Fuse)
		&& (!bStickOnImpact || !StickPositionOffset.ContainsNaN())
		&& (!bStickOnImpact || !bAlignToSurfaceOnStick || !StickRotationOffset.ContainsNaN());
}
float UNF_DetonationComponent::GetPreviewTime() const { return Mode == ENF_DetonationMode::Impact ? MaxLifetime : FuseTime; }
bool UNF_DetonationComponent::Arm(UPrimitiveComponent* Collision, bool bListenForCollision)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !GetWorld() || bDetonated || bArmed || !HasValidSettings()
		|| ((Mode != ENF_DetonationMode::Fuse || bStickOnImpact) && !IsValid(Collision))
		|| (bStickOnImpact && (!bListenForCollision || Collision != GetOwner()->GetRootComponent()
			|| !GetOwner()->FindComponentByClass<UProjectileMovementComponent>()))) { return false; }
	bArmed = true;
	if (bStickOnImpact) { SetIsReplicated(true); }
	bStuck = false;
	BoundCollision = Collision;
	if (bListenForCollision && Collision && (Mode != ENF_DetonationMode::Fuse || bStickOnImpact)) { Collision->OnComponentHit.AddDynamic(this, &UNF_DetonationComponent::HandleHit); }
	GetWorld()->GetTimerManager().SetTimer(DetonationTimer, this, &UNF_DetonationComponent::Detonate, GetPreviewTime(), false);
	return true;
}
void UNF_DetonationComponent::Detonate()
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !bArmed || bDetonated) { return; }
	bDetonated = true;
	Disarm();
	OnDetonated.Broadcast();
}
void UNF_DetonationComponent::HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner) || !Owner->HasAuthority() || !bArmed || bDetonated
		|| OtherActor == Owner->GetOwner() || OtherActor == Owner) { return; }
	if (bStickOnImpact)
	{
		if (OtherActor != Owner->GetInstigator()) { TryStick(OtherComponent, Hit); }
		return;
	}
	Detonate();
}

bool UNF_DetonationComponent::TryStick(UPrimitiveComponent* OtherComponent, const FHitResult& Hit)
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner) || !Owner->HasAuthority() || !bArmed || bStuck || bDetonated
		|| !IsValid(OtherComponent) || !BoundCollision.IsValid() || OtherComponent == BoundCollision.Get()
		|| OtherComponent->IsAttachedTo(Owner->GetRootComponent())) { return false; }
	auto* Movement = Owner->FindComponentByClass<UProjectileMovementComponent>();
	if (!Movement) { return false; }
	FQuat SurfaceRotation = FQuat::Identity;
	if (bAlignToSurfaceOnStick)
	{
		if (Hit.ImpactNormal.ContainsNaN() || Hit.ImpactNormal.IsNearlyZero()) { return false; }
		const FVector Forward = -Hit.ImpactNormal.GetSafeNormal();
		// 바닥/천장에서도 축이 평행하지 않은 기준을 사용한다.
		const FVector Up = FMath::Abs(Forward.Z) < 0.99f ? FVector::UpVector : FVector::ForwardVector;
		SurfaceRotation = FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat() * StickRotationOffset.Quaternion();
	}
	const FName Bone = OtherComponent->IsA<USkeletalMeshComponent>() && OtherComponent->DoesSocketExist(Hit.BoneName)
		? Hit.BoneName : NAME_None;
	auto* Root = Owner->GetRootComponent();
	if (!IsValid(Root)) { return false; }
	const FVector WorldScale = Root->GetComponentScale();
	if (WorldScale.ContainsNaN() || WorldScale.GetAbsMin() <= SMALL_NUMBER) { return false; }
	const bool bWasAbsoluteScale = Root->IsUsingAbsoluteScale();
	// 부착 전에 크기를 월드 기준으로 전환해 미세한 상대 스케일 생성을 방지한다.
	Root->SetAbsolute(Root->IsUsingAbsoluteLocation(), Root->IsUsingAbsoluteRotation(), true);
	Root->SetWorldScale3D(WorldScale);
	// 위치는 충돌 직후의 월드 위치를 유지한다. 일반 액터 부착 복제로 클라이언트도 부모를 따라간다.
	if (!Owner->AttachToComponent(OtherComponent, FAttachmentTransformRules::KeepWorldTransform, Bone))
	{
		Root->SetAbsolute(Root->IsUsingAbsoluteLocation(), Root->IsUsingAbsoluteRotation(), bWasAbsoluteScale);
		Root->SetWorldScale3D(WorldScale);
		return false;
	}
	if (!IsValid(Owner) || Owner->IsActorBeingDestroyed() || !bArmed || !BoundCollision.IsValid()) { return false; }
	StuckWorldScale = WorldScale;
	OnRep_StuckWorldScale();
	bStuck = true;
	// 바운스 처리 도중 호출돼도 UpdatedComponent를 비워 이후의 이동/재충돌을 중단한다.
	Movement->StopSimulating(Hit);
	if (IsValid(Movement)) { Movement->Deactivate(); }
	// StopSimulating의 외부 콜백에서 실행이 종료됐다면 타이머를 다시 켜지 않는다.
	if (!IsValid(Owner) || Owner->IsActorBeingDestroyed() || !bArmed || bDetonated || !BoundCollision.IsValid()) { return true; }
	BoundCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoundCollision->OnComponentHit.RemoveDynamic(this, &UNF_DetonationComponent::HandleHit);
	if (auto* Launch = Owner->FindComponentByClass<UNF_ProjectileLaunchComponent>()) { Launch->StopFlightRotation(); }
	// 이동과 충돌을 먼저 정지해 표면 정렬 회전이 덮어써지지 않게 한다.
	if (bAlignToSurfaceOnStick) { Owner->SetActorRotation(SurfaceRotation, ETeleportType::TeleportPhysics); }
	if (!StickPositionOffset.IsZero())
	{
		Owner->SetActorLocation(Owner->GetActorLocation() + Owner->GetActorQuat().RotateVector(StickPositionOffset),
			false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (!IsValid(Owner) || Owner->IsActorBeingDestroyed() || !bArmed || bDetonated) { return true; }
	if (bRestartFuseOnStick)
	{
		GetWorld()->GetTimerManager().SetTimer(DetonationTimer, this, &UNF_DetonationComponent::Detonate, FuseTime, false);
	}
	Owner->FlushNetDormancy();
	Owner->ForceNetUpdate();
	return true;
}
void UNF_DetonationComponent::Disarm()
{
	bArmed = false;
	if (auto* ASC = RemoteDetonationASC.Get()) { ASC->UnregisterRemoteDetonation(this); }
	RemoteDetonationASC.Reset();
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(DetonationTimer); }
	if (BoundCollision.IsValid()) { BoundCollision->OnComponentHit.RemoveDynamic(this, &UNF_DetonationComponent::HandleHit); }
	BoundCollision.Reset();
}
void UNF_DetonationComponent::PlayCosmetic(FVector Location, float Radius)
{
	if (GetNetMode() == NM_DedicatedServer || !GetWorld()) { return; }
	if (ExplosionEffect) { UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), ExplosionEffect, Location); }
	if (bDrawDebugRadius && Radius > 0.0f) { DrawDebugSphere(GetWorld(), Location, Radius, 32, FColor::Orange, false, 1.5f); }
}
void UNF_DetonationComponent::EndPlay(const EEndPlayReason::Type Reason) { Disarm(); Super::EndPlay(Reason); }
