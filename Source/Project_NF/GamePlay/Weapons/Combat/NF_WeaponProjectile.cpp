#include "NF_WeaponProjectile.h"
#include "GamePlay/Skill/Execution/Deployment/NF_TeamBarrierComponent.h"
#include "GamePlay/Weapons/Data/NF_WeaponProjectileHitType.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"
#include "GamePlay/Weapons/Data/NF_WeaponDataAsset.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_AttackType.h"
#include "Common/GAS/Tags/NFTag_Armor.h"
#include "Enemy/Boss/Character/NF_BossBase.h"
#include "Common/GAS/GEManager/Data/NF_PlayerGEDataAsset.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Player/Character/Component/NF_ArmorComponent.h"
#include "GamePlay/Armor/NF_ArmorBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Common/Data/HelperFunction/NF_DamageLibrary.h"
#include "GamePlay/Skill/Active/Search/Drone/NF_ReconDrone.h"
#include "Engine/DamageEvents.h"
#include "Player/Character/Component/NF_WeaponComponent.h"
#include "Player/Character/NF_Player.h"
#include "GameplayEffect.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"

ANF_WeaponProjectile::ANF_WeaponProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetReplicateMovement(false);

	CapsuleComponent = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CapsuleComponent"));
	SetRootComponent(CapsuleComponent);

	CapsuleComponent->InitCapsuleSize(5.f, 10.f);
	CapsuleComponent->bReturnMaterialOnMove = true;
	CapsuleComponent->SetCollisionObjectType(NF_WeaponProjectileChannel);
	CapsuleComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	CapsuleComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	CapsuleComponent->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CapsuleComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	CapsuleComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);

	CapsuleComponent->SetNotifyRigidBodyCollision(true);
	CapsuleComponent->OnComponentHit.AddDynamic(this, &ANF_WeaponProjectile::OnProjectileHit);

	StaticMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaticMeshComponent"));
	StaticMeshComponent->SetupAttachment(CapsuleComponent);
	StaticMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ProjectileMovementComponent = 
		CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovementComponent"));

	ProjectileMovementComponent->UpdatedComponent = CapsuleComponent;
	ProjectileMovementComponent->InitialSpeed = 5000.f;
	ProjectileMovementComponent->MaxSpeed = 5000.f;
	ProjectileMovementComponent->ProjectileGravityScale = 0.f;
	ProjectileMovementComponent->bRotationFollowsVelocity = true;

	InitialLifeSpan = 0.5f;
}

void ANF_WeaponProjectile::BeginPlay()
{
	Super::BeginPlay();

	if (!bCosmeticProjectile)
	{
		SetActorHiddenInGame(true);
	}

	if (HasAuthority() == false && !bCosmeticProjectile)
	{
		CapsuleComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ProjectileMovementComponent->Deactivate();
		SetLifeSpan(0.f);
		return;
	}

	CapsuleComponent->SetCollisionObjectType(NF_WeaponProjectileChannel);
	CapsuleComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	UNF_TeamBarrierComponent::RegisterProjectile(CapsuleComponent, this);
	CapsuleComponent->SetCollisionResponseToAllChannels(ECR_Block);
	CapsuleComponent->SetCollisionResponseToChannel(NF_WeaponProjectileChannel, ECR_Ignore);

	if (IsValid(GetOwner()))
	{
		CapsuleComponent->IgnoreActorWhenMoving(GetOwner(), true);
	}

	if (IsValid(GetInstigator()))
	{
		CapsuleComponent->IgnoreActorWhenMoving(GetInstigator(), true);
		
		//추가: 쏜 사람의 캡슐도 이 총알을 무시 → 걸을 때 자기 총알에 막히지 않음 (ShooterCharacter: 발사한 캐릭터)
		auto* ShooterCharacter = Cast<ACharacter>(GetInstigator());
		if (IsValid(ShooterCharacter) == true)
		{
			ShooterCharacter->GetCapsuleComponent()->IgnoreActorWhenMoving(this, true);
		}
	}
}

void ANF_WeaponProjectile::InitializeProjectile(float InSpeed, float InDamage, UNF_WeaponDataAsset* InWeaponData)
{
	// BP 기본값이 복제를 켜더라도 판정/연출 액터는 네트워크로 보내지 않는다.
	SetReplicates(false);
	SetReplicateMovement(false);
	ShotWeaponData = InWeaponData;
	ImpactDamage = FMath::Max(0.f, InDamage);

	if (IsValid(ProjectileMovementComponent))
	{
		const float ProjectileSpeed = FMath::Max(0.f, InSpeed);

		ProjectileMovementComponent->InitialSpeed = ProjectileSpeed;
		ProjectileMovementComponent->MaxSpeed = ProjectileSpeed;
		ProjectileMovementComponent->bInitialVelocityInLocalSpace = false;
		ProjectileMovementComponent->Velocity =
			GetActorForwardVector() * ProjectileSpeed;
	}
}

void ANF_WeaponProjectile::InitializeCosmeticProjectile(float InSpeed)
{
	bCosmeticProjectile = true;
	InitializeProjectile(InSpeed, 0.f);
}

void ANF_WeaponProjectile::IgnoreProjectile(ANF_WeaponProjectile* OtherProjectile)
{
	if (IsValid(OtherProjectile) && OtherProjectile != this)
	{
		CapsuleComponent->IgnoreActorWhenMoving(OtherProjectile, true);
	}
}

void ANF_WeaponProjectile::OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit)
{
	if ((!HasAuthority() && !bCosmeticProjectile) || bHitProcessed)
		return;

	// 투사체가 발사한 캐릭터, 총과 Hit 한 경우 무시
	if (IsValid(OtherActor) == false || OtherActor == this || OtherActor == GetOwner() || OtherActor == GetInstigator())
		return;

	bHitProcessed = true;
	if (bCosmeticProjectile)
	{
		ProjectileMovementComponent->StopMovementImmediately();
		ProjectileMovementComponent->Deactivate();
		CapsuleComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// 근거리에서 첫 이동 틱에 충돌해도 최소한 짧게 화면에 남긴다.
		SetLifeSpan(FMath::Max(1.f / 30.f - GetGameTimeSinceCreation(), 0.001f));
		return;
	}

	// 부위 피격 디버그 로그
	const UNF_ArmorComponent* ArmorComponent = OtherActor->FindComponentByClass<UNF_ArmorComponent>();
	const USkeletalMeshComponent* HitMesh = IsValid(OtherComponent) ? Cast<USkeletalMeshComponent>(OtherComponent) : nullptr;
	const bool bValidBodyHit = IsValid(ArmorComponent) && IsValid(HitMesh) && HitMesh == ArmorComponent->GetHitMesh() && HitMesh->GetPhysicsAsset();
	const FName BoneName = bValidBodyHit ? Hit.BoneName : NAME_None;
	const ENF_ArmorSlot Slot = bValidBodyHit ? ArmorComponent->ResolveHitRegion(BoneName) : ENF_ArmorSlot::Unknown;
	const ANF_ArmorBase* Armor = ArmorComponent ? ArmorComponent->GetEquippedArmor(Slot) : nullptr;
	const float Defense = ArmorComponent ? ArmorComponent->GetAdditionalDefenseForSlot(Slot) : 0.f;
	UE_LOG(LogTemp, Warning, TEXT("[WeaponHit] Target=%s Component=%s Bone=%s Region=%s Armor=%s AdditionalDefense=%.2f"),
		*GetNameSafe(OtherActor), *GetNameSafe(OtherComponent), *BoneName.ToString(),
		*StaticEnum<ENF_ArmorSlot>()->GetNameStringByValue(static_cast<int64>(Slot)), *GetNameSafe(Armor), Defense);

	// 콜백 실행 전에 부위를 확정하고, 판정 실패 시 Unknown을 전달한다.
	FGameplayTag HitRegionTag = NFTag_Armor::Hit_Region_Unknown;
	switch (Slot)
	{
		case ENF_ArmorSlot::HeadArmor: HitRegionTag = NFTag_Armor::Hit_Region_Head; break;
		case ENF_ArmorSlot::BodyArmor: HitRegionTag = NFTag_Armor::Hit_Region_Body; break;
		case ENF_ArmorSlot::LegArmor: HitRegionTag = NFTag_Armor::Hit_Region_Leg; break;
		default: break;
	}

	AActor* Attacker = IsValid(GetInstigator()) ? GetInstigator() : GetOwner();

	// 데미지/패시브 콜백으로 대상이나 투사체가 파괴되기 전에 충돌 연출을 전달한다.
	// 벽처럼 ASC가 없는 대상도 발사자의 ASC를 통해 같은 위치에 연출한다.
	if (IsValid(ShotWeaponData) && IsValid(Attacker))
	{
		if (UAbilitySystemComponent* SourceASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Attacker))
		{
			ENF_WeaponProjectileHitType ProjectileHitType = ENF_WeaponProjectileHitType::Environment;
			if (OtherActor->IsA<ANF_BossBase>()) ProjectileHitType = ENF_WeaponProjectileHitType::Boss;
			else if (OtherActor->IsA<ANF_Monster>()) ProjectileHitType = ENF_WeaponProjectileHitType::Monster;
			else if (OtherActor->IsA<ANF_Player>()) ProjectileHitType = ENF_WeaponProjectileHitType::Player;

			FGameplayCueParameters Parameters;
			Parameters.SourceObject = ShotWeaponData;
			Parameters.Instigator = Attacker;
			Parameters.Location = Hit.ImpactPoint;
			Parameters.Normal = Hit.ImpactNormal;
			Parameters.PhysicalMaterial = Hit.PhysMaterial.Get();
			Parameters.RawMagnitude = static_cast<float>(ProjectileHitType);
			Parameters.bReplicateLocationWhenUsingMinimalRepProxy = true;
			SourceASC->ExecuteGameplayCue(NFGameplayCueTags::GameplayCue_Weapon_ProjectileHit, Parameters);
		}
	}

	// 피해 대상은 구체적인 캐릭터 클래스가 아니라 ASC 존재 여부로 판단한다.
	if (!IsActorBeingDestroyed() && IsValid(OtherActor) && !OtherActor->IsActorBeingDestroyed()
		&& IsValid(Attacker)
		&& IsValid(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Attacker))
		&& IsValid(UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OtherActor)))
	{
		if (auto* Weapons = Attacker->FindComponentByClass<UNF_WeaponComponent>())
		{
			Weapons->OnAttackHit.Broadcast(Attacker, OtherActor, Hit.ImpactPoint, NFTag_AttackType::Attack_Type_Weapon);
		}
	}

	if (IsActorBeingDestroyed() || !IsValid(OtherActor) || OtherActor->IsActorBeingDestroyed())
	{
		Destroy();
		return;
	}

	// 팀 판정과 실제 피해 계산은 대상의 Attribute에서 처리한다.
	// 패시브 콜백 이후 적용 직전에 ASC를 다시 조회한다.
	UAbilitySystemComponent* SourceASC = IsValid(Attacker)
		? UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Attacker) : nullptr;
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OtherActor);
	if (auto* DroneTarget = Cast<ANF_ReconDrone>(OtherActor))
	{
		const auto* AttackerPawn = Cast<APawn>(Attacker);
		DroneTarget->TakeDamage(ImpactDamage, FDamageEvent(), AttackerPawn ? AttackerPawn->GetController() : nullptr, Attacker);
		Destroy(); return;
	}
	if (IsValid(SourceASC) && IsValid(TargetASC) && FMath::IsFinite(ImpactDamage) && ImpactDamage > 0.f)
	{
		const auto& NF_IncomingDamage_GEClass = UNF_GEManagerSubsystem::FindEffect(
			this, &UNF_PlayerGEDataAsset::NF_IncomingDamage_GEClass);
		if (NF_IncomingDamage_GEClass)
		{
			FGameplayEffectContextHandle EffectContext = SourceASC->MakeEffectContext();
			EffectContext.AddSourceObject(this);
			EffectContext.AddHitResult(Hit);
			FGameplayEffectSpecHandle DamageSpec = SourceASC->MakeOutgoingSpec(
				NF_IncomingDamage_GEClass, 1.f, EffectContext);
			if (DamageSpec.IsValid())
			{
				DamageSpec.Data->AddDynamicAssetTag(HitRegionTag);
				DamageSpec.Data->SetSetByCallerMagnitude(NFTag_Player::Data_Damage, ImpactDamage);
				UNF_DamageLibrary::SubmitDamageSpec(this, OtherActor, DamageSpec, GetActorLocation(), Hit);
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[WeaponProjectile] NF_IncomingDamage_GEClass is not configured; damage skipped."));
		}
	}

	// GE 실행 중 사망/파괴된 대상을 디버그 출력에서 다시 참조하지 않는다.
	if (IsActorBeingDestroyed() || !IsValid(OtherActor) || OtherActor->IsActorBeingDestroyed())
	{
		Destroy();
		return;
	}

	// 발사체 충돌 처리 함수 안에서, Destroy() 호출 전에 표시
	// Hit는 해당 충돌 이벤트로 받은 FHitResult
	// DrawDebugSphere(
	// 	GetWorld(), Hit.ImpactPoint, 12.f, 12,
	// 	FColor::Magenta, false, 3.f);

	Destroy();
}
