#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossBurrowBomber.h"
#include "GAS/Tags/NFTag_BossDamage.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GamePlay/Combat/Boss/NF_BossBase.h"
#include "GamePlay/Combat/GameplayCue/NF_BossLineTelegraph.h"
#include "GamePlay/Combat/Projectiles/NF_BossAreaProjectile.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"
#include "GAS/Effects/NF_CommonDamageEffects.h"
#include "GAS/Tags/NFGameplayCueTags.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "Materials/MaterialInterface.h"
#include "Player/Character/NF_Player.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UNFGA_BossBurrowBomber::UNFGA_BossBurrowBomber()
{
	DamageDataTag = NFTag_BossDamage::BurrowBomber_Bomb;
	DamageEffectClass = UNFGE_CommonDamage::StaticClass();
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	BombProjectileClass = ANF_BossAreaProjectile::StaticClass();
	BombImpactCueTag = NFGameplayCueTags::GameplayCue_Boss_BurrowBomber_Impact;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LineTelegraph(
		TEXT("/Game/ProjectNF/Dev/GamePlay/Boss/M_BossLineTelegraph.M_BossLineTelegraph"));
	PathWarningMaterial = LineTelegraph.Object;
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
		if (IsLivingPlayer(Player) && FVector::DistSquared(Player->GetActorLocation(), Boss->GetActorLocation()) <= RangeSquared)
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
	if (!Boss || !ActorInfo || !ActorInfo->IsNetAuthority() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	if (LeapTrajectory.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("[BossBurrowBomber] %s has no baked LeapTrajectory; bombs cannot be placed."),
			*GetNameSafe(GetClass()));
	}
	StartYaw = Boss->GetActorRotation().Yaw;
	CurrentRepeatIndex = 0;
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
	const ANF_Player* Target = PickRandomTarget();
	if (!Target)
	{
		UE_LOG(LogTemp, Display, TEXT("[BossBurrowBomber] No target in range at repeat %d; returning to start yaw."),
			CurrentRepeatIndex + 1);
		StartTurn(StartYaw, true);
		return;
	}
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

	// Warn exactly the ground strip the bombs of this leap can land on.
	const FVector LeapDir = FRotator(0.0f, LeapYawOffset, 0.0f).Vector();
	const FVector SideDir = FRotator(0.0f, LeapYawOffset + 90.0f, 0.0f).Vector();
	float MinAlong = TNumericLimits<float>::Max(), MaxAlong = TNumericLimits<float>::Lowest();
	float MinSide = TNumericLimits<float>::Max(), MaxSide = TNumericLimits<float>::Lowest();
	const int32 Count = FMath::Max(BombCount, 1);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Alpha = Count > 1 ? static_cast<float>(Index) / (Count - 1) : 0.0f;
		FVector Local;
		if (!SampleTrajectory(FMath::Lerp(BombDropStartTime, BombDropEndTime, Alpha), Local) || Local.Z < MinDropHeight) continue;
		const FVector Flat(Local.X, Local.Y, 0.0f);
		MinAlong = FMath::Min(MinAlong, FVector::DotProduct(Flat, LeapDir));
		MaxAlong = FMath::Max(MaxAlong, FVector::DotProduct(Flat, LeapDir));
		MinSide = FMath::Min(MinSide, FVector::DotProduct(Flat, SideDir));
		MaxSide = FMath::Max(MaxSide, FVector::DotProduct(Flat, SideDir));
	}

	DestroyPathWarning();
	if (MinAlong <= MaxAlong)
	{
		const float Pad = FMath::Max(BombRadius, 1.0f);
		const float HalfLength = (MaxAlong - MinAlong) * 0.5f + Pad;
		const float HalfWidth = (MaxSide - MinSide) * 0.5f + Pad + PathWidthMargin;
		const FVector LocalCenter = LeapDir * ((MinAlong + MaxAlong) * 0.5f) + SideDir * ((MinSide + MaxSide) * 0.5f);
		const FVector Center = ProjectToGround(LeapTransform.TransformPosition(LocalCenter) + FVector(0.0f, 0.0f, 400.0f));
		const FTransform DecalTransform(FRotator(-90.0f, LeapTransform.Rotator().Yaw + LeapYawOffset, 0.0f), Center);
		PathWarning = World->SpawnActorDeferred<ANF_BossLineTelegraph>(ANF_BossLineTelegraph::StaticClass(),
			DecalTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (PathWarning)
		{
			PathWarning->Initialize(PathWarningMaterial, FVector(HalfLength, HalfWidth, 300.0f));
			PathWarning->FinishSpawning(DecalTransform);
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossBurrowBomber] No bomb drop point is above MinDropHeight; check the baked trajectory and drop times."));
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
	for (FTimerHandle& Timer : BombTimers) Timers.ClearTimer(Timer);
	const int32 Count = FMath::Max(BombCount, 1);
	BombTimers.SetNum(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Alpha = Count > 1 ? static_cast<float>(Index) / (Count - 1) : 0.0f;
		const float Delay = ToGameTime(FMath::Lerp(BombDropStartTime, BombDropEndTime, Alpha));
		Timers.SetTimer(BombTimers[Index], FTimerDelegate::CreateUObject(this, &ThisClass::DropBomb, Index),
			FMath::Max(Delay, 0.001f), false);
	}
	Timers.SetTimer(PhaseTimer, this, &ThisClass::FinishLeap, FMath::Max(GetLeapGameDuration(), 0.01f), false);
}

void UNFGA_BossBurrowBomber::DropBomb(const int32 BombIndex)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || Boss->IsDefeated()) return;
	const int32 Count = FMath::Max(BombCount, 1);
	const float Alpha = Count > 1 ? static_cast<float>(BombIndex) / (Count - 1) : 0.0f;
	FVector Local;
	if (!SampleTrajectory(FMath::Lerp(BombDropStartTime, BombDropEndTime, Alpha), Local) || Local.Z < MinDropHeight) return;
	const FVector Origin = LeapTransform.TransformPosition(Local);
	const FVector Ground = ProjectToGround(Origin);
	if (Origin.Z - Ground.Z < 1.0f) return;
	const FGameplayEffectSpecHandle Spec = MakeBossEffectSpec(DamageEffectClass, DamageMagnitudeTag,
		GetConfiguredDamage(DamageDataTag, BombDamage));
	SpawnAreaProjectileFrom(BombProjectileClass, Origin, Ground, BombRadius, BombFallSpeed, Spec, BombImpactCueTag);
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
		ANF_SkillCastVisual::SpawnForCast(Boss, Mesh->GetFName(), LeapMontage,
			FMath::Max(LeapMontagePlayRate, 0.01f), LeapMontageStartSection);
	}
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
		for (FTimerHandle& Timer : BombTimers) Timers.ClearTimer(Timer);
	}
	BombTimers.Reset();
	DestroyPathWarning();
	// Montages already playing on clients are left to finish. A cancelled pattern restores the starting yaw.
	if (bWasCancelled)
	{
		if (ANF_BossBase* Boss = GetBoss(); IsValid(Boss) && Boss->HasAuthority() && !Boss->IsDefeated())
		{
			Boss->SetActorRotation(FRotator(0.0f, StartYaw, 0.0f));
		}
	}
	CurrentRepeatIndex = 0;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
