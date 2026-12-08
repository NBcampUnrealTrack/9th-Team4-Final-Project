#include "NF_WeaponBase.h"
#include "GamePlay/Skill/Execution/Deployment/NF_TeamBarrierComponent.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Core/Audio/NF_SoundLibrary.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"
#include "Components/SceneComponent.h"
#include "Components/CapsuleComponent.h"
#include "GamePlay/Armor/Data/NF_ArmorTypes.h"
#include "Components/StaticMeshComponent.h"
#include "GamePlay/Weapons/Data/NF_WeaponDataAsset.h"
#include "GamePlay/Weapons/Combat/NF_WeaponProjectile.h"
#include "Player/Character/Component/NF_WeaponComponent.h"
#include "GamePlay/Weapons/Combat/NF_WeaponDamageLibrary.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "DrawDebugHelpers.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Common/Component/NF_InteractionPopUpComponent.h"

ANF_WeaponBase::ANF_WeaponBase()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicateMovement(true);

	WeaponMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	SetRootComponent(WeaponMeshComponent);
	WeaponMeshComponent->SetRelativeScale3D(FVector(1.0f));
	WeaponMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	ReloadPopUpComponent =	CreateDefaultSubobject<UNF_InteractionPopUpComponent>(TEXT("ReloadPopUp"));
	ReloadPopUpComponent->SetupAttachment(WeaponMeshComponent);
	ReloadPopUpComponent->SetRelativeLocation(FVector(0.0f, 20.0f, 20.0f));
}

void ANF_WeaponBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyWeaponAppearance();
}

void ANF_WeaponBase::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ApplyWeaponAppearance();
}

void ANF_WeaponBase::ApplyWeaponAppearance()
{
	if (IsValid(WeaponMeshComponent) == false || IsValid(WeaponData) == false || 
		IsValid(WeaponData->WeaponMesh) == false)
	{
		return;
	}

	WeaponMeshComponent->SetStaticMesh(WeaponData->WeaponMesh);
	WeaponMeshComponent->EmptyOverrideMaterials();
	const int32 SlotCount = FMath::Min(WeaponMeshComponent->GetNumMaterials(), WeaponData->WeaponMaterials.Num());
	for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
	{
		if (UMaterialInterface* Material = WeaponData->WeaponMaterials[SlotIndex].Get(); IsValid(Material))
		{
			WeaponMeshComponent->SetMaterial(SlotIndex, Material);
		}
	}
}

void ANF_WeaponBase::BeginPlay()
{
	Super::BeginPlay();
	
	if (HasAuthority() && IsValid(WeaponData))
	{
		SetCurrentAmmo(WeaponData->MagazineSize);
	}
}

bool ANF_WeaponBase::ApplyBuildWeaponData(UNF_WeaponDataAsset* NewData)
{
	if (!HasAuthority() || !IsValid(NewData) || NewData->ItemType != ENF_ItemType::Weapon ||
		!NewData->WeaponClass || !IsA(NewData->WeaponClass.Get()) ||
		NewData->WeaponType == ENF_WeaponType::None) return false;
	if (IsValid(WeaponData) && WeaponData->WeaponType != ENF_WeaponType::None &&
		WeaponData->WeaponType != NewData->WeaponType) return false;
	// 같은 데이터 애셋 재적용 시 탄창을 채우지 않음.
	if (WeaponData == NewData) return true;

	if (AActor* WeaponOwner = GetOwner())
	{
		if (auto* Weapons = WeaponOwner->FindComponentByClass<UNF_WeaponComponent>())
		{
			if (Weapons->GetEquippedWeapon() == this)
			{
				Weapons->StopFire();
				Weapons->StopZoom();
			}
		}
	}
	CancelReload();
	CancelPendingShots();
	WeaponData = NewData;
	LastFireTime = -1.e30;
	FiringSpread = FNF_WeaponSpreadState();
	SetCurrentAmmo(FMath::Max(0, NewData->MagazineSize));
	OnRep_WeaponData();
	ForceNetUpdate();
	return true;
}

void ANF_WeaponBase::RefreshEquippedPresentation()
{
	if (AActor* WeaponOwner = GetOwner())
	{
		if (auto* Weapons = WeaponOwner->FindComponentByClass<UNF_WeaponComponent>())
			Weapons->RefreshWeaponDataPresentation(this);
	}
}

void ANF_WeaponBase::OnRep_WeaponData()
{
	ApplyWeaponAppearance();
	RefreshEquippedPresentation();
	OnWeaponDataChanged.Broadcast();
}

void ANF_WeaponBase::OnRep_Owner()
{
	Super::OnRep_Owner();
	RefreshEquippedPresentation();
}

void ANF_WeaponBase::StartFire()
{
	if (GetOwner())
	{
		if (auto* Weapons = GetOwner()->FindComponentByClass<UNF_WeaponComponent>())
		{
			Weapons->StartFire();
		}
	}
}

void ANF_WeaponBase::StopFire()
{
	if (GetOwner())
	{
		if (auto* Weapons = GetOwner()->FindComponentByClass<UNF_WeaponComponent>())
		{
			Weapons->StopFire();
		}
	}
}

void ANF_WeaponBase::PlayEmptyFireSound()
{
	if (!HasAuthority() || CurrentAmmo > 0 || bIsReloading ||
		!IsValid(WeaponData) || WeaponData->EmptyFireSound == nullptr)
	{
		return;
	}

	AActor* Shooter = GetInstigator();
	if (!IsValid(Shooter))
	{
		Shooter = GetOwner();
	}
	if (!IsValid(Shooter))
	{
		return;
	}

	FVector SoundLocation = GetActorLocation();
	if (IsValid(WeaponMeshComponent) && WeaponMeshComponent->DoesSocketExist(GetMuzzleSocketName()))
	{
		SoundLocation = WeaponMeshComponent->GetSocketLocation(GetMuzzleSocketName());
	}

	// 일반 발사음과 동일하게 각 클라이언트의 AudioSubsystem::PlaySFXAtLocation으로 재생한다.
	UNF_SoundLibrary::PlaySoundForAll(Shooter, WeaponData->EmptyFireSound.Get(), SoundLocation);
}

bool ANF_WeaponBase::CanFire() const
{
	if (IsValid(WeaponData) == false || WeaponData->ProjectileClass == nullptr)
		return false;
	
	if (CurrentAmmo <= 0 || bIsReloading)
		return false;
	
	return true;
}

float ANF_WeaponBase::GetRemainingFireDelay() const
{
	float RemainingFireDelay = 0.f;
	
	if (GetWorld())
	{
		RemainingFireDelay = 
			static_cast<float>(FMath::Max(0.0, LastFireTime + GetFireInterval() - GetWorld()->GetTimeSeconds()));
	}
	
	return RemainingFireDelay;
}

double ANF_WeaponBase::GetSpreadServerTime() const
{
	const UWorld* World = GetWorld();
	if (!World) return 0.0;
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

float ANF_WeaponBase::GetCurrentSpreadFraction() const
{
	return IsValid(WeaponData)
		? FiringSpread.GetFraction(GetSpreadServerTime(), WeaponData->SpreadRecoverySpeed) : 0.f;
}

FName ANF_WeaponBase::GetMuzzleSocketName() const
{
	return IsValid(WeaponData) ? WeaponData->MuzzleSocketName : GetDefault<UNF_WeaponDataAsset>()->MuzzleSocketName;
}

FName ANF_WeaponBase::GetScopeSocketName() const
{
	return IsValid(WeaponData) ? WeaponData->ScopeSocketName : GetDefault<UNF_WeaponDataAsset>()->ScopeSocketName;
}

bool ANF_WeaponBase::ResolveAimPoint(FVector& AimPoint, FHitResult& AimHit, bool bDrawDebug) const
{
	AimPoint = FVector::ZeroVector;
	AimHit = FHitResult();
	if (!GetWorld()) return false;
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	
	if (OwnerPawn == nullptr)
	{
		return false;
	}
	
	const AController* Controller = Cast<AController>(OwnerPawn->GetController());
	
	if (Controller == nullptr)
	{
		return false;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector ViewDirection = ViewRotation.Vector();

	// 총구를 카메라 시선 위로 투영한 지점에서 트레이스 시작
	FVector TraceStart = ViewLocation;
	if (IsValid(WeaponData))
	{
		const UNF_WeaponComponent* WeaponComponent = OwnerPawn->FindComponentByClass<UNF_WeaponComponent>();
		if (WeaponComponent && WeaponComponent->GetEquippedWeapon() == this &&
			IsValid(WeaponMeshComponent) && WeaponMeshComponent->DoesSocketExist(GetMuzzleSocketName()))
		{
			const FVector MuzzleLocation = WeaponMeshComponent->GetSocketLocation(GetMuzzleSocketName());
			TraceStart += ViewDirection * FVector::DotProduct(MuzzleLocation - ViewLocation, ViewDirection);
		}
	}
	const float AimTraceDistance = IsValid(WeaponData)
		? WeaponData->AimTraceDistance : GetDefault<UNF_WeaponDataAsset>()->AimTraceDistance;
	const FVector TraceEnd = TraceStart + ViewDirection * FMath::Max(AimTraceDistance, 1.f);

	const float AimTraceRadius = IsValid(WeaponData) ? FMath::Max(WeaponData->AimTraceRadius, 0.f) : 0.f;
	constexpr float DebugDuration = 3.f;

	TArray<AActor*> ActorsToIgnore;
	ActorsToIgnore.Append(UNF_TeamBarrierComponent::GetFriendlyBarriers(this));
	ActorsToIgnore.AddUnique(GetOwner());
	ActorsToIgnore.AddUnique(GetInstigator());

	FHitResult Hit;
	bool bHit = UKismetSystemLibrary::SphereTraceSingle(
		this,
		TraceStart, TraceEnd,
		AimTraceRadius,
		UEngineTypes::ConvertToTraceType(ECC_Visibility),
		false,                          // bTraceComplex
		ActorsToIgnore,
		// (bDrawDebug ? EDrawDebugTrace::ForDuration : EDrawDebugTrace::None),
		EDrawDebugTrace::None,
		Hit,
		true,                           // bIgnoreSelf
		FLinearColor::Green,            // 충돌 전 구간
		FLinearColor::Red,              // 충돌 이후 구간
		DebugDuration);

	// 시작 지점이 이미 겹쳐 있으면 ImpactPoint를 신뢰할 수 없으므로 라인 트레이스로 대체
	if (bHit && Hit.bStartPenetrating)
	{
		bHit = UKismetSystemLibrary::LineTraceSingle(
			this, TraceStart, TraceEnd,
			UEngineTypes::ConvertToTraceType(ECC_Visibility),
			// false, ActorsToIgnore, (bDrawDebug ? EDrawDebugTrace::ForDuration : EDrawDebugTrace::None), Hit, true,
			false, ActorsToIgnore, EDrawDebugTrace::None, Hit, true,
			FLinearColor::Green, FLinearColor::Red, DebugDuration);
	}

	AimPoint = bHit ? Hit.ImpactPoint : TraceEnd;
	AimHit = Hit;
	// if (bDrawDebug)
	// 	DrawDebugSphere(GetWorld(), ViewLocation, 8.f, 12, FColor::Blue, false, DebugDuration);
	return true;
}

FVector ANF_WeaponBase::GetFireDirection(const FTransform& MuzzleTransform) const
{
	FVector AimPoint;
	FHitResult AimHit;
	if (!ResolveAimPoint(AimPoint, AimHit, true))
		return MuzzleTransform.GetRotation().GetForwardVector();
	const FVector MuzzleLocation = MuzzleTransform.GetLocation();
	// DrawDebugSphere(GetWorld(), MuzzleLocation, 8.f, 12, FColor::Yellow, false, 3.f);
	// DrawDebugSphere(GetWorld(), AimPoint, 10.f, 12,
	// 	AimHit.bBlockingHit ? FColor::Red : FColor::White, false, 3.f);
	// DrawDebugLine(GetWorld(), MuzzleLocation, AimPoint, FColor::Cyan, false, 3.f, 0, 2.f);
	return (AimPoint - MuzzleLocation).GetSafeNormal();
}

bool ANF_WeaponBase::QueryShotObstruction(FVector& BlockedLocation) const
{
	BlockedLocation = FVector::ZeroVector;
	if (!GetWorld() || !IsValid(WeaponMeshComponent) || !IsValid(WeaponData) || !WeaponData->ProjectileClass)
		return false;
	if (!WeaponMeshComponent->DoesSocketExist(GetMuzzleSocketName())) return false;

	FVector AimPoint;
	FHitResult AimHit;
	if (!ResolveAimPoint(AimPoint, AimHit)) return false;

	const ANF_WeaponProjectile* ProjectileDefaults = WeaponData->ProjectileClass.GetDefaultObject();
	const UCapsuleComponent* Capsule = ProjectileDefaults->FindComponentByClass<UCapsuleComponent>();
	if (!Capsule) return false;
	const FVector MuzzleLocation = WeaponMeshComponent->GetSocketLocation(GetMuzzleSocketName());
	const FQuat Rotation = (AimPoint - MuzzleLocation).ToOrientationQuat();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(
		Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WeaponShotObstruction), false, this);
	UNF_TeamBarrierComponent::AddFriendlyBarriersToQuery(this, Params);
	Params.AddIgnoredActor(GetOwner());
	Params.AddIgnoredActor(GetInstigator());
	Params.bFindInitialOverlaps = true;
	// Projectile BeginPlay의 응답과 동일하게 설정한다 (CDO 응답은 다를 수 있다).
	FCollisionResponseParams Responses(ECR_Block);
	Responses.CollisionResponse.SetResponse(NF_WeaponProjectileChannel, ECR_Ignore);
	FHitResult Hit;
	if (!GetWorld()->SweepSingleByChannel(Hit, MuzzleLocation, AimPoint, Rotation,
		NF_WeaponProjectileChannel, Shape, Params, Responses)) return false;

	// 시작점 관통은 조준 대상 액터와 같더라도 총구 위치에 표시한다.
	if (Hit.bStartPenetrating)
	{
		BlockedLocation = MuzzleLocation;
		return true;
	}
	if (Hit.GetActor() == AimHit.GetActor()) return false;
	BlockedLocation = Hit.ImpactPoint;
	return true;
}

bool ANF_WeaponBase::FireProjectile()
{
	if (HasAuthority() == false)
		return false;
	
	if (CanFire() == false)
		return false;
	
	if (GetRemainingFireDelay() > 0.f)
		return false;

	return SpawnShotProjectiles(CurrentAmmo == 1, 1);
}

bool ANF_WeaponBase::SpawnShotProjectiles(bool bLastRound, int32 AmmoCost)
{
	if (!HasAuthority() || !GetWorld() || !IsValid(WeaponMeshComponent) ||
		!IsValid(WeaponData) || !WeaponData->ProjectileClass || bIsReloading)
	{
		return false;
	}

	const FTransform MuzzleTransform = WeaponMeshComponent->GetSocketTransform(GetMuzzleSocketName(),
			RTS_World);
	const FVector Forward = GetFireDirection(MuzzleTransform);

	const int32 PelletCount = WeaponData->ProjectilesPerShot;
	AActor* Shooter = IsValid(GetInstigator()) ? GetInstigator() : GetOwner();
	
	const float ShotDamage = UNF_WeaponDamageLibrary::CalculateShotDamage(
		Shooter, WeaponData->Damage, bLastRound);
	const double ShotServerTime = GetSpreadServerTime();
	
	float ShotSpreadFraction = FiringSpread.GetFraction(ShotServerTime, WeaponData->SpreadRecoverySpeed);
	const float PostShotSpreadFraction = FiringSpread.GetShotFraction(ShotServerTime,
		WeaponData->SpreadRecoverySpeed, WeaponData->SpreadPerShot);
	bool bIsZooming = false;
	if (IsValid(Shooter))
	{
		const UNF_WeaponComponent* WeaponComponent = Shooter->FindComponentByClass<UNF_WeaponComponent>();
		if (IsValid(WeaponComponent))
		{
			bIsZooming = WeaponComponent->IsZooming();
		}
	}

	// 산탄총에만 첫 발에 탄 퍼짐 적용, 이외 총들은 첫 발에 탄 퍼짐 비적용
	float BaseSpreadDegrees = 0.f;
	if (WeaponData->WeaponType == ENF_WeaponType::SG || ShotSpreadFraction > 0.f)
	{
		BaseSpreadDegrees = FMath::Max(0.f, WeaponData->SpreadAngleDegrees);
	}
	float SpreadRadians = FMath::DegreesToRadians(FMath::Clamp(
		BaseSpreadDegrees
		+ FMath::Max(0.f, WeaponData->MaxFiringSpreadAngleDegrees) * ShotSpreadFraction, 0.f, 90.f));
	// GAS의 서버 줌 상태를 기준으로 무기별 조준 배율을 적용한다. 산탄총은 기존 퍼짐을 유지한다.
	if (bIsZooming && WeaponData->WeaponType != ENF_WeaponType::SG)
	{
		SpreadRadians *= FMath::Clamp(WeaponData->AimSpreadMultiplier, 0.f, 1.f);
	}
	TArray<ANF_WeaponProjectile*, TInlineAllocator<64>> SpawnedProjectiles;
	TArray<FVector_NetQuantizeNormal> ShotDirections;

	for (int32 Index = 0; Index < PelletCount; ++Index)
	{
		FTransform SpawnTransform = MuzzleTransform;
		SpawnTransform.SetRotation(Forward.ToOrientationQuat());
		if (SpreadRadians > 0.f)
		{
			SpawnTransform.SetRotation(FMath::VRandCone(Forward, SpreadRadians).ToOrientationQuat());
		}

		ANF_WeaponProjectile* Projectile = GetWorld()->SpawnActorDeferred<ANF_WeaponProjectile>(
			WeaponData->ProjectileClass, SpawnTransform, GetOwner(), GetInstigator(),
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (IsValid(Projectile) == false)
			continue;

		for (ANF_WeaponProjectile* OtherProjectile : SpawnedProjectiles)
		{
			Projectile->IgnoreProjectile(OtherProjectile);
			OtherProjectile->IgnoreProjectile(Projectile);
		}

		Projectile->InitializeProjectile(WeaponData->ProjectileSpeed, ShotDamage, WeaponData);
		Projectile->FinishSpawning(SpawnTransform);
		SpawnedProjectiles.Add(Projectile);
		ShotDirections.Emplace(SpawnTransform.GetRotation().GetForwardVector());
		
		// 발사체를 Spawn한 직후, 생성된 발사체의 실제 위치 표시
		// DrawDebugSphere(
		// 	GetWorld(), Projectile->GetActorLocation(), 10.f, 12,
		// 	FColor::Yellow, false, 3.f);
	}

	if (SpawnedProjectiles.IsEmpty())
		return false;

	MulticastPlayProjectiles(WeaponData, MuzzleTransform, ShotDirections, WeaponData->ProjectileSpeed);

	LastFireTime = GetWorld()->GetTimeSeconds();

	FiringSpread.Fraction = PostShotSpreadFraction;
	FiringSpread.ServerTime = ShotServerTime;
	ForceNetUpdate();
	if (AmmoCost > 0)
	{
		SetCurrentAmmo(FMath::Max(0, CurrentAmmo - AmmoCost));
	}
	if (IsValid(Shooter))
	{
		// 산탄의 펠릿 수와 무관하게 성공한 발사당 한 번만 전송한다.
		// 현재 장착 무기를 다시 조회하지 않도록 발사 시점의 데이터를 담는다.
		if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Shooter))
		{
			FGameplayCueParameters Parameters;
			Parameters.Instigator = Shooter;
			Parameters.EffectCauser = this;
			Parameters.SourceObject = WeaponData;
			Parameters.Location = MuzzleTransform.GetLocation();
			Parameters.Normal = MuzzleTransform.GetRotation().GetForwardVector();
			Parameters.bReplicateLocationWhenUsingMinimalRepProxy = true;
			ASC->ExecuteGameplayCue(NFGameplayCueTags::GameplayCue_Weapon_Fire, Parameters);
		}

		if (auto* Weapons = Shooter->FindComponentByClass<UNF_WeaponComponent>())
		{
			Weapons->OnShotFired.Broadcast(Shooter, this, bLastRound);
		}
	}
	return true;
}

void ANF_WeaponBase::MulticastPlayProjectiles_Implementation(UNF_WeaponDataAsset* ShotData,
	const FTransform& MuzzleTransform, const TArray<FVector_NetQuantizeNormal>& Directions, float ShotSpeed)
{
	if (GetNetMode() == NM_DedicatedServer || !IsValid(ShotData) || !ShotData->ProjectileClass)
		return;

	for (const FVector_NetQuantizeNormal& Direction : Directions)
	{
		FTransform SpawnTransform = MuzzleTransform;
		SpawnTransform.SetRotation(FVector(Direction).ToOrientationQuat());
		auto* Projectile = GetWorld()->SpawnActorDeferred<ANF_WeaponProjectile>(
			ShotData->ProjectileClass, SpawnTransform, GetOwner(), GetInstigator(),
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!IsValid(Projectile)) continue;
		Projectile->InitializeCosmeticProjectile(ShotSpeed);
		Projectile->FinishSpawning(SpawnTransform);
	}
}

void ANF_WeaponBase::Reload()
{
	if (GetOwner())
	{
		if (auto* Weapons = GetOwner()->FindComponentByClass<UNF_WeaponComponent>())
		{
			if (Weapons->GetEquippedWeapon() == this) Weapons->Reload();
		}
	}
}

bool ANF_WeaponBase::CanReload() const
{
	bool bCanReload = false;
	
	if (IsValid(WeaponData) && bIsReloading == false && CurrentAmmo < WeaponData->MagazineSize)
		bCanReload = true;
	
	return bCanReload;
}

void ANF_WeaponBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelPendingShots();
	CancelReload();
	Super::EndPlay(EndPlayReason);
}

void ANF_WeaponBase::CancelReload()
{
	if (HasAuthority() == false)
		return;

	if (GetOwner())
	{
		if (auto* Weapons = GetOwner()->FindComponentByClass<UNF_WeaponComponent>())
		{
			if (Weapons->GetEquippedWeapon() == this) Weapons->CancelReload();
		}
	}
	bIsReloading = false;
	ForceNetUpdate();
}

void ANF_WeaponBase::FinishReload()
{
	if (!HasAuthority() || !bIsReloading) return;
	bIsReloading = false;
	
	if (IsValid(WeaponData))
	{
		SetCurrentAmmo(FMath::Max(0, WeaponData->MagazineSize));
	}
	ForceNetUpdate();
}

void ANF_WeaponBase::SetRecoilMultiplier(float NewMultiplier)
{
	if (!HasAuthority() || !FMath::IsFinite(NewMultiplier))
		return;

	const float ClampedMultiplier = FMath::Max(0.f, NewMultiplier);
	if (RecoilMultiplier == ClampedMultiplier)
		return;

	RecoilMultiplier = ClampedMultiplier;
	ForceNetUpdate();
}

void ANF_WeaponBase::SetCurrentAmmo(int32 NewAmmo)
{
	if (CurrentAmmo == NewAmmo) return;
	CurrentAmmo = NewAmmo;
	OnCurrentAmmoChanged.Broadcast(CurrentAmmo);
}

void ANF_WeaponBase::OnRep_CurrentAmmo()
{
	OnCurrentAmmoChanged.Broadcast(CurrentAmmo);
}

float ANF_WeaponBase::GetFireInterval() const
{
	float FireInterval = 0.2f;
	
	if (IsValid(WeaponData))
	{
		FireInterval = 60.f / FMath::Max(WeaponData->RoundsPerMinute, 1.f); 
	}
	
	return FireInterval;
}

void ANF_WeaponBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_WeaponBase, CurrentAmmo);
	DOREPLIFETIME(ANF_WeaponBase, WeaponData);
	DOREPLIFETIME(ANF_WeaponBase, bIsReloading);
	DOREPLIFETIME(ANF_WeaponBase, RecoilMultiplier);
	DOREPLIFETIME_CONDITION(ANF_WeaponBase, FiringSpread, COND_OwnerOnly);
}
