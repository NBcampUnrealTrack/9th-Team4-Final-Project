#include "NFGA_BossPatternBase.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/Audio/NF_SoundLibrary.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Enemy/Boss/Character/NF_BossBase.h"
#include "Enemy/Boss/Data/NF_BossCombatEffects.h"
#include "Enemy/Boss/Combat/Projectile/NF_BossAreaProjectile.h"
#include "GameplayEffect.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"
#include "Common/GAS/GEManager/Data/NF_BossGEDataAsset.h"
#include "Common/GAS/GEManager/Data/NF_DamageGEDataAsset.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Materials/MaterialInterface.h"
#include "Player/Character/NF_Player.h"
#include "TimerManager.h"

UNFGA_BossPatternBase::UNFGA_BossPatternBase()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Active;
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Attack;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutableActiveDefaults().ExecutionMode = ENF_SkillExecutionMode::Timed;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

ANF_BossBase* UNFGA_BossPatternBase::GetBoss() const
{
	return Cast<ANF_BossBase>(GetAvatarActorFromActorInfo());
}

bool UNFGA_BossPatternBase::IsInBossArena(const AActor* Actor) const
{
	const ANF_BossBase* Boss = GetBoss();
	return !Boss || !Actor || Boss->IsInBossArena(Actor->GetActorLocation());
}

void UNFGA_BossPatternBase::GetDamageDataTags(TArray<FGameplayTag>& OutTags) const
{
	if (DamageDataTag.IsValid()) OutTags.AddUnique(DamageDataTag);
}

float UNFGA_BossPatternBase::GetConfiguredDamage(const FGameplayTag Tag, const float FallbackDamage) const
{
	const ANF_BossBase* Boss = GetBoss();
	return Boss ? Boss->GetPatternDamage(Tag, FallbackDamage) : FMath::Max(FallbackDamage, 0.0f);
}

void UNFGA_BossPatternBase::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	bLastExecutionCancelled = bWasCancelled;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

TSubclassOf<UGameplayEffect> UNFGA_BossPatternBase::ResolveBossEffect(const TSubclassOf<UGameplayEffect> Override,
	TSubclassOf<UGameplayEffect> UNF_BossGEDataAsset::* Member, const TCHAR* DebugName) const
{
	if (Override)
	{
		return Override;
	}
	const TSubclassOf<UGameplayEffect> EffectClass = UNF_GEManagerSubsystem::FindEffect(GetBoss(), Member);
	if (!EffectClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossGE] %s is not set in DA_NF_BossGE (GE Manager). GA=%s"),
			DebugName, *GetNameSafe(GetClass()));
	}
	return EffectClass;
}

TSubclassOf<UGameplayEffect> UNFGA_BossPatternBase::ResolveDamageEffect(const TSubclassOf<UGameplayEffect> Override) const
{
	if (Override)
	{
		return Override;
	}
	const TSubclassOf<UGameplayEffect> EffectClass =
		UNF_GEManagerSubsystem::FindEffect(GetBoss(), &UNF_DamageGEDataAsset::CommonDamageEffectClass);
	if (!EffectClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossGE] CommonDamageEffectClass is not set in DA_NF_DamageGE (GE Manager). GA=%s"),
			*GetNameSafe(GetClass()));
	}
	return EffectClass;
}

FGameplayEffectSpecHandle UNFGA_BossPatternBase::MakeBossEffectSpec(
	const TSubclassOf<UGameplayEffect> EffectClass, const FGameplayTag MagnitudeTag, const float Magnitude) const
{
	if (!EffectClass)
	{
		return FGameplayEffectSpecHandle();
	}
	// Existing pattern BPs may still serialize the old HP-only damage GE.
	// Resolve those references to common damage without changing stun/airborne effects.
	const TSubclassOf<UGameplayEffect> ResolvedClass = EffectClass->IsChildOf(UNFGE_BossDamageToPlayer::StaticClass())
		? ResolveDamageEffect() : EffectClass;
	if (!ResolvedClass)
	{
		return FGameplayEffectSpecHandle();
	}
	FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(ResolvedClass, GetAbilityLevel());
	if (Spec.IsValid() && MagnitudeTag.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(MagnitudeTag, FMath::Max(Magnitude, 0.0f));
	}
	return Spec;
}

void UNFGA_BossPatternBase::ApplyEffectToActor(AActor* Target, const FGameplayEffectSpecHandle& Spec) const
{
	if (!IsValid(Target) || !Spec.IsValid())
	{
		return;
	}
	if (UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target))
	{
		TargetASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	}
}

void UNFGA_BossPatternBase::ApplyDamageAndStun(AActor* Target, const TSubclassOf<UGameplayEffect> DamageEffect,
	const FGameplayTag DamageMagnitudeTag, const float Damage, const TSubclassOf<UGameplayEffect> StunEffect) const
{
	ApplyEffectToActor(Target, MakeBossEffectSpec(DamageEffect, DamageMagnitudeTag, Damage));
	ApplyEffectToActor(Target, MakeBossEffectSpec(StunEffect, FGameplayTag(), 0.0f));
}

void UNFGA_BossPatternBase::ShowTelegraph(const FVector& Location, const float Radius, const float Duration,
	const bool bHeadWarning, const float DecalLifetimeOverride, UMaterialInterface* MaterialOverride) const
{
	if (ANF_BossBase* Boss = GetBoss())
	{
		if (UAbilitySystemComponent* BossASC = Boss->GetAbilitySystemComponent())
		{
			FGameplayCueParameters Parameters;
			Parameters.Location = Location;
			Parameters.RawMagnitude = FMath::Max(Radius, 1.0f);
			Parameters.AbilityLevel = FMath::CeilToInt(FMath::Max(Duration, 0.0f));
			// For manually issued boss telegraph cues, carry an optional per-marker lifetime here.
			Parameters.NormalizedMagnitude = FMath::Max(DecalLifetimeOverride, 0.0f);
			// GameplayCue parameters have no material field; SourceObject carries this optional override.
			Parameters.SourceObject = MaterialOverride;
			Parameters.EffectCauser = Boss;
			BossASC->ExecuteGameplayCue(bHeadWarning ? NFGameplayCueTags::GameplayCue_Boss_TargetWarning
				: NFGameplayCueTags::GameplayCue_Boss_Telegraph, Parameters);
		}
	}
}

bool UNFGA_BossPatternBase::FindGroundPoint(AActor* Target, FVector& OutGroundPoint, const float TraceDistance) const
{
	if (!IsValid(Target) || !Target->GetWorld())
	{
		return false;
	}
	const FVector TargetLocation = Target->GetActorLocation();
	const FVector Start = TargetLocation + FVector(0.0f, 0.0f, 100.0f);
	const FVector End = TargetLocation - FVector(0.0f, 0.0f, FMath::Max(TraceDistance, 1.0f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossGroundTrace), false, Target);
	FHitResult Hit;
	if (Target->GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		OutGroundPoint = Hit.ImpactPoint;
		return true;
	}
	OutGroundPoint = TargetLocation;
	return true;
}

FVector UNFGA_BossPatternBase::PredictTargetLocation(const AActor* Target, const float LeadTime,
	const float MaxLeadDistance) const
{
	if (!IsValid(Target)) return FVector::ZeroVector;
	const FVector Current = Target->GetActorLocation();
	if (LeadTime <= 0.0f || MaxLeadDistance <= 0.0f) return Current;
	const FVector Lead = (Target->GetVelocity() * FVector(1.0, 1.0, 0.0) * LeadTime).GetClampedToMaxSize(MaxLeadDistance);
	const FVector Predicted = Current + Lead;
	const ANF_BossBase* Boss = GetBoss();
	return (!Boss || Boss->IsInBossArena(Predicted)) ? Predicted : Current;
}
bool UNFGA_BossPatternBase::FindPredictedGroundPoint(AActor* Target, const float LeadTime, const float MaxLeadDistance,
	FVector& OutGroundPoint, const float TraceDistance) const
{
	if (!IsValid(Target) || !Target->GetWorld()) return false;
	const FVector Point = PredictTargetLocation(Target, LeadTime, MaxLeadDistance);
	// 예측 지점이 언덕 위일 수 있으므로 위에서부터 내려쏜다.
	const FVector Start = Point + FVector(0.0f, 0.0f, 500.0f);
	const FVector End = Point - FVector(0.0f, 0.0f, FMath::Max(TraceDistance, 1.0f));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossPredictedGroundTrace), false, Target);
	FHitResult Hit;
	OutGroundPoint = Target->GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params)
		? FVector(Hit.ImpactPoint) : Point;
	return true;
}
TArray<ANF_Player*> UNFGA_BossPatternBase::FindPlayersInRange(const FVector& Center, const float Radius) const
{
	TArray<ANF_Player*> Result;
	UWorld* World = GetWorld();
	if (!World)
	{
		return Result;
	}
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(NFBossPlayerRange), false, GetBoss());
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, ObjectParams,
		FCollisionShape::MakeSphere(FMath::Max(Radius, 1.0f)), QueryParams);
	TSet<ANF_Player*> Seen;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (ANF_Player* Player = Cast<ANF_Player>(Overlap.GetActor()); IsValid(Player) && !Seen.Contains(Player))
		{
			Seen.Add(Player);
			Result.Add(Player);
		}
	}
	return Result;
}

ANF_BossAreaProjectile* UNFGA_BossPatternBase::SpawnAreaProjectile(
	const TSubclassOf<ANF_BossAreaProjectile> ProjectileClass, const FVector& TargetGroundPoint,
	const float Radius, const float Speed, const FGameplayEffectSpecHandle& DamageSpec,
	const FGameplayTag ImpactCueTag) const
{
	const ANF_BossBase* Boss = GetBoss();
	return Boss ? SpawnAreaProjectileFrom(ProjectileClass, Boss->GetActorLocation(), TargetGroundPoint, Radius,
		Speed, DamageSpec, ImpactCueTag) : nullptr;
}

ANF_BossAreaProjectile* UNFGA_BossPatternBase::SpawnAreaProjectileFrom(
	const TSubclassOf<ANF_BossAreaProjectile> ProjectileClass, const FVector& Origin,
	const FVector& TargetGroundPoint, const float Radius, const float Speed,
	const FGameplayEffectSpecHandle& DamageSpec, const FGameplayTag ImpactCueTag) const
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!Boss || !World || !Boss->HasAuthority() || !ProjectileClass)
	{
		return nullptr;
	}
	const FTransform SpawnTransform((TargetGroundPoint - Origin).Rotation(), Origin);
	ANF_BossAreaProjectile* Projectile = World->SpawnActorDeferred<ANF_BossAreaProjectile>(
		ProjectileClass, SpawnTransform, Boss, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Projectile)
	{
		Projectile->InitializeProjectile(TargetGroundPoint, Radius, Speed, DamageSpec, ImpactCueTag);
		Projectile->FinishSpawning(SpawnTransform);
	}
	return Projectile;
}

void UNFGA_BossPatternBase::StartAbilityTimer(FTimerHandle& TimerHandle, const float Delay, TFunction<void()> Callback)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(TimerHandle, FTimerDelegate::CreateLambda(MoveTemp(Callback)),
			FMath::Max(Delay, 0.0f), false);
	}
}

void UNFGA_BossPatternBase::ExecuteBossSoundCue(const FGameplayTag& CueTag, USoundBase* Sound, const FVector& Location) const
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss) || !Boss->HasAuthority()) return;
	UAbilitySystemComponent* BossASC = GetAbilitySystemComponentFromActorInfo();
	if (!CueTag.IsValid() || !BossASC)
	{
		// No dedicated cue: fall back to the generic GameplayCue.Sound route.
		UNF_SoundLibrary::PlaySoundForAll(Boss, Sound, Location);
		return;
	}
	// Same packing as UNF_SoundLibrary::PlaySoundForAll so UNFGC_Sound's default Play Cue Sound plays it.
	// Sound may be empty when the GC Blueprint overrides Play Cue Sound with its own sound.
	FGameplayCueParameters CueParameters;
	CueParameters.SourceObject = Sound;
	CueParameters.Location = Location;
	CueParameters.RawMagnitude = 1.0f;          // volume multiplier
	CueParameters.NormalizedMagnitude = 1.0f;   // pitch multiplier
	CueParameters.Instigator = Boss;
	CueParameters.EffectCauser = Boss;
	BossASC->ExecuteGameplayCue(CueTag, CueParameters);
}
