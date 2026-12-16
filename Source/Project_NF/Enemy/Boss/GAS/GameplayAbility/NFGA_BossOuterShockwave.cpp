#include "NFGA_BossOuterShockwave.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Common/GAS/GEManager/Data/NF_BossGEDataAsset.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "Common/GAS/Tags/NFTag_BossDamage.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Enemy/Boss/Character/NF_BossBase.h"
#include "Enemy/Boss/GAS/GameplayCue/NF_BossNiagaraBurst.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameplayEffect.h"
#include "NiagaraSystem.h"
#include "Player/Character/NF_Player.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace
{
	bool IsLivingShockwaveTarget(const ANF_Player* Player)
	{
		if (!IsValid(Player)) return false;
		const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<ANF_Player*>(Player));
		return !ASC || !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
	}

	// 지형(WorldStatic)만 보고 지면 높이를 찾는다. 플레이어·보스는 무시.
	FVector TraceGround(UWorld* World, const FVector& Point, const AActor* Ignore)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossOuterShockwaveGround), false, Ignore);
		FHitResult Hit;
		const FVector Start = Point + FVector(0.0f, 0.0f, 5000.0f);
		const FVector End = Point - FVector(0.0f, 0.0f, 10000.0f);
		if (World && World->LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			return Hit.ImpactPoint;
		}
		return Point;
	}
}

UNFGA_BossOuterShockwave::UNFGA_BossOuterShockwave()
{
	DamageDataTag = NFTag_BossDamage::OuterShockwave;
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	GetMutableActiveDefaults().ExecutionDuration = GetPlannedDuration();
}

float UNFGA_BossOuterShockwave::GetPlannedDuration() const
{
	const int32 Count = FMath::Max(WaveCount, 1);
	return Count * FMath::Max(WarningDuration, 0.1f) + (Count - 1) * FMath::Max(WaveInterval, 0.0f)
		+ FMath::Max(RecoveryDuration, 0.0f);
}

void UNFGA_BossOuterShockwave::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	SetRuntimeExecutionDuration(GetPlannedDuration());
	ANF_BossBase* Boss = GetBoss();
	if (!Boss || !ActorInfo || !ActorInfo->IsNetAuthority() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	CurrentWaveIndex = 0;
	BeginWave();
}

void UNFGA_BossOuterShockwave::BuildWaveCircles(const FVector& ArenaCenter, const bool bHalfStepRotation)
{
	WaveCircleCenters.Reset();
	const float CircleRadius = GetCircleRadius();
	const float RingRadius = FMath::Max(InnerSafeRadius, 0.0f) + CircleRadius;
	// 이웃 원 중심 간격 = 지름 * (1 - 겹침). 고리 둘레를 그 간격으로 나눠 원 개수를 정한다.
	const float Spacing = FMath::Max(CircleRadius * 2.0f * (1.0f - FMath::Clamp(CircleOverlap, 0.0f, 0.8f)), 50.0f);
	const int32 Count = FMath::Clamp(FMath::CeilToInt(2.0f * PI * RingRadius / Spacing), 3, 64);
	const float StepRadians = 2.0f * PI / Count;
	const float StartRadians = bHalfStepRotation ? StepRadians * 0.5f : 0.0f;
	UWorld* World = GetWorld();
	const ANF_BossBase* Boss = GetBoss();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Angle = StartRadians + StepRadians * Index;
		const FVector Point = ArenaCenter + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * RingRadius;
		WaveCircleCenters.Add(TraceGround(World, Point, Boss));
	}
}

void UNFGA_BossOuterShockwave::BeginWave()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	FVector ArenaCenter = Boss->GetBossArenaCenter();
	ArenaCenter.Z = Boss->GetActorLocation().Z;
	BuildWaveCircles(ArenaCenter, (CurrentWaveIndex % 2) == 1);

	// 경고 원과 피해 원은 같은 원이다. 장판은 피해 순간에 사라지도록 수명을 경고 시간에 맞춘다.
	const float Warning = FMath::Max(WarningDuration, 0.1f);
	for (const FVector& Center : WaveCircleCenters)
	{
		ShowTelegraph(Center, GetCircleRadius(), Warning, false, Warning);
	}
	if (RoarMontage)
	{
		Boss->PlayCastMontage(RoarMontage, FMath::Max(RoarMontagePlayRate, 0.01f), RoarMontageStartSection);
	}
	if (WarningSound || WarningCueTag.IsValid())
	{
		ExecuteBossSoundCue(WarningCueTag, WarningSound, Boss->GetActorLocation());
	}
	UE_LOG(LogTemp, Display, TEXT("[BossOuterShockwave] Wave %d/%d: %d circles (r=%.0f) around %s, safe radius %.0f"),
		CurrentWaveIndex + 1, FMath::Max(WaveCount, 1), WaveCircleCenters.Num(), GetCircleRadius(),
		*ArenaCenter.ToString(), InnerSafeRadius);

	World->GetTimerManager().SetTimer(StrikeTimer, this, &ThisClass::Strike, Warning, false);
}

void UNFGA_BossOuterShockwave::Strike()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	const float CircleRadius = GetCircleRadius();
	const double RadiusSq = FMath::Square(static_cast<double>(CircleRadius));
	TArray<ANF_Player*> Victims;
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		if (!IsLivingShockwaveTarget(Player) || !IsInBossArena(Player)) continue;
		const FVector Location = Player->GetActorLocation();
		for (const FVector& Center : WaveCircleCenters)
		{
			if (FVector::DistSquared2D(Location, Center) <= RadiusSq && FMath::Abs(Location.Z - Center.Z) <= HitHalfHeight)
			{
				Victims.Add(Player);
				break;
			}
		}
	}

	// 연출: 원마다 Niagara, 사운드는 몇 개 원에서만.
	if (ImpactNiagaraSystem)
	{
		for (const FVector& Center : WaveCircleCenters)
		{
			ANF_BossNiagaraBurst::SpawnBurst(Boss, ImpactNiagaraSystem, Center, FRotator::ZeroRotator, ImpactNiagaraScale);
		}
	}
	if ((ImpactSound || ImpactCueTag.IsValid()) && ImpactSoundCount > 0 && WaveCircleCenters.Num() > 0)
	{
		const int32 SoundCount = FMath::Min(ImpactSoundCount, WaveCircleCenters.Num());
		const int32 Stride = FMath::Max(WaveCircleCenters.Num() / SoundCount, 1);
		for (int32 Index = 0; Index < SoundCount; ++Index)
		{
			ExecuteBossSoundCue(ImpactCueTag, ImpactSound, WaveCircleCenters[(Index * Stride) % WaveCircleCenters.Num()]);
		}
	}

	const FGameplayEffectSpecHandle DamageSpec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass),
		DamageMagnitudeTag, GetConfiguredDamage(DamageDataTag, Damage));
	FGameplayEffectSpecHandle StunSpec;
	if (bApplyStun)
	{
		StunSpec = MakeBossEffectSpec(
			ResolveBossEffect(StunEffectClass, &UNF_BossGEDataAsset::BossStunEffectClass, TEXT("BossStunEffectClass")),
			FGameplayTag(), 0.0f);
	}
	const FVector BossLocation = Boss->GetActorLocation();
	for (ANF_Player* Player : Victims)
	{
		if (!IsActive()) return;
		ApplyEffectToActor(Player, DamageSpec);
		if (bApplyStun) ApplyEffectToActor(Player, StunSpec);
		if (OutwardLaunchVelocity > 0.0f || UpwardLaunchVelocity > 0.0f)
		{
			const FVector Direction = (Player->GetActorLocation() - BossLocation).GetSafeNormal2D();
			Player->LaunchCharacter(Direction * OutwardLaunchVelocity + FVector(0.0f, 0.0f, UpwardLaunchVelocity), true, true);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[BossOuterShockwave] Wave %d/%d hit %d players"),
		CurrentWaveIndex + 1, FMath::Max(WaveCount, 1), Victims.Num());

	++CurrentWaveIndex;
	if (CurrentWaveIndex < FMath::Max(WaveCount, 1))
	{
		if (WaveInterval > 0.0f)
		{
			World->GetTimerManager().SetTimer(WaveTimer, this, &ThisClass::BeginWave, WaveInterval, false);
		}
		else
		{
			BeginWave();
		}
	}
	else if (RecoveryDuration > 0.0f)
	{
		World->GetTimerManager().SetTimer(WaveTimer, this, &ThisClass::FinishPattern, RecoveryDuration, false);
	}
	else
	{
		FinishPattern();
	}
}

void UNFGA_BossOuterShockwave::FinishPattern()
{
	if (IsActive())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
	}
}

void UNFGA_BossOuterShockwave::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WaveTimer);
		World->GetTimerManager().ClearTimer(StrikeTimer);
	}
	WaveCircleCenters.Reset();
	CurrentWaveIndex = 0;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
