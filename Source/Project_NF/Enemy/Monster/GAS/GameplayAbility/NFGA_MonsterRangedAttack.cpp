#include "NFGA_MonsterRangedAttack.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Core/Audio/NF_SoundLibrary.h"
#include "Engine/World.h"
#include "Enemy/Monster/AI/NF_MonsterAIController.h"
#include "Enemy/Monster/GAS/Attribute/NF_MonsterAttributeSet.h"
#include "Common/GAS/Tags/NFTag_Monster.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "Enemy/Monster/Combat/NF_MonsterProjectile.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"
#include "Sound/SoundBase.h"

UNFGA_MonsterRangedAttack::UNFGA_MonsterRangedAttack()
{
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
    ProjectileFireSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT(
        "/Game/ProjectNF/Dev/Resource/Sound/Monster/MonsterCommon/Fire.Fire")));

    FGameplayTagContainer AssetTags = GetAssetTags();
    AssetTags.AddTag(
        NFTag_Monster::Ability_Monster_RangedAttack);
    SetAssetTags(AssetTags);

    ActivationOwnedTags.AddTag(
        NFTag_Monster::State_Monster_Attacking);

    ActivationBlockedTags.AddTag(
        NFTag_Monster::State_Monster_Dead);

    ActivationBlockedTags.AddTag(
        NFTag_Monster::State_Monster_Stunned);

    ActivationBlockedTags.AddTag(
        NFTag_Monster::State_Monster_HitReact);

    ActivationBlockedTags.AddTag(
        NFTag_Monster::State_Monster_Attacking);
}

void UNFGA_MonsterRangedAttack::ActivateAbility(
    const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(
        Handle,
        ActorInfo,
        ActivationInfo,
        TriggerEventData);

    if (!ActorInfo || !ActorInfo->IsNetAuthority()
        || !ProjectileClass)
    {
        EndAbility(
            Handle,
            ActorInfo,
            ActivationInfo,
            true,
            true);

        return;
    }

    ANF_Monster* Monster =
        Cast<ANF_Monster>(ActorInfo->AvatarActor.Get());

    if (!Monster || !Monster->FindDamageToPlayerEffect() || !CommitAbility(
        Handle,
        ActorInfo,
        ActivationInfo))
    {
        EndAbility(
            Handle,
            ActorInfo,
            ActivationInfo,
            true,
            true);

        return;
    }

    RemainingBurstShots = FMath::Max(1, BurstShotCount);
    if (!FireProjectile())
    {
        FinishRangedAttack(true);
        return;
    }

    --RemainingBurstShots;
    OnRangedAttackStarted(Monster);
    if (IsActive())
    {
        QueueNextAttackStep();
    }
}

bool UNFGA_MonsterRangedAttack::FireProjectile()
{
    ANF_Monster* Monster =
        Cast<ANF_Monster>(CurrentActorInfo->AvatarActor.Get());
    UAbilitySystemComponent* MonsterASC =
        CurrentActorInfo->AbilitySystemComponent.Get();
    if (!IsValid(Monster) || !IsValid(MonsterASC)
        || MonsterASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Dead)
        || MonsterASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Stunned)
        || MonsterASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_HitReact))
    {
        return false;
    }

    ANF_MonsterAIController* MonsterAIController =
        Cast<ANF_MonsterAIController>(Monster->GetController());

    AActor* TargetActor = MonsterAIController
        ? MonsterAIController->GetCurrentTargetActor()
        : nullptr;

    const UNF_MonsterAttributeSet* MonsterAttributeSet =
        MonsterASC->GetSet<
            UNF_MonsterAttributeSet>();

    if (!IsValid(TargetActor) || !MonsterAttributeSet)
    {
        return false;
    }

    const TSubclassOf<UGameplayEffect> DamageGEClass = Monster->FindDamageToPlayerEffect();
    if (!DamageGEClass) { return false; }

    const FVector SpawnLocation =
        Monster->GetActorLocation()
        + Monster->GetActorForwardVector()
        * ProjectileSpawnForwardOffset
        + ProjectileSpawnOffset;

    const FVector TargetLocation = TargetActor->GetActorLocation();
    if (FVector::DistSquared(Monster->GetActorLocation(), TargetLocation)
        > FMath::Square(ProjectileAttackRange)) { return false; }

    // 피격으로 타깃을 잡았더라도 실제 발사 경로는 매 발 확인
    FHitResult Obstruction;
    FCollisionQueryParams ShotQuery(SCENE_QUERY_STAT(NFMonsterRangedShot), false, Monster);
    if (GetWorld()->LineTraceSingleByChannel(
        Obstruction, SpawnLocation, TargetLocation, ECC_Visibility, ShotQuery)
        && Obstruction.GetActor() != TargetActor) { return false; }

    const FRotator SpawnRotation = (TargetLocation - SpawnLocation).Rotation();

    const FTransform SpawnTransform(
        SpawnRotation,
        SpawnLocation);

    ANF_MonsterProjectile* Projectile =
        GetWorld()->SpawnActorDeferred<ANF_MonsterProjectile>(
            ProjectileClass,
            SpawnTransform,
            Monster,
            Monster,
            ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

    if (!Projectile)
    {
        return false;
    }

    Projectile->InitializeProjectile(
        MonsterAttributeSet->GetAttackPower(),
        DamageGEClass);

    Projectile->FinishSpawning(SpawnTransform);

    // Range 총구 섬광 Cue호출
    FGameplayCueParameters CueParameters;
    CueParameters.Location = SpawnLocation;
    CueParameters.Normal = SpawnRotation.Vector();
    CueParameters.bReplicateLocationWhenUsingMinimalRepProxy = true;

    MonsterASC->ExecuteGameplayCue(
        NFGameplayCueTags::GameplayCue_Monster_Attack_Muzzle,
        CueParameters);

    UNF_SoundLibrary::PlaySoundForAll(Monster, ProjectileFireSound.LoadSynchronous(), SpawnLocation);
    
    return true;
}

void UNFGA_MonsterRangedAttack::QueueNextAttackStep()
{
    if (RemainingBurstShots > 0)
    {
        UAbilityTask_WaitDelay* ShotDelayTask = UAbilityTask_WaitDelay::WaitDelay(
            this, FMath::Max(0.01f, BurstShotInterval));
        ShotDelayTask->OnFinish.AddDynamic(
            this, &ThisClass::HandleBurstShotDelayFinished);
        ShotDelayTask->ReadyForActivation();
        return;
    }

    UAbilityTask_WaitDelay* AttackDelayTask =
        UAbilityTask_WaitDelay::WaitDelay(
            this,
            AttackInterval);

    AttackDelayTask->OnFinish.AddDynamic(
        this,
        &ThisClass::HandleAttackDelayFinished);

    AttackDelayTask->ReadyForActivation();
}

void UNFGA_MonsterRangedAttack::HandleAttackDelayFinished()
{
    FinishRangedAttack(false);
}

void UNFGA_MonsterRangedAttack::HandleBurstShotDelayFinished()
{
    if (!FireProjectile())
    {
        FinishRangedAttack(true);
        return;
    }

    --RemainingBurstShots;
    QueueNextAttackStep();
}

void UNFGA_MonsterRangedAttack::FinishRangedAttack(bool bWasCancelled)
{
    EndAbility(
        CurrentSpecHandle,
        CurrentActorInfo,
        CurrentActivationInfo,
        true,
        bWasCancelled);
}
