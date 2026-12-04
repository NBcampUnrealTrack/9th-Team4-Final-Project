#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossSlamBurst.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GamePlay/Combat/Boss/NF_BossBase.h"
#include "GamePlay/Combat/GameplayCue/NF_BossNiagaraBurst.h"
#include "GamePlay/Combat/Projectiles/NF_BossLinearProjectile.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"
#include "GameplayEffect.h"
#include "GAS/Tags/NFTag_AttackType.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GAS/Tags/NFTag_BossDamage.h"
#include "GAS/Tags/NFGameplayCueTags.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "NiagaraSystem.h"
#include "Player/Character/NF_Player.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

UNFGA_BossSlamBurst::UNFGA_BossSlamBurst()
{
	DamageDataTag = NFTag_BossDamage::SlamBurst_Projectile;
	ImpactDamageDataTag = NFTag_BossDamage::SlamBurst_Impact;
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	ProjectileClass = ANF_BossLinearProjectile::StaticClass();
	WarningCueTag = NFGameplayCueTags::GameplayCue_Boss_SlamBurst_Warning;
	ImpactCueTag = NFGameplayCueTags::GameplayCue_Boss_SlamBurst_Impact;
	ReturnCueTag = NFGameplayCueTags::GameplayCue_Boss_SlamBurst_Return;
}

void UNFGA_BossSlamBurst::GetDamageDataTags(TArray<FGameplayTag>& OutTags) const
{
	Super::GetDamageDataTags(OutTags);
	if (bApplyImpactDamage && ImpactDamageDataTag.IsValid()) OutTags.AddUnique(ImpactDamageDataTag);
}

bool UNFGA_BossSlamBurst::IsLivingPlayer(const ANF_Player* Player)
{
	if (!IsValid(Player)) return false;
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(
		const_cast<ANF_Player*>(Player));
	return !ASC || !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
}

float UNFGA_BossSlamBurst::ToGameTime(const float AnimTime) const
{
	return FMath::Max(AnimTime, 0.0f) / FMath::Max(SlamMontagePlayRate, 0.01f);
}

FVector UNFGA_BossSlamBurst::ProjectToGround(const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!World) return Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossSlamBurstGround), false, GetBoss());
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.0f, 0.0f, 500.0f),
		Location - FVector(0.0f, 0.0f, 5000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint;
	}
	return Location;
}

FVector UNFGA_BossSlamBurst::GetMeshForward2D() const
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

FVector UNFGA_BossSlamBurst::ComputeImpactPoint() const
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss)) return FVector::ZeroVector;
	FVector Point = Boss->GetActorLocation();
	if (const USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		// Mesh-space offset so mesh scale/rotation in the BP are respected.
		Point = Mesh->GetComponentTransform().TransformPosition(ImpactMeshOffset);
	}
	return ProjectToGround(Point);
}

ANF_Player* UNFGA_BossSlamBurst::FindNearestLivingPlayer() const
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

void UNFGA_BossSlamBurst::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ANF_BossBase* Boss = GetBoss();
	if (!Boss || !ActorInfo || !ActorInfo->IsNetAuthority() || !ProjectileClass
		|| !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (!SlamMontage)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossSlamBurst] SlamMontage is empty on %s; running with FallbackSlamLength."),
			*GetNameSafe(GetClass()));
	}
	CurrentSlamIndex = 0;
	Projectiles.Reset();
	BeginSlam();
}

void UNFGA_BossSlamBurst::BeginSlam()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	ANF_Player* Target = bFaceNearestPlayer ? FindNearestLivingPlayer() : nullptr;
	if (!Target)
	{
		StartSlamMontage();
		return;
	}
	// Rotate the actor by the yaw between the current mesh front and the direction to the target.
	FVector ToTarget = Target->GetActorLocation() - Boss->GetActorLocation();
	ToTarget.Z = 0.0f;
	if (ToTarget.IsNearlyZero())
	{
		StartSlamMontage();
		return;
	}
	TurnFromYaw = Boss->GetActorRotation().Yaw;
	TurnDeltaYaw = FRotator::NormalizeAxis(ToTarget.Rotation().Yaw - GetMeshForward2D().Rotation().Yaw);
	TurnStartTime = World->GetTimeSeconds();
	UE_LOG(LogTemp, Display, TEXT("[BossSlamBurst] Slam %d/%d face %s (delta %.1f deg)"),
		CurrentSlamIndex + 1, FMath::Max(SlamCount, 1), *GetNameSafe(Target), TurnDeltaYaw);
	if (TurnDuration <= 0.0f || FMath::IsNearlyZero(TurnDeltaYaw, 1.0f))
	{
		const FRotator Current = Boss->GetActorRotation();
		Boss->SetActorRotation(FRotator(Current.Pitch, TurnFromYaw + TurnDeltaYaw, Current.Roll));
		StartSlamMontage();
		return;
	}
	World->GetTimerManager().SetTimer(TurnTimer, this, &ThisClass::UpdateTurn, 1.0f / 60.0f, true);
}

void UNFGA_BossSlamBurst::UpdateTurn()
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
	StartSlamMontage();
}

void UNFGA_BossSlamBurst::StartSlamMontage()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	MontageStartTime = World->GetTimeSeconds();
	PlaySlamMontage(CurrentSlamIndex);
	if (!IsActive()) return;

	FTimerManager& Timers = World->GetTimerManager();
	if (const float WarningDelay = ToGameTime(WarningSoundTime); WarningDelay > 0.0f)
	{
		Timers.SetTimer(WarningSoundTimer, this, &ThisClass::PlayWarningSound, WarningDelay, false);
	}
	else PlayWarningSound();
	if (const float ReturnDelay = ToGameTime(ReturnSoundTime); ReturnDelay > 0.0f)
	{
		Timers.SetTimer(ReturnSoundTimer, this, &ThisClass::PlayReturnSound, ReturnDelay, false);
	}
	else PlayReturnSound();
	if (!IsActive()) return;

	const float Delay = ToGameTime(ImpactTime);
	if (Delay > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::Impact, Delay, false);
	}
	else Impact();
}

void UNFGA_BossSlamBurst::Impact()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	const FVector Center = ComputeImpactPoint();
	if (ImpactNiagara)
	{
		ANF_BossNiagaraBurst::SpawnBurst(Boss, ImpactNiagara, Center, FRotator::ZeroRotator, ImpactNiagaraScale);
	}
	if (bApplyImpactDamage) ApplyImpactDamage(Center);
	const float BaseYaw = GetMeshForward2D().Rotation().Yaw + ProjectileAngleOffset
		+ ProjectileAngleStepPerSlam * CurrentSlamIndex;
	FireProjectiles(Center, BaseYaw);
	PlayRandomSlamSound(ImpactCueTag, ImpactSounds, Center);
	OnSlamImpact(CurrentSlamIndex, Center);
	if (!IsActive()) return;

	// Let the montage finish before the next slam.
	const float MontageLength = SlamMontage ? ToGameTime(SlamMontage->GetPlayLength()) : ToGameTime(FallbackSlamLength);
	const float Remaining = FMath::Max(MontageLength - static_cast<float>(World->GetTimeSeconds() - MontageStartTime), 0.0f)
		+ FMath::Max(SlamInterval, 0.0f);
	if (Remaining > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::FinishSlam, Remaining, false);
	}
	else FinishSlam();
}

void UNFGA_BossSlamBurst::FireProjectiles(const FVector& Center, const float BaseYaw)
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsValid(Boss) || !World || !ProjectileClass) return;

	const FGameplayEffectSpecHandle DamageSpec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass),
		DamageMagnitudeTag, GetConfiguredDamage(DamageDataTag, Damage));
	const int32 Count = FMath::Clamp(ProjectileCount, 1, 64);
	const float Step = 360.0f / Count;
	int32 Spawned = 0;
	Projectiles.RemoveAll([](const TWeakObjectPtr<ANF_BossLinearProjectile>& P) { return !P.IsValid(); });
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FRotator Rotation(0.0f, BaseYaw + Step * Index, 0.0f);
		const FVector Direction = Rotation.Vector();
		const FVector Location = Center + Direction * ProjectileSpawnRadius + FVector(0.0f, 0.0f, ProjectileHeight);
		const FTransform Transform(Rotation, Location);
		auto* Projectile = World->SpawnActorDeferred<ANF_BossLinearProjectile>(ProjectileClass, Transform, Boss,
			nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Projectile) continue;
		Projectile->InitializeProjectile(Direction, ProjectileSpeed, ProjectileMaxDistance, ProjectileHitRadius, DamageSpec);
		if (bProjectileFollowGround) Projectile->EnableGroundFollow(ProjectileHeight, ProjectileMaxStepHeight);
		if (ProjectileHomingRadius > 0.0f) Projectile->EnableProximityHoming(ProjectileHomingRadius, ProjectileHomingTurnRate);
		Projectile->FinishSpawning(Transform);
		Projectiles.Add(Projectile);
		++Spawned;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossSlamBurst] Slam %d/%d impact at %s; %d/%d projectile(s)"),
		CurrentSlamIndex + 1, FMath::Max(SlamCount, 1), *Center.ToString(), Spawned, Count);
}

void UNFGA_BossSlamBurst::ApplyImpactDamage(const FVector& Center)
{
	UWorld* World = GetWorld();
	if (!World) return;

	const float Radius = FMath::Max(ImpactDamageRadius, 1.0f);
	const float HalfHeight = FMath::Max(ImpactDamageHalfHeight, 1.0f);
	if (bDrawImpactDebug)
	{
		DrawDebugCylinder(World, Center - FVector(0.0f, 0.0f, HalfHeight), Center + FVector(0.0f, 0.0f, HalfHeight),
			Radius, 32, FColor::Red, false, 1.5f);
	}

	const FGameplayEffectSpecHandle DamageSpec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass),
		DamageMagnitudeTag, GetConfiguredDamage(ImpactDamageDataTag, ImpactDamage));
	// The slam circle is a melee hit (the projectiles are not).
	if (DamageSpec.IsValid()) DamageSpec.Data->AddDynamicAssetTag(NFTag_AttackType::Attack_Type_Melee);
	int32 HitCount = 0;
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		if (!IsLivingPlayer(Player)) continue;
		const FVector PlayerLocation = Player->GetActorLocation();
		if (FVector::DistSquared2D(PlayerLocation, Center) > FMath::Square(Radius)
			|| FMath::Abs(PlayerLocation.Z - Center.Z) > HalfHeight)
		{
			continue;
		}
		ApplyEffectToActor(Player, DamageSpec);
		++HitCount;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossSlamBurst] Slam %d/%d impact hit %d player(s) Radius=%.1f"),
		CurrentSlamIndex + 1, FMath::Max(SlamCount, 1), HitCount, Radius);
}

void UNFGA_BossSlamBurst::PlayWarningSound()
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || Boss->IsDefeated()) return;
	PlayRandomSlamSound(WarningCueTag, WarningSounds, Boss->GetActorLocation());
}

void UNFGA_BossSlamBurst::PlayReturnSound()
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || Boss->IsDefeated()) return;
	PlayRandomSlamSound(ReturnCueTag, ReturnSounds, Boss->GetActorLocation());
}

void UNFGA_BossSlamBurst::PlayRandomSlamSound(const FGameplayTag& CueTag, const TArray<TObjectPtr<USoundBase>>& Sounds,
	const FVector& Location) const
{
	// No cue tag: nothing plays (an empty tag would otherwise fall back to the generic GameplayCue.Sound route).
	if (!CueTag.IsValid()) return;
	TArray<USoundBase*, TInlineAllocator<4>> Candidates;
	for (USoundBase* Sound : Sounds)
	{
		if (IsValid(Sound)) Candidates.Add(Sound);
	}
	// The server picks the sound so every client hears the same one; UNFGC_Sound plays it via PlaySFXAtLocation.
	USoundBase* Picked = Candidates.Num() > 0 ? Candidates[FMath::RandHelper(Candidates.Num())] : nullptr;
	ExecuteBossSoundCue(CueTag, Picked, Location);
}

void UNFGA_BossSlamBurst::FinishSlam()
{
	if (!IsActive()) return;
	++CurrentSlamIndex;
	if (CurrentSlamIndex < FMath::Max(SlamCount, 1))
	{
		BeginSlam();
		return;
	}
	// Projectiles already in flight keep flying after a normal end.
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNFGA_BossSlamBurst::PlaySlamMontage_Implementation(int32 SlamIndex)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !SlamMontage) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		ANF_SkillCastVisual::SpawnForCast(Boss, Mesh->GetFName(), SlamMontage,
			FMath::Max(SlamMontagePlayRate, 0.01f), SlamMontageStartSection);
	}
}

void UNFGA_BossSlamBurst::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimer);
		World->GetTimerManager().ClearTimer(TurnTimer);
		World->GetTimerManager().ClearTimer(WarningSoundTimer);
		World->GetTimerManager().ClearTimer(ReturnSoundTimer);
	}
	// Cancel (boss death, StateTree abort) removes the projectiles still in flight.
	if (bWasCancelled)
	{
		for (const TWeakObjectPtr<ANF_BossLinearProjectile>& Projectile : Projectiles)
		{
			if (Projectile.IsValid()) Projectile->Destroy();
		}
	}
	Projectiles.Reset();
	CurrentSlamIndex = 0;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
