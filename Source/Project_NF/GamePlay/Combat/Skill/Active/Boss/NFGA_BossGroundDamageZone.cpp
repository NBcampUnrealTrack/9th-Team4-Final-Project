#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossGroundDamageZone.h"
#include "GAS/Tags/NFTag_BossDamage.h"

#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"
#include "GamePlay/Combat/GameplayCue/NF_BossLoopingNiagara.h"
#include "GamePlay/Combat/GameplayCue/NF_BossNiagaraBurst.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
#include "GamePlay/Combat/Boss/NF_BossBase.h"
#include "GamePlay/Combat/Boss/NF_BossCombatEffects.h"
#include "GameplayEffect.h"
#include "GAS/Tags/NFGameplayCueTags.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "Player/Character/NF_Player.h"
#include "TimerManager.h"

UNFGA_BossGroundDamageZone::UNFGA_BossGroundDamageZone()
{
	DamageDataTag = NFTag_BossDamage::GroundDamageZone;
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CircleTelegraph(
		TEXT("/Game/ProjectNF/Dev/GamePlay/Boss/M_BossCircleTelegraph.M_BossCircleTelegraph"));
	TelegraphMaterial = CircleTelegraph.Object;
	WarningCueTag = NFGameplayCueTags::GameplayCue_Boss_GroundDamageZone_Warning;
	CastCueTag = NFGameplayCueTags::GameplayCue_Boss_GroundDamageZone_Cast;
}

FTransform UNFGA_BossGroundDamageZone::GetBossSocketTransform(const FName SocketName) const
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss)) return FTransform::Identity;
	if (const USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh) && !SocketName.IsNone())
	{
		if (Mesh->DoesSocketExist(SocketName))
		{
			return Mesh->GetSocketTransform(SocketName);
		}
		UE_LOG(LogTemp, Warning, TEXT("[BossGroundDamageZone] Socket '%s' not found on %s"),
			*SocketName.ToString(), *GetNameSafe(Mesh->GetSkeletalMeshAsset()));
	}
	return Boss->GetActorTransform();
}

void UNFGA_BossGroundDamageZone::PlayWarningSound()
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !WarningCueTag.IsValid()) return;
	ExecuteBossSoundCue(WarningCueTag, nullptr, GetBossSocketTransform(WarningSoundSocket).GetLocation());
}

void UNFGA_BossGroundDamageZone::PlayCast()
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated()) return;
	const FTransform SocketTransform = GetBossSocketTransform(CastNiagaraSocket);
	PlayCastNiagara(SocketTransform.GetLocation(), SocketTransform.Rotator());
	if (!IsActive()) return;
	if (CastCueTag.IsValid()) ExecuteBossSoundCue(CastCueTag, nullptr, SocketTransform.GetLocation());
}

void UNFGA_BossGroundDamageZone::PlayCastNiagara_Implementation(FVector Location, FRotator Rotation)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss) || !Boss->HasAuthority() || !CastNiagaraSystem) return;
	ANF_BossNiagaraBurst::SpawnBurst(Boss, CastNiagaraSystem, Location, Rotation, CastNiagaraScale);
}

void UNFGA_BossGroundDamageZone::PlayBossMontage(UAnimMontage* Montage, const float PlayRate, const FName StartSection) const
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !Montage) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		// Replicated relay: plays the montage on the boss mesh for every relevant client.
		ANF_SkillCastVisual::SpawnForCast(Boss, Mesh->GetFName(), Montage, FMath::Max(PlayRate, 0.01f), StartSection);
	}
}

void UNFGA_BossGroundDamageZone::PlayWarningMontage_Implementation()
{
	PlayBossMontage(WarningMontage, WarningMontagePlayRate, WarningMontageStartSection);
}

void UNFGA_BossGroundDamageZone::PlayZoneStartMontage_Implementation()
{
	PlayBossMontage(ZoneStartMontage, ZoneStartMontagePlayRate, ZoneStartMontageStartSection);
}

AActor* UNFGA_BossGroundDamageZone::SpawnZoneNiagara_Implementation(int32 ZoneIndex, FVector GroundLocation, float Radius)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss) || !Boss->HasAuthority() || !ZoneNiagaraSystem) return nullptr;
	return ANF_BossLoopingNiagara::SpawnEffect(Boss, ZoneNiagaraSystem, GroundLocation + ZoneNiagaraOffset,
		FRotator::ZeroRotator, ZoneNiagaraScale, ZoneNiagaraRadiusParameter, Radius);
}

void UNFGA_BossGroundDamageZone::DestroyZoneEffects()
{
	for (AActor* Effect : ActiveZoneEffects)
	{
		if (IsValid(Effect)) Effect->Destroy();
	}
	ActiveZoneEffects.Reset();
}

void UNFGA_BossGroundDamageZone::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ANF_BossBase* Boss = GetBoss();
	if (!Boss || !ActorInfo || !ActorInfo->IsNetAuthority() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UWorld* World = Boss->GetWorld();
	if (!World)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ZoneLocations.Reset();
	ReturnEndTime = 0.0;
	bZonesFinished = false;
	TArray<ANF_Player*> Candidates;
	const float TargetRangeSquared = FMath::Square(FMath::Max(TargetRange, 0.0f));
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		if (IsValid(Player) && IsInBossArena(Player)
			&& FVector::DistSquared(Boss->GetActorLocation(), Player->GetActorLocation()) <= TargetRangeSquared)
		{
			Candidates.Add(Player);
		}
	}

	for (int32 Index = Candidates.Num() - 1; Index > 0; --Index)
	{
		Candidates.Swap(Index, FMath::RandRange(0, Index));
	}

	const int32 TargetCount = FMath::Min(FMath::Clamp(MaxTargets, 1, 3), Candidates.Num());
	for (int32 Index = 0; Index < TargetCount; ++Index)
	{
		FVector GroundLocation;
		if (FindGroundPoint(Candidates[Index], GroundLocation))
		{
			ZoneLocations.Add(GroundLocation);
			// The decal warns where the zone will start dealing damage; it lives exactly until StartZones.
			const float TelegraphTime = FMath::Max(WarningDuration, 0.0f) + GetZoneStartDelay();
			ShowTelegraph(GroundLocation, ZoneRadius, TelegraphTime, false, FMath::Max(TelegraphTime, 0.01f),
				TelegraphMaterial.Get());
		}
	}

	if (ZoneLocations.IsEmpty())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Montage 1: pattern start, while the warning decals fill.
	PlayWarningMontage();
	if (!IsActive()) return;
	if (WarningCueTag.IsValid())
	{
		const float Delay = FMath::Max(WarningSoundTime, 0.0f) / FMath::Max(WarningMontagePlayRate, 0.01f);
		if (Delay > 0.0f) World->GetTimerManager().SetTimer(WarningSoundTimer, this, &ThisClass::PlayWarningSound, Delay, false);
		else PlayWarningSound();
		if (!IsActive()) return;
	}

	World->GetTimerManager().SetTimer(WarningTimer, this, &ThisClass::BeginDamageZones,
		FMath::Max(WarningDuration, 0.0f), false);
}

void UNFGA_BossGroundDamageZone::BeginDamageZones()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !Boss || !World || !Boss->HasAuthority())
	{
		if (IsActive())
		{
			EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		}
		return;
	}

	// Montage 2: the moment the zones turn on.
	PlayZoneStartMontage();
	if (!IsActive()) return;
	{
		// Niagara + sound from the boss mesh at CastTime into ZoneStartMontage.
		const float Delay = FMath::Max(CastTime, 0.0f) / FMath::Max(ZoneStartMontagePlayRate, 0.01f);
		if (Delay > 0.0f) World->GetTimerManager().SetTimer(CastTimer, this, &ThisClass::PlayCast, Delay, false);
		else PlayCast();
		if (!IsActive()) return;
	}

	if (ReturnMontage && ZoneStartMontage)
	{
		// Walk back once the attack starts blending out (Attack2 holds its lunge until then).
		const float Rate = FMath::Max(ZoneStartMontagePlayRate, 0.01f);
		float SectionStart = 0.f;
		float SectionEnd = 0.f;
		if (const int32 Section = ZoneStartMontage->GetSectionIndex(ZoneStartMontageStartSection); Section != INDEX_NONE)
		{
			ZoneStartMontage->GetSectionStartAndEndTime(Section, SectionStart, SectionEnd);
		}
		const float ReturnDelay = FMath::Max((ZoneStartMontage->GetPlayLength() - SectionStart) / Rate
			- ZoneStartMontage->GetDefaultBlendOutTime(), 0.0f);
		World->GetTimerManager().SetTimer(ReturnTimer, this, &ThisClass::BeginReturn, FMath::Max(ReturnDelay, 0.01f), false);
	}

	const float ZoneDelay = GetZoneStartDelay();
	if (ZoneDelay > 0.0f) World->GetTimerManager().SetTimer(ZoneStartTimer, this, &ThisClass::StartZones, ZoneDelay, false);
	else StartZones();
}

float UNFGA_BossGroundDamageZone::GetZoneStartDelay() const
{
	return FMath::Max(ZoneStartDelay, 0.0f) / FMath::Max(ZoneStartMontagePlayRate, 0.01f);
}

void UNFGA_BossGroundDamageZone::StartZones()
{
	const ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !Boss || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	bZonesActive = true;
	DamageTickCount = 0;
	MaxDamageTicks = FMath::Max(1, FMath::CeilToInt(FMath::Max(ZoneDuration, 0.0f)
		/ FMath::Max(DamageInterval, 0.01f)));
	const TArray<FVector> Locations = ZoneLocations;
	for (int32 Index = 0; Index < Locations.Num(); ++Index)
	{
		const FVector& Location = Locations[Index];
		ExecuteZoneCue(NFGameplayCueTags::GameplayCue_Boss_GroundDamageZone_Start, Location);
		// Effect tied to the damage window; destroyed in ClearActiveZones.
		if (AActor* Effect = SpawnZoneNiagara(Index, Location, ZoneRadius); IsValid(Effect))
		{
			ActiveZoneEffects.Add(Effect);
		}
		if (!IsActive()) return;
		OnGroundDamageZoneStarted(Location, ZoneRadius);
		if (!IsActive()) return;
	}

	World->GetTimerManager().SetTimer(DamageTickTimer, this, &ThisClass::ApplyDamageTick,
		FMath::Max(DamageInterval, 0.01f), true);
}

void UNFGA_BossGroundDamageZone::ApplyDamageTick()
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !bZonesActive || !Boss)
	{
		return;
	}

	const FGameplayEffectSpecHandle DamageSpec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass),
		DamageMagnitudeTag, GetConfiguredDamage(DamageDataTag, DamagePerTick));
	if (DamageSpec.IsValid())
	{
		for (const FVector& ZoneLocation : ZoneLocations)
		{
			for (ANF_Player* Player : FindPlayersInRange(ZoneLocation, ZoneRadius))
			{
				if (IsValid(Player)
					&& FVector::DistSquared2D(Player->GetActorLocation(), ZoneLocation) <= FMath::Square(ZoneRadius))
				{
					ApplyEffectToActor(Player, DamageSpec);
				}
			}
		}
	}

	++DamageTickCount;
	if (DamageTickCount >= MaxDamageTicks)
	{
		EndDamageZones();
	}
}

void UNFGA_BossGroundDamageZone::EndDamageZones()
{
	if (!bZonesActive)
	{
		return;
	}

	ClearActiveZones();
	bZonesFinished = true;
	FinishAbility();
}

void UNFGA_BossGroundDamageZone::BeginReturn()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !World) return;
	if (IsValid(Boss) && Boss->HasAuthority() && !Boss->IsDefeated() && ReturnMontage)
	{
		const float Rate = FMath::Max(ReturnMontagePlayRate, 0.01f);
		if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh)
			&& ANF_SkillCastVisual::SpawnForCast(Boss, Mesh->GetFName(), ReturnMontage, Rate, NAME_None))
		{
			ReturnEndTime = World->GetTimeSeconds()
				+ FMath::Max(ReturnMontage->GetPlayLength() / Rate - ReturnMontage->GetDefaultBlendOutTime(), 0.0f);
		}
	}
	// If the zones are already over, the ability was only waiting for this walk back.
	if (bZonesFinished) FinishAbility();
}

void UNFGA_BossGroundDamageZone::FinishAbility()
{
	UWorld* World = GetWorld();
	if (!IsActive() || !World) return;
	// Wait for a pending or playing walk back so the next pattern's montage does not cut it off.
	const bool bReturnPending = World->GetTimerManager().IsTimerActive(ReturnTimer);
	const double Remaining = ReturnEndTime - World->GetTimeSeconds();
	if (bReturnPending) return; // BeginReturn calls back once the return montage is playing.
	if (Remaining > 0.0)
	{
		World->GetTimerManager().SetTimer(FinishTimer, this, &ThisClass::FinishAbility, static_cast<float>(Remaining), false);
		return;
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNFGA_BossGroundDamageZone::ExecuteZoneCue(const FGameplayTag CueTag, const FVector& Location) const
{
	if (ANF_BossBase* Boss = GetBoss())
	{
		if (UAbilitySystemComponent* BossASC = Boss->GetAbilitySystemComponent())
		{
			FGameplayCueParameters Parameters;
			Parameters.Location = Location;
			Parameters.RawMagnitude = FMath::Max(ZoneRadius, 1.0f);
			Parameters.EffectCauser = Boss;
			BossASC->ExecuteGameplayCue(CueTag, Parameters);
		}
	}
}

void UNFGA_BossGroundDamageZone::ClearActiveZones()
{
	if (!bZonesActive)
	{
		return;
	}
	bZonesActive = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DamageTickTimer);
	}
	// Damage window is closed: remove the zone Niagara on every client at the same moment.
	DestroyZoneEffects();
	for (const FVector& Location : ZoneLocations)
	{
		ExecuteZoneCue(NFGameplayCueTags::GameplayCue_Boss_GroundDamageZone_End, Location);
		OnGroundDamageZoneEnded(Location, ZoneRadius);
	}
	ZoneLocations.Reset();
}

void UNFGA_BossGroundDamageZone::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WarningTimer);
		World->GetTimerManager().ClearTimer(WarningSoundTimer);
		World->GetTimerManager().ClearTimer(CastTimer);
		World->GetTimerManager().ClearTimer(ZoneStartTimer);
		World->GetTimerManager().ClearTimer(ReturnTimer);
		World->GetTimerManager().ClearTimer(FinishTimer);
	}
	ReturnEndTime = 0.0;
	ClearActiveZones();
	DestroyZoneEffects();
	ZoneLocations.Reset();
	DamageTickCount = 0;
	MaxDamageTicks = 0;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
