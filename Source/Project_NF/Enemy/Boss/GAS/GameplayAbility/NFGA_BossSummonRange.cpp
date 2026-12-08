#include "NFGA_BossSummonRange.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Enemy/Boss/Character/NF_BossBase.h"
#include "Enemy/Boss/GAS/GameplayCue/NF_BossNiagaraBurst.h"
#include "Enemy/Boss/Combat/Projectile/NF_BossLinearProjectile.h"
#include "GamePlay/Skill/Presentation/NF_SkillCastVisual.h"
#include "GameplayEffect.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "Common/GAS/Tags/NFTag_BossDamage.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Enemy/Monster/AI/NF_MonsterAIController.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "NavigationSystem.h"
#include "NiagaraSystem.h"
#include "Player/Character/NF_Player.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

UNFGA_BossSummonRange::UNFGA_BossSummonRange()
{
	DamageDataTag = NFTag_BossDamage::SummonRange_Projectile;
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	ProjectileClass = ANF_BossLinearProjectile::StaticClass();
	SummonCueTag = NFGameplayCueTags::GameplayCue_Boss_SummonRange_Summon;
	FireCueTag = NFGameplayCueTags::GameplayCue_Boss_SummonRange_Fire;
	MuzzleSocket = TEXT("FireSocket");
}

bool UNFGA_BossSummonRange::IsLivingPlayer(const ANF_Player* Player)
{
	if (!IsValid(Player)) return false;
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(
		const_cast<ANF_Player*>(Player));
	return !ASC || !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
}

bool UNFGA_BossSummonRange::CheckBossAlive()
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority()) return false;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return false;
	}
	return true;
}

FVector UNFGA_BossSummonRange::GetMeshForward2D() const
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss)) return FVector::ForwardVector;
	FVector Forward = Boss->GetActorForwardVector();
	if (const USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh) && !MeshForwardAxis.IsNearlyZero())
	{
		Forward = Mesh->GetComponentTransform().TransformVectorNoScale(MeshForwardAxis);
	}
	Forward.Z = 0.0f;
	return Forward.IsNearlyZero() ? FVector::ForwardVector : Forward.GetSafeNormal();
}

FVector UNFGA_BossSummonRange::ProjectToGround(const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!World) return Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossSummonRangeGround), false, GetBoss());
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.0f, 0.0f, 500.0f),
		Location - FVector(0.0f, 0.0f, 5000.0f), ObjectParams, Params))
	{
		return Hit.ImpactPoint;
	}
	return Location;
}

FVector UNFGA_BossSummonRange::GetMuzzleLocation() const
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss)) return FVector::ZeroVector;
	const USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh();
	if (!IsValid(Mesh)) return Boss->GetActorLocation() + FVector(0.0f, 0.0f, MuzzleMeshOffset.Z);
	if (!MuzzleSocket.IsNone())
	{
		if (Mesh->DoesSocketExist(MuzzleSocket)) return Mesh->GetSocketLocation(MuzzleSocket);
		UE_LOG(LogTemp, Warning, TEXT("[BossSummonRange] Socket %s not found on %s; using MuzzleMeshOffset."),
			*MuzzleSocket.ToString(), *GetNameSafe(Mesh->GetSkeletalMeshAsset()));
	}
	return Mesh->GetComponentTransform().TransformPosition(MuzzleMeshOffset);
}

ANF_Player* UNFGA_BossSummonRange::FindNearestLivingPlayer(const FVector& Origin) const
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;
	ANF_Player* Best = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		if (!IsLivingPlayer(Player) || !IsInBossArena(Player)) continue;
		const double DistSq = FVector::DistSquared2D(Player->GetActorLocation(), Origin);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Player;
		}
	}
	return Best;
}

ANF_Player* UNFGA_BossSummonRange::PickRandomTargetInRange() const
{
	const ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsValid(Boss) || !World) return nullptr;
	const FVector Origin = Boss->GetActorLocation();
	const double RangeSq = FMath::Square(static_cast<double>(TargetRange));
	TArray<ANF_Player*> Candidates;
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		if (IsLivingPlayer(Player) && IsInBossArena(Player) && FVector::DistSquared2D(Player->GetActorLocation(), Origin) <= RangeSq)
		{
			Candidates.Add(Player);
		}
	}
	return Candidates.IsEmpty() ? nullptr : Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
}

TArray<ANF_Player*> UNFGA_BossSummonRange::GetLivingArenaPlayers() const
{
	TArray<ANF_Player*> Players;
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<ANF_Player> It(World); It; ++It)
		{
			if (IsLivingPlayer(*It) && IsInBossArena(*It)) Players.Add(*It);
		}
	}
	return Players;
}

bool UNFGA_BossSummonRange::FindPlayerSummonPoint(const ANF_Player* Player, const float Angle, FVector& OutPoint) const
{
	const ANF_BossBase* Boss = GetBoss();
	UNavigationSystemV1* Navigation = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!IsValid(Boss) || !IsValid(Player) || !Navigation) return false;

	const FVector PlayerLocation = Player->GetActorLocation();
	FVector ToBoss = Boss->GetActorLocation() - PlayerLocation;
	ToBoss.Z = 0.0f;
	if (ToBoss.IsNearlyZero()) ToBoss = Player->GetActorForwardVector();
	const FVector Direction = ToBoss.GetSafeNormal2D().RotateAngleAxis(Angle, FVector::UpVector);

	// Try the full distance first, then closer; reject points on another level of the terrain
	// (e.g. the crater floor below a player standing on the rim).
	constexpr float MaxHeightDifference = 400.0f;
	for (const float Scale : { 1.0f, 0.5f, 0.25f })
	{
		FNavLocation NavLocation;
		const FVector Desired = PlayerLocation + Direction * (PlayerSummonDistance * Scale);
		if (Navigation->ProjectPointToNavigation(Desired, NavLocation, FVector(200.0f, 200.0f, 500.0f))
			&& FMath::Abs(NavLocation.Location.Z - PlayerLocation.Z) <= MaxHeightDifference)
		{
			OutPoint = NavLocation.Location;
			return true;
		}
	}
	return false;
}

void UNFGA_BossSummonRange::RefreshMonsterAggro()
{
	if (!CheckBossAlive()) return;
	for (const TWeakObjectPtr<ANF_Monster>& Monster : SummonedMonsters)
	{
		if (!Monster.IsValid() || Monster->IsDead()) continue;
		// Keep the monster on the player it is already fighting (a player who hit it last wins inside the AI);
		// pick the nearest one only when it has no valid player target.
		ANF_Player* Target = nullptr;
		if (const ANF_MonsterAIController* Controller = Cast<ANF_MonsterAIController>(Monster->GetController()))
		{
			Target = Cast<ANF_Player>(Controller->GetCurrentTargetActor());
		}
		if (!IsLivingPlayer(Target) || !IsInBossArena(Target))
		{
			Target = FindNearestLivingPlayer(Monster->GetActorLocation());
		}
		if (Target) Monster->ApplyGroupDamageAggro(Target);
	}
}

void UNFGA_BossSummonRange::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!Boss || !World || !ActorInfo || !ActorInfo->IsNetAuthority() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (!MonsterClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossSummonRange] MonsterClass is empty on %s; no monsters will spawn."),
			*GetNameSafe(GetClass()));
	}
	SummonPoints.Reset();
	SummonedMonsters.Reset();
	Projectiles.Reset();
	ShotIndex = 0;

	PlaySummonMontage();
	if (!IsActive()) return;
	const float Delay = FMath::Max(SummonTime, 0.0f) / FMath::Max(SummonMontagePlayRate, 0.01f);
	if (Delay > 0.0f)
	{
		World->GetTimerManager().SetTimer(SummonTimer, this, &ThisClass::Summon, Delay, false);
	}
	else Summon();
}

void UNFGA_BossSummonRange::Summon()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!CheckBossAlive() || !World) return;

	const FVector Center = Boss->GetActorLocation();
	const float BaseYaw = GetMeshForward2D().Rotation().Yaw;
	const TArray<ANF_Player*> Players = bSummonNearPlayers ? GetLivingArenaPlayers() : TArray<ANF_Player*>();
	for (int32 Index = 0; Index < SummonAngles.Num(); ++Index)
	{
		const float Angle = SummonAngles[Index];
		FVector Point;
		if (Players.IsEmpty() || !FindPlayerSummonPoint(Players[Index % Players.Num()], Angle, Point))
		{
			const FVector Direction = FRotator(0.0f, BaseYaw + Angle, 0.0f).Vector();
			Point = ProjectToGround(Center + Direction * SummonDistance);
		}
		SummonPoints.Add(Point);
		const FVector FxLocation = Point + FVector(0.0f, 0.0f, SummonNiagaraZOffset);
		if (SummonNiagara)
		{
			ANF_BossNiagaraBurst::SpawnBurst(Boss, SummonNiagara, FxLocation, FRotator(0.0f, (Point - Center).Rotation().Yaw, 0.0f),
				SummonNiagaraScale, 1.0f, SummonNiagaraDuration);
		}
	}
	// One summon sound at the boss (not per portal, which stacked up to SummonAngles.Num() copies).
	if (SummonCueTag.IsValid()) ExecuteBossSoundCue(SummonCueTag, SummonSound, Center);

	// The pattern length is measured from the summon.
	World->GetTimerManager().SetTimer(EndTimer, this, &ThisClass::FinishPattern, FMath::Max(PatternDuration, 0.1f), false);
	if (MonsterSpawnDelay > 0.0f)
	{
		World->GetTimerManager().SetTimer(SpawnTimer, this, &ThisClass::SpawnMonsters, MonsterSpawnDelay, false);
	}
	else SpawnMonsters();
	if (!IsActive()) return;
	World->GetTimerManager().SetTimer(FireTimer, this, &ThisClass::FireShot, FMath::Max(FireInterval, 0.05f), true,
		FMath::Max(FirstShotDelay, 0.0f));
}

void UNFGA_BossSummonRange::SpawnMonsters()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!CheckBossAlive() || !World || !MonsterClass) return;

	float HalfHeight = 90.0f;
	if (const ANF_Monster* MonsterCDO = MonsterClass->GetDefaultObject<ANF_Monster>())
	{
		if (const UCapsuleComponent* Capsule = MonsterCDO->GetCapsuleComponent())
		{
			HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
		}
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = Boss;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	TArray<ANF_Monster*> Spawned;
	for (const FVector& Point : SummonPoints)
	{
		const FVector Location = Point + FVector(0.0f, 0.0f, HalfHeight + 5.0f);
		const FRotator Rotation = FRotator(0.0f, (Point - Boss->GetActorLocation()).Rotation().Yaw, 0.0f);
		ANF_Monster* Monster = World->SpawnActor<ANF_Monster>(MonsterClass, Location, Rotation, SpawnParameters);
		if (!Monster) continue;
		Monster->SetReplicates(true);
		Monster->SetReplicateMovement(true);
		Monster->SetNetDormancy(DORM_Awake);
		Monster->ForceNetUpdate();
		// Patrol area around the boss, so expired aggro does not send them back to the summon point.
		if (SummonedPatrolRadius > 0.0f) Monster->SetSpawnPatrolArea(Boss->GetActorLocation(), SummonedPatrolRadius);
		// Attack right away: lock onto the player nearest to this monster (same path as being damaged by them).
		if (ANF_Player* Target = FindNearestLivingPlayer(Monster->GetActorLocation()))
		{
			Monster->ApplyGroupDamageAggro(Target);
		}
		SummonedMonsters.Add(Monster);
		Spawned.Add(Monster);
	}
	if (AggroRefreshInterval > 0.0f && !Spawned.IsEmpty())
	{
		World->GetTimerManager().SetTimer(AggroTimer, this, &ThisClass::RefreshMonsterAggro, AggroRefreshInterval, true);
	}
	UE_LOG(LogTemp, Display, TEXT("[BossSummonRange] Summoned %d/%d %s"), Spawned.Num(), SummonPoints.Num(),
		*GetNameSafe(MonsterClass.Get()));
	OnMonstersSummoned(Spawned);
}

void UNFGA_BossSummonRange::FireShot()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!CheckBossAlive() || !World || !ProjectileClass) return;
	ANF_Player* Target = PickRandomTargetInRange();
	if (!Target) return;

	PlayFireMontage(ShotIndex);
	if (!IsActive()) return;
	const FVector Origin = GetMuzzleLocation();
	const FVector Direction = (Target->GetActorLocation() - Origin).GetSafeNormal();
	if (Direction.IsNearlyZero()) return;

	if (FireNiagara)
	{
		ANF_BossNiagaraBurst::SpawnBurst(Boss, FireNiagara, Origin, Direction.Rotation(), FireNiagaraScale);
	}
	if (FireCueTag.IsValid()) ExecuteBossSoundCue(FireCueTag, FireSound, Origin);

	const FGameplayEffectSpecHandle DamageSpec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass),
		DamageMagnitudeTag, GetConfiguredDamage(DamageDataTag, Damage));
	const FTransform Transform(Direction.Rotation(), Origin);
	auto* Projectile = World->SpawnActorDeferred<ANF_BossLinearProjectile>(ProjectileClass, Transform, Boss,
		nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Projectile) return;
	Projectile->InitializeProjectile(Direction, ProjectileSpeed, ProjectileMaxDistance, ProjectileHitRadius, DamageSpec);
	Projectile->FinishSpawning(Transform);
	Projectiles.RemoveAll([](const TWeakObjectPtr<ANF_BossLinearProjectile>& P) { return !P.IsValid(); });
	Projectiles.Add(Projectile);
	++ShotIndex;
}

void UNFGA_BossSummonRange::FinishPattern()
{
	if (!IsActive()) return;
	UE_LOG(LogTemp, Display, TEXT("[BossSummonRange] Pattern finished after %d shot(s)"), ShotIndex);
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNFGA_BossSummonRange::RemoveMonsters()
{
	for (const TWeakObjectPtr<ANF_Monster>& Monster : SummonedMonsters)
	{
		// Dead ones are left to their own corpse/drop flow.
		if (Monster.IsValid() && !Monster->IsDead()) Monster->Destroy();
	}
	SummonedMonsters.Reset();
}

void UNFGA_BossSummonRange::PlaySummonMontage_Implementation()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !SummonMontage) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		Boss->PlayCastMontage(SummonMontage,
			FMath::Max(SummonMontagePlayRate, 0.01f), SummonMontageStartSection);
	}
}

void UNFGA_BossSummonRange::PlayFireMontage_Implementation(int32 InShotIndex)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !FireMontage) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		Boss->PlayCastMontage(FireMontage, FMath::Max(FireMontagePlayRate, 0.01f), NAME_None);
	}
}

void UNFGA_BossSummonRange::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SummonTimer);
		World->GetTimerManager().ClearTimer(SpawnTimer);
		World->GetTimerManager().ClearTimer(FireTimer);
		World->GetTimerManager().ClearTimer(EndTimer);
		World->GetTimerManager().ClearTimer(AggroTimer);
	}
	if (bRemoveMonstersOnEnd || bWasCancelled) RemoveMonsters();
	if (bWasCancelled)
	{
		for (const TWeakObjectPtr<ANF_BossLinearProjectile>& Projectile : Projectiles)
		{
			if (Projectile.IsValid()) Projectile->Destroy();
		}
	}
	Projectiles.Reset();
	SummonedMonsters.Reset();
	SummonPoints.Reset();
	ShotIndex = 0;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
