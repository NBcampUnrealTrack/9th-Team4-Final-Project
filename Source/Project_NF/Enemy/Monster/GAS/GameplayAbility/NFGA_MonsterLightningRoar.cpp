#include "NFGA_MonsterLightningRoar.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "Enemy/Monster/Combat/NF_MonsterLightningStrike.h"
#include "Enemy/Monster/AI/NF_MonsterAIController.h"
#include "Common/GAS/Tags/NFTag_Monster.h"

UNFGA_MonsterLightningRoar::UNFGA_MonsterLightningRoar()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	FGameplayTagContainer Tags = GetAssetTags();
	Tags.AddTag(NFTag_Monster::Ability_Monster_LightningRoar);
	SetAssetTags(Tags);
	ActivationOwnedTags.AddTag(NFTag_Monster::State_Monster_Attacking);
	ActivationBlockedTags.AddTag(NFTag_Monster::State_Monster_Attacking);
	ActivationBlockedTags.AddTag(NFTag_Monster::State_Monster_Dead);
	ActivationBlockedTags.AddTag(NFTag_Monster::State_Monster_Stunned);
	ActivationBlockedTags.AddTag(NFTag_Monster::State_Monster_HitReact);
}

bool UNFGA_MonsterLightningRoar::CanActivateAbility(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !RoarMontage || !StrikeClass || !DamageEffect
		|| !FMath::IsFinite(RoarLeadTime) || RoarLeadTime < 0.0f
		|| !FMath::IsFinite(WarningDuration) || WarningDuration < 0.05f
		|| !FMath::IsFinite(MinStrikeDistance) || MinStrikeDistance < 0.0f
		|| !FMath::IsFinite(MaxStrikeDistance) || MaxStrikeDistance < MinStrikeDistance
		|| !FMath::IsFinite(StrikeDamageRadius) || StrikeDamageRadius <= 0.0f
		|| !FMath::IsFinite(DamageMultiplier) || DamageMultiplier <= 0.0f
		|| StrikeCount < 1 || StrikeCount > 32)
	{
		return false;
	}
	const ANF_Monster* Monster = Cast<ANF_Monster>(ActorInfo->AvatarActor.Get());
	const ANF_MonsterAIController* Controller = nullptr;
	if (IsValid(Monster)) { Controller = Cast<ANF_MonsterAIController>(Monster->GetController()); }
	return IsValid(Monster) && !Monster->IsDead() && Controller
		&& IsValid(Controller->GetCurrentTargetActor())
		&& FVector::DistSquared2D(Monster->GetActorLocation(), Controller->GetCurrentTargetActor()->GetActorLocation())
			<= FMath::Square(MaxStrikeDistance + StrikeDamageRadius)
		&& Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UNFGA_MonsterLightningRoar::ActivateAbility(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	bMontageCompleted = false;
	bStrikeWindowCompleted = false;
	SpawnedStrikes.Reset();
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	const ANF_Monster* Monster = Cast<ANF_Monster>(GetAvatarActorFromActorInfo());
	if (!IsValid(Monster))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (ANF_MonsterAIController* Controller = Cast<ANF_MonsterAIController>(Monster->GetController()))
	{
		Controller->StopMovement();
	}
	GetWorld()->GetTimerManager().SetTimer(StrikeSpawnTimer, this,
		&ThisClass::SpawnStrikes, FMath::Max(RoarLeadTime, 0.01f), false);
	UAbilityTask_PlayMontageAndWait* Task = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, NAME_None, RoarMontage);
	Task->OnCompleted.AddDynamic(this, &ThisClass::HandleMontageCompleted);
	Task->OnInterrupted.AddDynamic(this, &ThisClass::HandleMontageCancelled);
	Task->OnCancelled.AddDynamic(this, &ThisClass::HandleMontageCancelled);
	Task->ReadyForActivation();
}

void UNFGA_MonsterLightningRoar::SpawnStrikes()
{
	ANF_Monster* Monster = Cast<ANF_Monster>(GetAvatarActorFromActorInfo());
	if (!IsActive() || !IsValid(Monster) || Monster->IsDead()) { HandleMontageCancelled(); return; }
	const FVector Center = Monster->GetActorLocation();
	const TSharedRef<ANF_MonsterLightningStrike::FDamageTargets> DamagedTargets =
		MakeShared<ANF_MonsterLightningStrike::FDamageTargets>();
	for (int32 Index = 0; Index < StrikeCount; ++Index)
	{
		const float Angle = 2.0f * PI * (Index + FMath::FRand()) / StrikeCount;
		const float Distance = FMath::Sqrt(FMath::FRandRange(
			FMath::Square(MinStrikeDistance), FMath::Square(MaxStrikeDistance)));
		const FVector Candidate = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Distance;
		FHitResult Ground;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(MonsterLightningGround), false, Monster);
		FCollisionObjectQueryParams GroundObjects;
		GroundObjects.AddObjectTypesToQuery(ECC_WorldStatic);
		if (!GetWorld()->LineTraceSingleByObjectType(Ground, Candidate + FVector(0, 0, 500),
			Candidate - FVector(0, 0, 1500), GroundObjects, Query)) { continue; }
		const FTransform Transform(FRotator::ZeroRotator, Ground.ImpactPoint + FVector(0, 0, 5));
		ANF_MonsterLightningStrike* Strike = GetWorld()->SpawnActorDeferred<ANF_MonsterLightningStrike>(
			StrikeClass, Transform, Monster, Monster, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Strike) { continue; }
		Strike->InitializeStrike(WarningDuration, StrikeDamageRadius, DamageMultiplier, DamageEffect, DamagedTargets);
		Strike->FinishSpawning(Transform);
		SpawnedStrikes.Add(Strike);
	}
	GetWorld()->GetTimerManager().SetTimer(StrikeWindowTimer, this,
		&ThisClass::FinishStrikeWindow, WarningDuration + 0.1f, false);
}

void UNFGA_MonsterLightningRoar::HandleMontageCompleted()
{
	bMontageCompleted = true;
	if (bStrikeWindowCompleted) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false); }
}

void UNFGA_MonsterLightningRoar::FinishStrikeWindow()
{
	bStrikeWindowCompleted = true;
	if (bMontageCompleted) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false); }
}

void UNFGA_MonsterLightningRoar::HandleMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}

void UNFGA_MonsterLightningRoar::EndAbility(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StrikeSpawnTimer);
		World->GetTimerManager().ClearTimer(StrikeWindowTimer);
	}
	if (bWasCancelled)
	{
		for (const TWeakObjectPtr<ANF_MonsterLightningStrike>& Strike : SpawnedStrikes)
		{
			if (Strike.IsValid()) { Strike->Destroy(); }
		}
	}
	SpawnedStrikes.Reset();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
