#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossGravityWell.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GamePlay/Combat/Boss/NF_BossBase.h"
#include "GamePlay/Combat/Boss/NF_BossGravityWell.h"
#include "GamePlay/Combat/GameplayCue/NF_BossLoopingNiagara.h"
#include "GamePlay/Combat/GameplayCue/NF_BossNiagaraBurst.h"
#include "GamePlay/Combat/Projectiles/NF_BossGravityWellProjectile.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"
#include "GameplayEffect.h"
#include "Materials/MaterialInterface.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GAS/Tags/NFTag_BossDamage.h"
#include "GAS/Tags/NFGameplayCueTags.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "NiagaraSystem.h"
#include "Player/Character/NF_Player.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace NFTag_BossGravityWell
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Fire, "Event.Boss.GravityWell.Fire",
		"HandWalker gravity well: projectile launch frame (AnimNotify -> GameplayEvent).");
}

UNFGA_BossGravityWell::UNFGA_BossGravityWell()
{
	DamageDataTag = NFTag_BossDamage::GravityWell_Explosion;
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	FireEventTag = NFTag_BossGravityWell::Event_Fire;
	FireCueTag = NFGameplayCueTags::GameplayCue_Boss_GravityWell_Fire;
	WellStartCueTag = NFGameplayCueTags::GameplayCue_Boss_GravityWell_WellStart;
	ExplodeCueTag = NFGameplayCueTags::GameplayCue_Boss_GravityWell_Explode;
	ProjectileClass = ANF_BossGravityWellProjectile::StaticClass();
}

bool UNFGA_BossGravityWell::IsLivingPlayer(const ANF_Player* Player)
{
	if (!IsValid(Player)) return false;
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(
		const_cast<ANF_Player*>(Player));
	return !ASC || !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
}

float UNFGA_BossGravityWell::ToGameTime(const float AnimTime) const
{
	return FMath::Max(AnimTime, 0.0f) / FMath::Max(FireMontagePlayRate, 0.01f);
}

FVector UNFGA_BossGravityWell::ProjectToGround(const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!World) return Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossGravityWellGround), false, GetBoss());
	FHitResult Hit;
	// Start well above: the target can be on a higher floor than the boss (pit centre -> outer ring is +500 cm).
	if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.0f, 0.0f, 1500.0f),
		Location - FVector(0.0f, 0.0f, 5000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint;
	}
	return Location;
}

FVector UNFGA_BossGravityWell::GetMeshForward2D() const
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

FVector UNFGA_BossGravityWell::GetMuzzleLocation() const
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss)) return FVector::ZeroVector;
	const USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh();
	if (!IsValid(Mesh)) return Boss->GetActorLocation();
	// Dedicated servers do not play the montage, so a socket there reflects the idle pose; the offset is stable.
	if (!MuzzleSocketName.IsNone() && Mesh->DoesSocketExist(MuzzleSocketName))
	{
		return Mesh->GetSocketLocation(MuzzleSocketName);
	}
	return Mesh->GetComponentTransform().TransformPosition(MuzzleMeshOffset);
}

ANF_Player* UNFGA_BossGravityWell::FindNearestLivingPlayer() const
{
	const ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsValid(Boss) || !World) return nullptr;
	const FVector Origin = Boss->GetActorLocation();
	ANF_Player* Best = nullptr;
	double BestDistSq = FMath::Square(static_cast<double>(FMath::Max(FaceTargetRange, 1.0f)));
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		if (!IsLivingPlayer(Player) || !IsInBossArena(Player)) continue;
		const double DistSq = FVector::DistSquared2D(Player->GetActorLocation(), Origin);
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Player;
		}
	}
	return Best;
}

bool UNFGA_BossGravityWell::CheckBossAlive()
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

void UNFGA_BossGravityWell::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ANF_BossBase* Boss = GetBoss();
	if (!Boss || !ActorInfo || !ActorInfo->IsNetAuthority() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (!FireMontage)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossGravityWell] FireMontage is empty on %s; launching at FireTime only."),
			*GetNameSafe(GetClass()));
	}
	bFired = false;
	bLanded = false;
	WellCenter = FVector::ZeroVector;

	// Listen for the AnimNotify event for the whole activation; the FireTime timer is the authoritative fallback.
	if (FireEventTag.IsValid())
	{
		if (UAbilityTask_WaitGameplayEvent* WaitFire =
			UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, FireEventTag, nullptr, true, true))
		{
			WaitFire->EventReceived.AddDynamic(this, &ThisClass::HandleFireEvent);
			WaitFire->ReadyForActivation();
		}
	}
	BeginTurn();
}

void UNFGA_BossGravityWell::BeginTurn()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!CheckBossAlive() || !World) return;

	ANF_Player* Target = (bFaceNearestPlayer || bUseTargetPlayerDistance) ? FindNearestLivingPlayer() : nullptr;
	AimTarget = Target;
	if (!bFaceNearestPlayer)
	{
		StartFire();
		return;
	}
	FVector ToTarget = Target ? Target->GetActorLocation() - Boss->GetActorLocation() : FVector::ZeroVector;
	ToTarget.Z = 0.0f;
	if (!Target || ToTarget.IsNearlyZero())
	{
		StartFire();
		return;
	}
	TurnFromYaw = Boss->GetActorRotation().Yaw;
	TurnDeltaYaw = FRotator::NormalizeAxis(ToTarget.Rotation().Yaw - GetMeshForward2D().Rotation().Yaw);
	TurnStartTime = World->GetTimeSeconds();
	if (TurnDuration <= 0.0f || FMath::IsNearlyZero(TurnDeltaYaw, 1.0f))
	{
		const FRotator Current = Boss->GetActorRotation();
		Boss->SetActorRotation(FRotator(Current.Pitch, TurnFromYaw + TurnDeltaYaw, Current.Roll));
		StartFire();
		return;
	}
	World->GetTimerManager().SetTimer(TurnTimer, this, &ThisClass::UpdateTurn, 1.0f / 60.0f, true);
}

void UNFGA_BossGravityWell::UpdateTurn()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World)
	{
		if (World) World->GetTimerManager().ClearTimer(TurnTimer);
		return;
	}
	const float Alpha = FMath::Clamp(static_cast<float>((World->GetTimeSeconds() - TurnStartTime) / TurnDuration), 0.0f, 1.0f);
	const FRotator Current = Boss->GetActorRotation();
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);
	Boss->SetActorRotation(FRotator(Current.Pitch, TurnFromYaw + TurnDeltaYaw * Eased, Current.Roll));
	if (Alpha < 1.0f) return;
	World->GetTimerManager().ClearTimer(TurnTimer);
	StartFire();
}

void UNFGA_BossGravityWell::StartFire()
{
	UWorld* World = GetWorld();
	if (!CheckBossAlive() || !World) return;
	PlayFireMontage();
	if (!IsActive()) return;
	const float Delay = ToGameTime(FireTime);
	if (Delay > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::Fire, Delay, false);
	}
	else Fire();
}

void UNFGA_BossGravityWell::HandleFireEvent(FGameplayEventData Payload)
{
	// Ignore events before the montage started (e.g. during the turn).
	UWorld* World = GetWorld();
	if (!World || World->GetTimerManager().IsTimerActive(TurnTimer)) return;
	Fire();
}

void UNFGA_BossGravityWell::Fire()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (bFired || !CheckBossAlive() || !World) return;
	bFired = true;
	World->GetTimerManager().ClearTimer(PhaseTimer);

	const FVector Origin = GetMuzzleLocation();
	float LandDistance = TargetDistance;
	if (bUseTargetPlayerDistance)
	{
		if (const ANF_Player* AimPlayer = AimTarget.Get(); IsLivingPlayer(AimPlayer))
		{
			// Where the player is now (they may have moved during the turn/montage), along the facing direction.
			const float MinDist = FMath::Max(MinTargetDistance, 0.0f);
			LandDistance = FMath::Clamp(static_cast<float>(FVector::Dist2D(AimPlayer->GetActorLocation(), Boss->GetActorLocation())),
				MinDist, FMath::Max(MaxTargetDistance, MinDist));
		}
	}
	const FVector Target = ProjectToGround(Boss->GetActorLocation() + GetMeshForward2D() * LandDistance);
	const float TravelTime = FVector::Distance(Origin, Target) / FMath::Max(ProjectileSpeed, 1.0f);
	const float Delay = FMath::Max(ExplosionDelay, 0.1f);
	// Explosion is timed from the launch; the well (landing) only fills the remaining time.
	WellCenter = Target;
	World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::Explode, Delay, false);
	if (bShowTargetTelegraph)
	{
		// DecalLifetimeOverride makes the marker live and fill its Progress (0 -> 1) over exactly Delay.
		ShowTelegraph(Target, ExplosionRadius > 0.0f ? ExplosionRadius : WellRadius, Delay, false, Delay,
			TelegraphMaterial);
	}

	ANF_BossGravityWellProjectile* Projectile = nullptr;
	if (ProjectileClass)
	{
		const FTransform SpawnTransform((Target - Origin).Rotation(), Origin);
		Projectile = World->SpawnActorDeferred<ANF_BossGravityWellProjectile>(ProjectileClass, SpawnTransform, Boss,
			nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Projectile)
		{
			Projectile->InitializeProjectile(Target, ProjectileSpeed);
			Projectile->OnLanded.AddUObject(this, &ThisClass::HandleProjectileLanded);
			Projectile->FinishSpawning(SpawnTransform);
			SpawnedProjectile = Projectile;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[BossGravityWell] Fire from %s to %s (travel %.2fs, projectile=%s)"),
		*Origin.ToString(), *Target.ToString(), TravelTime, *GetNameSafe(Projectile));
	if (FireCueTag.IsValid()) ExecuteBossSoundCue(FireCueTag, FireSound, Origin);
	OnProjectileFired(Origin, Target);
	if (!IsActive()) return;
	if (!Projectile)
	{
		// No projectile class: open the well where the projectile would have landed.
		HandleProjectileLanded(nullptr, Target);
	}
}

void UNFGA_BossGravityWell::HandleProjectileLanded(ANF_BossGravityWellProjectile* Projectile, const FVector& Location)
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (bLanded || !CheckBossAlive() || !World) return;
	bLanded = true;
	SpawnedProjectile.Reset();
	WellCenter = Location;
	// Pull until the explosion that was scheduled at launch.
	const float WellTime = World->GetTimerManager().IsTimerActive(PhaseTimer)
		? World->GetTimerManager().GetTimerRemaining(PhaseTimer) : 0.0f;
	if (WellTime <= 0.05f)
	{
		// Landed at/after the explosion time (very slow projectile): explode right away.
		World->GetTimerManager().ClearTimer(PhaseTimer);
		Explode();
		return;
	}

	SpawnedWell = ANF_BossGravityWell::SpawnWell(Boss, WellCenter, WellRadius, PullStrength, WellTime,
		CenterDeadZoneRatio);
	if (WellNiagara)
	{
		SpawnedWellNiagara = ANF_BossLoopingNiagara::SpawnEffect(Boss, WellNiagara, WellCenter, FRotator::ZeroRotator,
			WellNiagaraScale, WellNiagaraRadiusParameter, WellRadius, WellNiagaraPlayRate);
	}
	if (bDrawDebugSphere)
	{
		DrawDebugSphere(World, WellCenter, WellRadius, 24, FColor::Purple, false, WellTime, 0, 3.0f);
	}
	UE_LOG(LogTemp, Display, TEXT("[BossGravityWell] Well opened at %s (radius %.0f, pull %.0f, %.2fs until explosion)"),
		*WellCenter.ToString(), WellRadius, PullStrength, WellTime);
	if (WellStartCueTag.IsValid()) ExecuteBossSoundCue(WellStartCueTag, WellStartSound, WellCenter);
	OnGravityWellStarted(WellCenter);
}

void UNFGA_BossGravityWell::Explode()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!CheckBossAlive() || !World) return;

	// Projectile still in the air at the explosion time: explode at its target instead.
	if (SpawnedProjectile.IsValid())
	{
		SpawnedProjectile->OnLanded.RemoveAll(this);
		SpawnedProjectile->Destroy();
	}
	SpawnedProjectile.Reset();
	bLanded = true;
	if (SpawnedWell.IsValid()) SpawnedWell->StopWell();
	SpawnedWell.Reset();
	if (SpawnedWellNiagara.IsValid()) SpawnedWellNiagara->StopEffect();
	SpawnedWellNiagara.Reset();

	if (ExplosionNiagara)
	{
		ANF_BossNiagaraBurst::SpawnBurst(Boss, ExplosionNiagara, WellCenter, FRotator::ZeroRotator, ExplosionNiagaraScale,
			ExplosionNiagaraPlayRate);
	}
	if (ExplodeCueTag.IsValid()) ExecuteBossSoundCue(ExplodeCueTag, ExplodeSound, WellCenter);

	const float Radius = ExplosionRadius > 0.0f ? ExplosionRadius : WellRadius;
	const float FinalDamage = GetConfiguredDamage(DamageDataTag, Damage);
	const TSubclassOf<UGameplayEffect> EffectClass = ResolveDamageEffect(DamageEffectClass);
	int32 HitCount = 0;
	for (ANF_Player* Player : FindPlayersInRange(WellCenter, Radius))
	{
		if (!IsLivingPlayer(Player)) continue;
		ApplyEffectToActor(Player, MakeBossEffectSpec(EffectClass, DamageMagnitudeTag, FinalDamage));
		++HitCount;
	}
	if (bDrawDebugSphere)
	{
		DrawDebugSphere(World, WellCenter, Radius, 24, FColor::Red, false, 1.0f, 0, 5.0f);
	}
	UE_LOG(LogTemp, Display, TEXT("[BossGravityWell] Explosion at %s radius %.0f damage %.1f -> %d player(s)"),
		*WellCenter.ToString(), Radius, FinalDamage, HitCount);
	OnGravityWellExploded(WellCenter, HitCount);
	if (!IsActive()) return;
	if (RecoveryTime > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::FinishPattern, RecoveryTime, false);
	}
	else FinishPattern();
}

void UNFGA_BossGravityWell::FinishPattern()
{
	if (!IsActive()) return;
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNFGA_BossGravityWell::PlayFireMontage_Implementation()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !FireMontage) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		ANF_SkillCastVisual::SpawnForCast(Boss, Mesh->GetFName(), FireMontage,
			FMath::Max(FireMontagePlayRate, 0.01f), FireMontageStartSection);
	}
}

void UNFGA_BossGravityWell::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimer);
		World->GetTimerManager().ClearTimer(TurnTimer);
	}
	// Whatever is still alive (cancel / boss death) must not keep pulling players.
	if (SpawnedProjectile.IsValid())
	{
		SpawnedProjectile->OnLanded.RemoveAll(this);
		SpawnedProjectile->Destroy();
	}
	if (SpawnedWell.IsValid()) SpawnedWell->StopWell();
	if (SpawnedWellNiagara.IsValid()) SpawnedWellNiagara->StopEffect();
	SpawnedProjectile.Reset();
	SpawnedWell.Reset();
	SpawnedWellNiagara.Reset();
	bFired = false;
	bLanded = false;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
