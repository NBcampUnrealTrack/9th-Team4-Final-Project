#include "NF_MonsterProjectile.h"
#include "Enemy/Monster/AI/NF_MonsterAIController.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Components/SphereComponent.h"
#include "Common/GAS/Tags/NFTag_Monster.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "GameplayEffect.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"

ANF_MonsterProjectile::ANF_MonsterProjectile()
{
    bReplicates = true;

    CollisionComponent =
        CreateDefaultSubobject<USphereComponent>(
            TEXT("CollisionComponent"));

    SetRootComponent(CollisionComponent);

    CollisionComponent->InitSphereRadius(15.0f);
    CollisionComponent->SetCollisionEnabled(
        ECollisionEnabled::QueryOnly);

    CollisionComponent->SetCollisionObjectType(ECC_WorldDynamic);
    CollisionComponent->SetCollisionResponseToAllChannels(
        ECR_Ignore);

    CollisionComponent->SetCollisionResponseToChannel(
        ECC_Pawn,
        ECR_Overlap);

    CollisionComponent->SetCollisionResponseToChannel(
        ECC_WorldStatic,
        ECR_Block);

    CollisionComponent->SetGenerateOverlapEvents(true);

    CollisionComponent->OnComponentBeginOverlap.AddDynamic(
        this,
        &ThisClass::HandleProjectileOverlap);
    
    CollisionComponent->OnComponentHit.AddDynamic(
        this,
        &ThisClass::HandleProjectileHit);

    ProjectileMovementComponent =
        CreateDefaultSubobject<UProjectileMovementComponent>(
            TEXT("ProjectileMovementComponent"));

    ProjectileMovementComponent->InitialSpeed = 3600.0f;
    ProjectileMovementComponent->MaxSpeed = 3600.0f;
    ProjectileMovementComponent->bRotationFollowsVelocity = true;
    ProjectileMovementComponent->ProjectileGravityScale = 0.0f;
}

void ANF_MonsterProjectile::BeginPlay()
{
    Super::BeginPlay();

    SetLifeSpan(LifeSpan);
}

void ANF_MonsterProjectile::InitializeProjectile(
    float InDamageAmount,
    TSubclassOf<UGameplayEffect> InDamageEffect)
{
    DamageAmount = InDamageAmount;
    DamageEffect = InDamageEffect;
}

void ANF_MonsterProjectile::HandleProjectileHit(
    UPrimitiveComponent* HitComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComponent,
    FVector NormalImpulse,
    const FHitResult& Hit)
{
    // 벽 충돌 시 Cue 호출 후 제거
    if (!HasAuthority()) { return; }

    if (IAbilitySystemInterface* Source = Cast<IAbilitySystemInterface>(GetOwner()))
    {
        if (UAbilitySystemComponent* SourceASC = Source->GetAbilitySystemComponent())
        {
            FGameplayCueParameters CueParameters;
            CueParameters.Location = Hit.ImpactPoint;
            CueParameters.Normal = Hit.ImpactNormal;
            CueParameters.bReplicateLocationWhenUsingMinimalRepProxy = true;

            SourceASC->ExecuteGameplayCue(
                NFGameplayCueTags::GameplayCue_Monster_Attack_WallImpact,
                CueParameters);
        }
    }

    Destroy();
}

void ANF_MonsterProjectile::HandleProjectileOverlap(
    UPrimitiveComponent* OverlappedComponent,
    AActor* OtherActor,
    UPrimitiveComponent* OtherComponent,
    int32 OtherBodyIndex,
    bool bFromSweep,
    const FHitResult& SweepResult)
{
    if (!HasAuthority()
       || !IsValid(OtherActor)
       || OtherActor == GetOwner())
    {
        return;
    }

    if (!ANF_MonsterAIController::IsValidPlayerTarget(OtherActor))
    {
        return;
    }

    ApplyDamageToPlayer(OtherActor);
}

void ANF_MonsterProjectile::ApplyDamageToPlayer(
    AActor* TargetActor)
{
    IAbilitySystemInterface* SourceAbilitySystemInterface =
        Cast<IAbilitySystemInterface>(GetOwner());

    IAbilitySystemInterface* TargetAbilitySystemInterface =
        Cast<IAbilitySystemInterface>(TargetActor);

    if (!SourceAbilitySystemInterface
        || !TargetAbilitySystemInterface
        || !DamageEffect)
    {
        Destroy();

        return;
    }

    UAbilitySystemComponent* SourceASC =
        SourceAbilitySystemInterface->GetAbilitySystemComponent();

    UAbilitySystemComponent* TargetASC =
        TargetAbilitySystemInterface->GetAbilitySystemComponent();

    if (!SourceASC || !TargetASC)
    {
        Destroy();

        return;
    }

    FGameplayEffectContextHandle EffectContext =
        SourceASC->MakeEffectContext();

    EffectContext.AddSourceObject(this);

    FGameplayEffectSpecHandle EffectSpecHandle =
        SourceASC->MakeOutgoingSpec(
            DamageEffect,
            1.0f,
            EffectContext);

    if (!EffectSpecHandle.IsValid())
    {
        Destroy();

        return;
    }

    EffectSpecHandle.Data->SetSetByCallerMagnitude(
    NFTag_BossCombat::Data_Damage,
    FMath::Max(DamageAmount, 0.0f));

    // 투사체가 플레이어 맞혔을 때 GE적용, Cue 호출 및 제거
    const FGameplayAttribute HealthAttribute = UNF_PlayerStatusAttribute::GetHealthAttribute();
    const FGameplayAttribute ShieldAttribute = UNF_PlayerStatusAttribute::GetShieldAttribute();
    const float HealthBefore = TargetASC->GetNumericAttribute(HealthAttribute);
    const float ShieldBefore = TargetASC->GetNumericAttribute(ShieldAttribute);

    SourceASC->ApplyGameplayEffectSpecToTarget(
        *EffectSpecHandle.Data.Get(),
        TargetASC);

    if (TargetASC->GetNumericAttribute(HealthAttribute) < HealthBefore
        || TargetASC->GetNumericAttribute(ShieldAttribute) < ShieldBefore)
    {
        FGameplayCueParameters CueParameters;
        CueParameters.Location = GetActorLocation();
        CueParameters.Normal = GetActorForwardVector();
        CueParameters.bReplicateLocationWhenUsingMinimalRepProxy = true;

        SourceASC->ExecuteGameplayCue(
            NFGameplayCueTags::GameplayCue_Monster_Attack_Impact,
            CueParameters);
    }

    Destroy();
}
