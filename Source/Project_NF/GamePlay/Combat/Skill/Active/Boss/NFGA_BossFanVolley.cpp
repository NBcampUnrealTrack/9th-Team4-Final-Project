#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossFanVolley.h"

#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GamePlay/Combat/Boss/NF_BossBase.h"
#include "GamePlay/Combat/GameplayCue/NF_BossNiagaraBurst.h"
#include "GamePlay/Combat/Projectiles/NF_BossLinearProjectile.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"
#include "GameplayEffect.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GAS/Tags/NFTag_BossDamage.h"
#include "GAS/Tags/NFGameplayCueTags.h"
#include "TimerManager.h"

namespace NFTag_BossFanVolley
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Fire, "Event.Boss.FanVolley.Fire",
		"HandWalker fan volley: firing frame (AnimNotify -> GameplayEvent).");
}

UNFGA_BossFanVolley::UNFGA_BossFanVolley()
{
	DamageDataTag = NFTag_BossDamage::FanVolley_Projectile;
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	FireEventTag = NFTag_BossFanVolley::Event_Fire;
	FireCueTag = NFGameplayCueTags::GameplayCue_Boss_FanVolley_Fire;
	ProjectileClass = ANF_BossLinearProjectile::StaticClass();
}

float UNFGA_BossFanVolley::ToGameTime(const float AnimTime) const
{
	return FMath::Max(AnimTime, 0.0f) / FMath::Max(VolleyMontagePlayRate, 0.01f);
}

FVector UNFGA_BossFanVolley::ProjectToGround(const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!World) return Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossFanVolleyGround), false, GetBoss());
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.0f, 0.0f, 500.0f),
		Location - FVector(0.0f, 0.0f, 5000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint;
	}
	return Location;
}

FVector UNFGA_BossFanVolley::GetMeshForward2D() const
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

bool UNFGA_BossFanVolley::CheckBossAlive()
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

void UNFGA_BossFanVolley::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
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
	if (!VolleyMontage)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossFanVolley] VolleyMontage is empty on %s; running with FallbackMontageLength."),
			*GetNameSafe(GetClass()));
	}
	OriginalYaw = Boss->GetActorRotation().Yaw;
	bHasOriginalYaw = true;
	CurrentYawOffset = 0.0f;
	CurrentVolleyIndex = 0;
	RemainingAngles = RotationAngles;
	Projectiles.Reset();

	if (FireEventTag.IsValid())
	{
		if (UAbilityTask_WaitGameplayEvent* WaitFire =
			UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, FireEventTag, nullptr, false, true))
		{
			WaitFire->EventReceived.AddDynamic(this, &ThisClass::HandleFireEvent);
			WaitFire->ReadyForActivation();
		}
	}
	StartVolley();
}

void UNFGA_BossFanVolley::StartVolley()
{
	UWorld* World = GetWorld();
	if (!CheckBossAlive() || !World) return;
	MontageStartTime = World->GetTimeSeconds();
	bWaitingForFire = true;
	PlayVolleyMontage(CurrentVolleyIndex);
	if (!IsActive()) return;
	const float Delay = ToGameTime(FireTime);
	if (Delay > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::Fire, Delay, false);
	}
	else Fire();
}

void UNFGA_BossFanVolley::HandleFireEvent(FGameplayEventData Payload)
{
	if (bWaitingForFire) Fire();
}

void UNFGA_BossFanVolley::Fire()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!bWaitingForFire || !CheckBossAlive() || !World) return;
	bWaitingForFire = false;
	World->GetTimerManager().ClearTimer(PhaseTimer);

	FVector Origin = Boss->GetActorLocation();
	if (const USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		Origin = Mesh->GetComponentTransform().TransformPosition(MuzzleMeshOffset);
	}
	Origin = ProjectToGround(Origin) + FVector(0.0f, 0.0f, ProjectileHeight);
	const float BaseYaw = GetMeshForward2D().Rotation().Yaw;

	if (FireNiagara)
	{
		FVector FxLocation = Boss->GetActorLocation();
		if (const USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
		{
			FxLocation = Mesh->GetComponentTransform().TransformPosition(FireNiagaraMeshOffset);
		}
		FxLocation = ProjectToGround(FxLocation) + FVector(0.0f, 0.0f, FireNiagaraHeight);
		const FRotator FxRotation = bAlignFireNiagaraToFan ? FRotator(0.0f, BaseYaw, 0.0f) : FRotator::ZeroRotator;
		ANF_BossNiagaraBurst::SpawnBurst(Boss, FireNiagara, FxLocation, FxRotation, FireNiagaraScale, FireNiagaraPlayRate);
	}

	const FGameplayEffectSpecHandle DamageSpec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass),
		DamageMagnitudeTag, GetConfiguredDamage(DamageDataTag, Damage));
	const int32 Count = FMath::Clamp(ProjectileCount, 1, 32);
	const float FirstOffset = -0.5f * AngleStep * (Count - 1);
	Projectiles.RemoveAll([](const TWeakObjectPtr<ANF_BossLinearProjectile>& P) { return !P.IsValid(); });
	int32 Spawned = 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FRotator Rotation(0.0f, BaseYaw + FirstOffset + AngleStep * Index, 0.0f);
		const FVector Direction = Rotation.Vector();
		const FTransform Transform(Rotation, Origin + Direction * ProjectileSpawnRadius);
		auto* Projectile = World->SpawnActorDeferred<ANF_BossLinearProjectile>(ProjectileClass, Transform, Boss,
			nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Projectile) continue;
		Projectile->InitializeProjectile(Direction, ProjectileSpeed, ProjectileMaxDistance, ProjectileHitRadius, DamageSpec);
		Projectile->FinishSpawning(Transform);
		Projectiles.Add(Projectile);
		++Spawned;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossFanVolley] Volley %d (yaw offset %.0f) fired %d/%d projectile(s)"),
		CurrentVolleyIndex + 1, CurrentYawOffset, Spawned, Count);
	if (FireCueTag.IsValid()) ExecuteBossSoundCue(FireCueTag, nullptr, Origin);
	OnVolleyFired(CurrentVolleyIndex, CurrentYawOffset, Origin);
	if (!IsActive()) return;

	// Let the montage finish before turning.
	const float MontageLength = VolleyMontage ? ToGameTime(VolleyMontage->GetPlayLength())
		: ToGameTime(FallbackMontageLength);
	const float Remaining = FMath::Max(MontageLength - static_cast<float>(World->GetTimeSeconds() - MontageStartTime), 0.0f)
		+ FMath::Max(VolleyInterval, 0.0f);
	if (Remaining > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::AfterVolley, Remaining, false);
	}
	else AfterVolley();
}

void UNFGA_BossFanVolley::AfterVolley()
{
	if (!CheckBossAlive()) return;
	++CurrentVolleyIndex;
	const int32 MaxRotated = FMath::Min(FMath::Max(RotatedVolleyCount, 0), RotationAngles.Num());
	if (CurrentVolleyIndex > MaxRotated || RemainingAngles.IsEmpty())
	{
		StartTurn(OriginalYaw, ReturnTurnDuration, ETurnPurpose::ReturnToOriginal);
		return;
	}
	// Each angle at most once per activation.
	const int32 Pick = FMath::RandRange(0, RemainingAngles.Num() - 1);
	CurrentYawOffset = RemainingAngles[Pick];
	RemainingAngles.RemoveAt(Pick);
	UE_LOG(LogTemp, Display, TEXT("[BossFanVolley] Turn to original + %.0f deg (volley %d)"),
		CurrentYawOffset, CurrentVolleyIndex + 1);
	StartTurn(OriginalYaw + CurrentYawOffset, TurnDuration, ETurnPurpose::NextVolley);
}

void UNFGA_BossFanVolley::StartTurn(const float TargetYaw, const float Duration, const ETurnPurpose Purpose)
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!CheckBossAlive() || !World) return;
	TurnPurpose = Purpose;
	TurnFromYaw = Boss->GetActorRotation().Yaw;
	// Shortest way round (e.g. 0 -> 300 turns -60).
	TurnDeltaYaw = FRotator::NormalizeAxis(TargetYaw - TurnFromYaw);
	TurnTime = Duration;
	TurnStartTime = World->GetTimeSeconds();
	if (Duration <= 0.0f || FMath::IsNearlyZero(TurnDeltaYaw, 0.5f))
	{
		const FRotator Current = Boss->GetActorRotation();
		Boss->SetActorRotation(FRotator(Current.Pitch, TurnFromYaw + TurnDeltaYaw, Current.Roll));
		FinishTurn();
		return;
	}
	World->GetTimerManager().SetTimer(TurnTimer, this, &ThisClass::UpdateTurn, 1.0f / 60.0f, true);
}

void UNFGA_BossFanVolley::UpdateTurn()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World)
	{
		if (World) World->GetTimerManager().ClearTimer(TurnTimer);
		return;
	}
	const float Alpha = FMath::Clamp(static_cast<float>((World->GetTimeSeconds() - TurnStartTime) / TurnTime), 0.0f, 1.0f);
	const FRotator Current = Boss->GetActorRotation();
	const float Eased = FMath::InterpEaseInOut(0.0f, 1.0f, Alpha, 2.0f);
	Boss->SetActorRotation(FRotator(Current.Pitch, TurnFromYaw + TurnDeltaYaw * Eased, Current.Roll));
	if (Alpha < 1.0f) return;
	World->GetTimerManager().ClearTimer(TurnTimer);
	FinishTurn();
}

void UNFGA_BossFanVolley::FinishTurn()
{
	if (!IsActive()) return;
	if (TurnPurpose == ETurnPurpose::ReturnToOriginal)
	{
		RestoreOriginalYaw();
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		return;
	}
	StartVolley();
}

void UNFGA_BossFanVolley::RestoreOriginalYaw()
{
	if (!bHasOriginalYaw) return;
	bHasOriginalYaw = false;
	if (ANF_BossBase* Boss = GetBoss(); IsValid(Boss) && Boss->HasAuthority())
	{
		const FRotator Current = Boss->GetActorRotation();
		Boss->SetActorRotation(FRotator(Current.Pitch, OriginalYaw, Current.Roll));
	}
}

void UNFGA_BossFanVolley::PlayVolleyMontage_Implementation(int32 VolleyIndex)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !VolleyMontage) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		ANF_SkillCastVisual::SpawnForCast(Boss, Mesh->GetFName(), VolleyMontage,
			FMath::Max(VolleyMontagePlayRate, 0.01f), VolleyMontageStartSection);
	}
}

void UNFGA_BossFanVolley::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimer);
		World->GetTimerManager().ClearTimer(TurnTimer);
	}
	// Any exit (cancel, boss death, StateTree abort) leaves the boss facing its original direction.
	RestoreOriginalYaw();
	if (bWasCancelled)
	{
		for (const TWeakObjectPtr<ANF_BossLinearProjectile>& Projectile : Projectiles)
		{
			if (Projectile.IsValid()) Projectile->Destroy();
		}
	}
	Projectiles.Reset();
	RemainingAngles.Reset();
	bWaitingForFire = false;
	CurrentVolleyIndex = 0;
	CurrentYawOffset = 0.0f;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
