#include "NFGA_BossBurrowBomber.h"
#include "Common/GAS/Tags/NFTag_BossDamage.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Enemy/Boss/Character/NF_BossBase.h"
#include "Enemy/Boss/GAS/GameplayCue/NF_BossLineExplosionChain.h"
#include "Enemy/Boss/GAS/GameplayCue/NF_BossLineTelegraph.h"
#include "Enemy/Boss/Combat/Projectile/NF_BossHomingProjectile.h"
#include "Common/GAS/GEManager/Data/NF_BossGEDataAsset.h"
#include "GamePlay/Skill/Presentation/NF_SkillCastVisual.h"
#include "GameplayEffect.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"
#include "Common/GAS/Tags/NFTag_AttackType.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraSystem.h"
#include "Player/Character/NF_Player.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UNFGA_BossBurrowBomber::UNFGA_BossBurrowBomber()
{
	DamageDataTag = NFTag_BossDamage::BurrowBomber_Bomb;
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	EmergeCueTag = NFGameplayCueTags::GameplayCue_Boss_BurrowBomber_Emerge;
	MissileDamageDataTag = NFTag_BossDamage::BurrowBomber_Missile;
	MissileClass = ANF_BossHomingProjectile::StaticClass();
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LineTelegraph(
		TEXT("/Game/ProjectNF/Dev/GamePlay/Boss/M_BossLineTelegraph.M_BossLineTelegraph"));
	PathWarningMaterial = LineTelegraph.Object;
}

void UNFGA_BossBurrowBomber::GetDamageDataTags(TArray<FGameplayTag>& OutTags) const
{
	Super::GetDamageDataTags(OutTags);
	if (bFireArenaMissiles && MissileDamageDataTag.IsValid()) OutTags.AddUnique(MissileDamageDataTag);
}

bool UNFGA_BossBurrowBomber::IsInArena(const FVector& Location) const
{
	return FMath::Abs(Location.X - ArenaCenter.X) <= FMath::Max(ArenaHalfExtent.X, 0.0f)
		&& FMath::Abs(Location.Y - ArenaCenter.Y) <= FMath::Max(ArenaHalfExtent.Y, 0.0f);
}

void UNFGA_BossBurrowBomber::StartArenaMissiles()
{
	UWorld* World = GetWorld();
	if (!bFireArenaMissiles || !MissileClass || !World || !IsActive()) return;
	World->GetTimerManager().ClearTimer(MissileTimer);
	MissileTargets.Reset();
	MissileWavesFired = 0;
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		if (IsLivingPlayer(*It) && IsInArena(It->GetActorLocation())) MissileTargets.Add(*It);
	}
	UE_LOG(LogTemp, Display, TEXT("[BossBurrowBomber] Repeat %d arena missiles: %d player(s) x %d"),
		CurrentRepeatIndex + 1, MissileTargets.Num(), FMath::Max(MissilesPerPlayer, 1));
	if (MissileTargets.IsEmpty()) return;
	FireArenaMissileWave();
}

void UNFGA_BossBurrowBomber::FireArenaMissileWave()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority() || Boss->IsDefeated()) return;

	// Launch point: optional mesh socket, else the boss location, plus a world offset.
	FVector LaunchLocation = Boss->GetActorLocation();
	if (const USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh();
		IsValid(Mesh) && !MissileLaunchSocket.IsNone() && Mesh->DoesSocketExist(MissileLaunchSocket))
	{
		LaunchLocation = Mesh->GetSocketLocation(MissileLaunchSocket);
	}
	LaunchLocation += MissileLaunchOffset;

	const FGameplayEffectSpecHandle DamageSpec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass), DamageMagnitudeTag,
		GetConfiguredDamage(MissileDamageDataTag, MissileDamage));
	FGameplayEffectSpecHandle AirborneSpec;
	if (MissileAirborneLaunchVelocity > 0.0f)
	{
		AirborneSpec = MakeBossEffectSpec(
			ResolveBossEffect(nullptr, &UNF_BossGEDataAsset::BossAirborneEffectClass, TEXT("BossAirborneEffectClass")),
			FGameplayTag(), 0.0f);
		if (AirborneSpec.IsValid()) AirborneSpec.Data->SetDuration(1.0f, true);
	}
	if (!DamageSpec.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossBurrowBomber] Arena missiles skipped: invalid damage spec."));
		return;
	}

	int32 Fired = 0;
	for (const TWeakObjectPtr<ANF_Player>& WeakTarget : MissileTargets)
	{
		ANF_Player* Target = WeakTarget.Get();
		if (!IsLivingPlayer(Target)) continue;
		const FVector ToTarget = Target->GetActorLocation() - LaunchLocation;
		const FTransform Transform(ToTarget.IsNearlyZero() ? Boss->GetActorRotation() : ToTarget.Rotation(), LaunchLocation);
		auto* Missile = World->SpawnActorDeferred<ANF_BossHomingProjectile>(MissileClass, Transform, Boss, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Missile) continue;
		Missile->InitializeProjectile(Target, MissileSpeed, MissileDetectionRadius, MissileExplosionRadius,
			MissileAirborneLaunchVelocity, DamageSpec, AirborneSpec);
		Missile->SetTrackingLifetime(MissileLifetime);
		Missile->FinishSpawning(Transform);
		Missiles.Add(Missile);
		++Fired;
		if (!IsActive()) return;
	}
	++MissileWavesFired;
	Missiles.RemoveAll([](const TWeakObjectPtr<ANF_BossHomingProjectile>& Missile) { return !Missile.IsValid(); });
	UE_LOG(LogTemp, Display, TEXT("[BossBurrowBomber] Missile wave %d/%d fired %d"),
		MissileWavesFired, FMath::Max(MissilesPerPlayer, 1), Fired);

	if (MissileWavesFired < FMath::Max(MissilesPerPlayer, 1))
	{
		if (MissileShotInterval > 0.0f)
		{
			World->GetTimerManager().SetTimer(MissileTimer, this, &ThisClass::FireArenaMissileWave, MissileShotInterval, false);
		}
		else FireArenaMissileWave();
	}
}

bool UNFGA_BossBurrowBomber::IsLivingPlayer(const ANF_Player* Player)
{
	if (!IsValid(Player)) return false;
	const UAbilitySystemComponent* ASC =
		UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<ANF_Player*>(Player));
	return !ASC || !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
}

float UNFGA_BossBurrowBomber::ToGameTime(const float AnimTime) const
{
	return FMath::Max(AnimTime, 0.0f) / FMath::Max(LeapMontagePlayRate, 0.01f);
}

float UNFGA_BossBurrowBomber::GetLeapGameDuration() const
{
	const float AnimLength = LeapMontage ? LeapMontage->GetPlayLength()
		: FMath::Max(LeapTrajectory.Num() - 1, 0) * TrajectorySampleInterval;
	return ToGameTime(AnimLength);
}

bool UNFGA_BossBurrowBomber::SampleTrajectory(const float AnimTime, FVector& OutActorSpacePoint) const
{
	if (LeapTrajectory.IsEmpty()) return false;
	const float Position = FMath::Max(AnimTime, 0.0f) / FMath::Max(TrajectorySampleInterval, 0.001f);
	const int32 Index = FMath::FloorToInt(Position);
	if (Index >= LeapTrajectory.Num() - 1)
	{
		OutActorSpacePoint = LeapTrajectory.Last();
		return true;
	}
	OutActorSpacePoint = FMath::Lerp(LeapTrajectory[Index], LeapTrajectory[Index + 1], Position - Index);
	return true;
}

float UNFGA_BossBurrowBomber::ResolveEmergeTime() const
{
	if (EmergeTime >= 0.0f) return EmergeTime;
	// Auto: first baked sample where the body's highest point is above the boss's ground.
	for (int32 Index = 0; Index < LeapTrajectory.Num(); ++Index)
	{
		if (LeapTrajectory[Index].Z >= 0.0f) return Index * TrajectorySampleInterval;
	}
	return 0.0f;
}

FVector UNFGA_BossBurrowBomber::ProjectToGround(const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!World) return Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossBurrowBomberGround), false, GetBoss());
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.0f, 0.0f, 100.0f),
		Location - FVector(0.0f, 0.0f, 10000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint;
	}
	return Location;
}

ANF_Player* UNFGA_BossBurrowBomber::PickRandomTarget() const
{
	const ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!Boss || !World) return nullptr;
	TArray<ANF_Player*> Candidates;
	const float RangeSquared = FMath::Square(FMath::Max(TargetRange, 1.0f));
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		if (IsLivingPlayer(Player) && IsInBossArena(Player) && FVector::DistSquared(Player->GetActorLocation(), Boss->GetActorLocation()) <= RangeSquared)
		{
			Candidates.Add(Player);
		}
	}
	return Candidates.IsEmpty() ? nullptr : Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
}

void UNFGA_BossBurrowBomber::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ANF_BossBase* Boss = GetBoss();
	if (!Boss || !ActorInfo || !ActorInfo->IsNetAuthority() || !PathWarningMaterial
		|| !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (LeapTrajectory.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("[BossBurrowBomber] %s has no baked LeapTrajectory; the line cannot be placed."),
			*GetNameSafe(GetClass()));
	}
	StartYaw = Boss->GetActorRotation().Yaw;
	CurrentRepeatIndex = 0;
	Missiles.Reset();
	// 도약하는 몸통이 부딪힌 플레이어를 지형 밖으로 밀어내지 않도록 패턴 동안 플레이어와는 Overlap으로 둔다. EndAbility에서 되돌린다.
	Boss->SetMeshIgnoresPlayers(true);
	ArenaCenter =Boss->GetActorLocation() + FVector(ArenaCenterOffset.X, ArenaCenterOffset.Y, 0.0f);
#if ENABLE_DRAW_DEBUG
	if (bFireArenaMissiles && bDrawArenaDebug)
	{
		DrawDebugBox(GetWorld(), ArenaCenter, FVector(ArenaHalfExtent.X, ArenaHalfExtent.Y, 500.0f), FColor::Orange,
			false, 10.0f, 0, 20.0f);
	}
#endif
	BeginRepetition();
}

void UNFGA_BossBurrowBomber::BeginRepetition()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	// A new random target every repetition. The leap length is fixed by the animation,
	// so a farther target only decides the direction.
	ANF_Player* Target = PickRandomTarget();
	CurrentTarget = Target;
	if (!Target)
	{
		UE_LOG(LogTemp, Display, TEXT("[BossBurrowBomber] No target in range at repeat %d; returning to start yaw."),
			CurrentRepeatIndex + 1);
		StartTurn(StartYaw, true);
		return;
	}
	StartArenaMissiles();
	if (!IsActive()) return;
	const FVector ToTarget = Target->GetActorLocation() - Boss->GetActorLocation();
	const float FacingYaw = ToTarget.IsNearlyZero() ? Boss->GetActorRotation().Yaw
		: ToTarget.Rotation().Yaw - LeapYawOffset;
	UE_LOG(LogTemp, Display, TEXT("[BossBurrowBomber] Repeat %d/%d Target=%s Yaw=%.1f"),
		CurrentRepeatIndex + 1, FMath::Max(RepeatCount, 1), *GetNameSafe(Target), FacingYaw);
	StartTurn(FacingYaw, false);
}

void UNFGA_BossBurrowBomber::ShowPathWarning()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	// The boss does not move or turn during the leap, so this transform maps every baked sample to the world.
	LeapTransform = FTransform(FRotator(0.0f, Boss->GetActorRotation().Yaw, 0.0f), Boss->GetActorLocation());

	// The line spans the ground the body travels over between PathStartTime and PathEndTime.
	const FVector LeapDir = FRotator(0.0f, LeapYawOffset, 0.0f).Vector();
	const FVector SideDir = FRotator(0.0f, LeapYawOffset + 90.0f, 0.0f).Vector();
	float MinAlong = TNumericLimits<float>::Max(), MaxAlong = TNumericLimits<float>::Lowest();
	float SideSum = 0.0f;
	int32 SampleCount = 0;
	const float Step = FMath::Max(TrajectorySampleInterval, 0.001f);
	const float FromTime = FMath::Min(PathStartTime, PathEndTime);
	const float ToTime = FMath::Max(PathStartTime, PathEndTime);
	for (float Time = FromTime; Time <= ToTime + KINDA_SMALL_NUMBER; Time += Step)
	{
		FVector Local;
		if (!SampleTrajectory(Time, Local)) break;
		const FVector Flat(Local.X, Local.Y, 0.0f);
		const float Along = FVector::DotProduct(Flat, LeapDir);
		MinAlong = FMath::Min(MinAlong, Along);
		MaxAlong = FMath::Max(MaxAlong, Along);
		SideSum += FVector::DotProduct(Flat, SideDir);
		++SampleCount;
	}

	DestroyPathWarning();
	bHasLine = SampleCount > 0;
	if (bHasLine && bExtendLineToTarget)
	{
		// Locked at warning time like the rest of the line, so the player can still dodge.
		if (const ANF_Player* Target = CurrentTarget.Get(); IsLivingPlayer(Target))
		{
			const FVector LocalTarget = LeapTransform.InverseTransformPosition(Target->GetActorLocation());
			const float TargetAlong = FVector::DotProduct(FVector(LocalTarget.X, LocalTarget.Y, 0.0f), LeapDir);
			const float Reach = FMath::Min(TargetAlong, FMath::Max(MaxExtendedLineLength, 0.0f));
			if (Reach > MaxAlong)
			{
				UE_LOG(LogTemp, Display, TEXT("[BossBurrowBomber] Line extended %.0f -> %.0f cm toward %s"),
					MaxAlong, Reach, *GetNameSafe(Target));
				MaxAlong = Reach;
			}
		}
	}
	if (bHasLine)
	{
		const float Side = SideSum / SampleCount;
		const float Pad = FMath::Max(LineEndPadding, 0.0f);
		const FVector LocalStart = LeapDir * (MinAlong - Pad) + SideDir * Side;
		const FVector LocalEnd = LeapDir * (MaxAlong + Pad) + SideDir * Side;
		// High enough to find a floor above the boss too (pit centre -> outer ring is +500 cm).
		const FVector Lift(0.0f, 0.0f, 1000.0f);
		LineStart = ProjectToGround(LeapTransform.TransformPosition(LocalStart) + Lift);
		LineEnd = ProjectToGround(LeapTransform.TransformPosition(LocalEnd) + Lift);
		const float Yaw = LeapTransform.Rotator().Yaw + LeapYawOffset;
		const FVector Center = (LineStart + LineEnd) * 0.5f;
		const float HalfLength = FVector::Dist2D(LineStart, LineEnd) * 0.5f;
		LineExtent = FVector(FMath::Max(HalfLength, 1.0f), FMath::Max(LineWidth, 1.0f) * 0.5f, FMath::Max(LineHalfHeight, 1.0f));
		LineBoxTransform = FTransform(FRotator(0.0f, Yaw, 0.0f), Center);

		const FTransform DecalTransform(FRotator(-90.0f, Yaw, 0.0f), Center);
		PathWarning = World->SpawnActorDeferred<ANF_BossLineTelegraph>(ANF_BossLineTelegraph::StaticClass(),
			DecalTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (PathWarning)
		{
			PathWarning->Initialize(PathWarningMaterial, LineExtent);
			PathWarning->FinishSpawning(DecalTransform);
		}
		else
		{
			// Never damage a line that was not warned.
			bHasLine = false;
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossBurrowBomber] No trajectory samples for the line; check the baked trajectory."));
	}

	if (PathWarningLeadTime > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::StartLeap, PathWarningLeadTime, false);
	}
	else StartLeap();
}

void UNFGA_BossBurrowBomber::StartLeap()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	PlayLeapMontage(CurrentRepeatIndex);
	if (!IsActive()) return;

	FTimerManager& Timers = World->GetTimerManager();
	Timers.SetTimer(EmergeTimer, this, &ThisClass::PlayEmerge, FMath::Max(ToGameTime(ResolveEmergeTime()), 0.001f), false);
	Timers.SetTimer(StrikeTimer, this, &ThisClass::StrikeLine, FMath::Max(ToGameTime(LineStrikeTime), 0.001f), false);
	// Wait for both the montage and the hit before the next repetition.
	const float Duration = FMath::Max(GetLeapGameDuration(), ToGameTime(LineStrikeTime) + 0.01f);
	Timers.SetTimer(PhaseTimer, this, &ThisClass::FinishLeap, FMath::Max(Duration, 0.01f), false);
}

void UNFGA_BossBurrowBomber::PlayEmerge()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !EmergeCueTag.IsValid()) return;
	FVector Local;
	const FVector Location = SampleTrajectory(ResolveEmergeTime(), Local)
		? ProjectToGround(LeapTransform.TransformPosition(FVector(Local.X, Local.Y, 0.0f)) + FVector(0.0f, 0.0f, 400.0f))
		: Boss->GetActorLocation();
	// The GC Blueprint (GC_Boss_BurrowBomber_Emerge) chooses the sound in Play Cue Sound.
	UE_LOG(LogTemp, Display, TEXT("[BossBurrowBomber] Emerge cue %s at %s"), *EmergeCueTag.ToString(), *Location.ToString());
	ExecuteBossSoundCue(EmergeCueTag, nullptr, Location);
}

void UNFGA_BossBurrowBomber::StrikeLine()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	DestroyPathWarning();
	if (!bHasLine) return;
	bHasLine = false;

	PlayLineNiagara(CurrentRepeatIndex, LineStart, LineEnd);
	if (!IsActive()) return;

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, LineBoxTransform.GetLocation(), LineBoxTransform.GetRotation(),
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(LineExtent));
	TSet<ANF_Player*> Victims;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (ANF_Player* Player = Cast<ANF_Player>(Overlap.GetActor()); IsLivingPlayer(Player)) Victims.Add(Player);
	}
	const FGameplayEffectSpecHandle Spec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass), DamageMagnitudeTag,
		GetConfiguredDamage(DamageDataTag, LineDamage));
	if (Spec.IsValid()) Spec.Data->AddDynamicAssetTag(NFTag_AttackType::Attack_Type_Melee);
	for (ANF_Player* Player : Victims)
	{
		ApplyEffectToActor(Player, Spec);
		if (!IsActive()) return;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossBurrowBomber] Line %d/%d hit %d player(s)"),
		CurrentRepeatIndex + 1, FMath::Max(RepeatCount, 1), Victims.Num());
}

void UNFGA_BossBurrowBomber::FinishLeap()
{
	if (!IsActive()) return;
	DestroyPathWarning();
	++CurrentRepeatIndex;
	if (CurrentRepeatIndex < FMath::Max(RepeatCount, 1))
	{
		if (RepeatInterval > 0.0f)
		{
			GetWorld()->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::BeginRepetition, RepeatInterval, false);
		}
		else BeginRepetition();
		return;
	}
	// All repetitions done: turn back to the starting yaw, then end.
	StartTurn(StartYaw, true);
}

void UNFGA_BossBurrowBomber::StartTurn(const float TargetYaw, const bool bFinalReturn)
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World) return;
	TurnFromYaw = Boss->GetActorRotation().Yaw;
	TurnDeltaYaw = FRotator::NormalizeAxis(TargetYaw - TurnFromYaw);
	TurnStartTime = World->GetTimeSeconds();
	bTurnIsFinalReturn = bFinalReturn;
	if (TurnDuration <= 0.0f || FMath::IsNearlyZero(TurnDeltaYaw))
	{
		Boss->SetActorRotation(FRotator(0.0f, TurnFromYaw + TurnDeltaYaw, 0.0f));
		bFinalReturn ? FinishPattern() : ShowPathWarning();
		return;
	}
	World->GetTimerManager().SetTimer(TurnTimer, this, &ThisClass::UpdateTurn, 1.0f / 60.0f, true);
}

void UNFGA_BossBurrowBomber::UpdateTurn()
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
	Boss->SetActorRotation(FRotator(Current.Pitch,
		TurnFromYaw + TurnDeltaYaw * FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f), Current.Roll));
	if (Alpha < 1.0f) return;
	World->GetTimerManager().ClearTimer(TurnTimer);
	bTurnIsFinalReturn ? FinishPattern() : ShowPathWarning();
}

void UNFGA_BossBurrowBomber::FinishPattern()
{
	if (IsActive()) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNFGA_BossBurrowBomber::DestroyPathWarning()
{
	if (IsValid(PathWarning)) PathWarning->Destroy();
	PathWarning = nullptr;
}

void UNFGA_BossBurrowBomber::PlayLeapMontage_Implementation(int32 InRepeatIndex)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !LeapMontage) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		Boss->PlayCastMontage(LeapMontage,
			FMath::Max(LeapMontagePlayRate, 0.01f), LeapMontageStartSection);
	}
}

void UNFGA_BossBurrowBomber::PlayLineNiagara_Implementation(int32 InRepeatIndex, FVector Start, FVector End)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss) || !Boss->HasAuthority() || !ChainNiagaraSystem) return;
	FNF_BossLineChainParams Params;
	Params.System = ChainNiagaraSystem;
	Params.Start = Start;
	Params.End = End;
	Params.Spacing = FMath::Max(ChainSpacing, 10.0f);
	Params.Interval = FMath::Max(ChainInterval, 0.0f);
	Params.Scale = ChainScale;
	ANF_BossLineExplosionChain::SpawnChain(Boss, Params);
}

void UNFGA_BossBurrowBomber::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		FTimerManager& Timers = World->GetTimerManager();
		Timers.ClearTimer(PhaseTimer);
		Timers.ClearTimer(TurnTimer);
		Timers.ClearTimer(EmergeTimer);
		Timers.ClearTimer(StrikeTimer);
		Timers.ClearTimer(MissileTimer);
	}
	DestroyPathWarning();
	bHasLine = false;
	MissileTargets.Reset();
	// Missiles in flight finish on their own after a normal end; a cancelled pattern removes them.
	if (bWasCancelled)
	{
		for (const TWeakObjectPtr<ANF_BossHomingProjectile>& Missile : Missiles)
		{
			if (Missile.IsValid()) Missile->Destroy();
		}
	}
	Missiles.Reset();
	// Montages already playing on clients are left to finish. A cancelled pattern restores the starting yaw.
	if (bWasCancelled)
	{
		if (ANF_BossBase* Boss = GetBoss(); IsValid(Boss) && Boss->HasAuthority() && !Boss->IsDefeated())
		{
			Boss->SetActorRotation(FRotator(0.0f, StartYaw, 0.0f));
		}
	}
	CurrentRepeatIndex = 0;
	if (ANF_BossBase* Boss = GetBoss(); IsValid(Boss) && Boss->HasAuthority()) Boss->SetMeshIgnoresPlayers(false);
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
