#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossRadialSlam.h"
#include "GAS/Tags/NFTag_BossDamage.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GamePlay/Combat/Boss/NF_BossBase.h"
#include "GamePlay/Combat/GameplayCue/NF_BossLineExplosionChain.h"
#include "GamePlay/Combat/GameplayCue/NF_BossLineTelegraph.h"
#include "GamePlay/Combat/GameplayCue/NF_BossNiagaraBurst.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"
#include "GameplayEffect.h"
#include "GAS/Tags/NFGameplayCueTags.h"
#include "GAS/Tags/NFTag_AttackType.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "Sound/SoundBase.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraSystem.h"
#include "Player/Character/NF_Player.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UNFGA_BossRadialSlam::UNFGA_BossRadialSlam()
{
	DamageDataTag = NFTag_BossDamage::RadialSlam_Circle;
	LineDamageDataTag = NFTag_BossDamage::RadialSlam_Line;
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	WindupCueTag = NFGameplayCueTags::GameplayCue_Boss_RadialSlam_Windup;
	ImpactCueTag = NFGameplayCueTags::GameplayCue_Boss_RadialSlam_Impact;
	LineCueTag = NFGameplayCueTags::GameplayCue_Boss_RadialSlam_Line;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CircleTelegraph(
		TEXT("/Game/ProjectNF/Dev/GamePlay/Boss/M_BossCircleTelegraph.M_BossCircleTelegraph"));
	CircleWarningMaterial = CircleTelegraph.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LineTelegraph(
		TEXT("/Game/ProjectNF/Dev/GamePlay/Boss/M_BossLineTelegraph.M_BossLineTelegraph"));
	LineWarningMaterial = LineTelegraph.Object;
}

void UNFGA_BossRadialSlam::GetDamageDataTags(TArray<FGameplayTag>& OutTags) const
{
	Super::GetDamageDataTags(OutTags);
	if (LineDamageDataTag.IsValid()) OutTags.AddUnique(LineDamageDataTag);
}

bool UNFGA_BossRadialSlam::IsLivingPlayer(ANF_Player* Player)
{
	if (!IsValid(Player)) return false;
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Player);
	return !ASC || !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
}

FVector UNFGA_BossRadialSlam::GetMeshForward2D() const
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

FVector UNFGA_BossRadialSlam::ProjectToGround(const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!World) return Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossRadialSlamGround), false, GetBoss());
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.0f, 0.0f, 500.0f),
		Location - FVector(0.0f, 0.0f, 5000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint;
	}
	return Location;
}

void UNFGA_BossRadialSlam::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ANF_BossBase* Boss = GetBoss();
	if (!Boss || !ActorInfo || !ActorInfo->IsNetAuthority() || !LineWarningMaterial
		|| !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	StartYaw = Boss->GetActorRotation().Yaw;
	CurrentRepeatIndex = 0;
	BeginRepetition();
}

void UNFGA_BossRadialSlam::BeginRepetition()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	// Snapshot the circle from the boss's facing at this repetition.
	const FVector Forward = GetMeshForward2D();
	CircleCenter = ProjectToGround(Boss->GetActorLocation() + Forward * CircleForwardOffset);
	// The circle decal fills and disappears exactly at the circle hit.
	const float CircleLifetime = FMath::Max(CircleWarningDuration, 0.01f) + FMath::Max(StrikeDelay, 0.0f);
	ShowTelegraph(CircleCenter, CircleRadius, CircleLifetime, false, CircleLifetime, CircleWarningMaterial.Get());
	UE_LOG(LogTemp, Display, TEXT("[BossRadialSlam] Repeat %d/%d Circle=%s Yaw=%.1f"),
		CurrentRepeatIndex + 1, FMath::Max(RepeatCount, 1), *CircleCenter.ToString(), Forward.Rotation().Yaw);
	GetWorld()->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::BeginWindup,
		FMath::Max(CircleWarningDuration, 0.01f), false);
}

void UNFGA_BossRadialSlam::BeginWindup()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	PlaySlamMontage(CurrentRepeatIndex);
	if (!IsActive()) return;
	PlaySlamWindupSound(CurrentRepeatIndex, FVector::ZeroVector);
	if (!IsActive()) return;
	if (StrikeDelay > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::StrikeCircle, StrikeDelay, false);
	}
	else StrikeCircle();
}

void UNFGA_BossRadialSlam::StrikeCircle()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	PlayCircleNiagara(CurrentRepeatIndex, CircleCenter, CircleRadius);
	if (!IsActive()) return;
	PlaySlamImpactSound(CurrentRepeatIndex, CircleCenter);
	if (!IsActive()) return;
	const FGameplayEffectSpecHandle Spec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass), DamageMagnitudeTag,
		GetConfiguredDamage(DamageDataTag, CircleDamage));
	if (Spec.IsValid()) Spec.Data->AddDynamicAssetTag(NFTag_AttackType::Attack_Type_Melee);
	int32 HitCount = 0;
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		if (!IsLivingPlayer(Player)) continue;
		const FVector Location = Player->GetActorLocation();
		if (FVector::DistSquared2D(Location, CircleCenter) > FMath::Square(CircleRadius)
			|| FMath::Abs(Location.Z - CircleCenter.Z) > HitHalfHeight) continue;
		ApplyEffectToActor(Player, Spec);
		++HitCount;
		if (!IsActive()) return;
	}

	// Lines start at the circle centre, at fixed angles from the boss facing (player positions are ignored).
	DestroyLineWarnings();
	LineAreas.Reset();
	const float BaseYaw = GetMeshForward2D().Rotation().Yaw;
	const float Length = FMath::Max(LineLength, 1.0f);
	const FVector Extent(Length * 0.5f, FMath::Max(LineWidth, 1.0f) * 0.5f, FMath::Max(HitHalfHeight, 1.0f));
	for (const float Angle : LineAngles)
	{
		const float Yaw = BaseYaw + Angle;
		const FVector Direction = FRotator(0.0f, Yaw, 0.0f).Vector();
		const FVector Center = CircleCenter + Direction * (Length * 0.5f);
		const FTransform DecalTransform(FRotator(-90.0f, Yaw, 0.0f), Center);
		auto* Warning = World->SpawnActorDeferred<ANF_BossLineTelegraph>(ANF_BossLineTelegraph::StaticClass(),
			DecalTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Warning) continue; // Never damage a line that was not warned.
		Warning->Initialize(LineWarningMaterial, Extent);
		Warning->FinishSpawning(DecalTransform);
		LineWarnings.Add(Warning);
		LineAreas.Add({CircleCenter, CircleCenter + Direction * Length, FTransform(FRotator(0.0f, Yaw, 0.0f), Center), Extent});
	}
	UE_LOG(LogTemp, Display, TEXT("[BossRadialSlam] Circle hit %d player(s); %d line warning(s)"), HitCount, LineAreas.Num());
	World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::StrikeLines,
		FMath::Max(LineWarningDuration, 0.01f), false);
}

void UNFGA_BossRadialSlam::StrikeLines()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	DestroyLineWarnings();
	const TArray<FLineArea> Areas = LineAreas;
	for (int32 Index = 0; Index < Areas.Num(); ++Index)
	{
		PlayLineNiagara(CurrentRepeatIndex, Index, Areas[Index].Start, Areas[Index].End);
		if (!IsActive()) return;
	}
	// One sound for all lines; the GC Blueprint picks the sound in Play Cue Sound.
	if (!Areas.IsEmpty() && LineCueTag.IsValid()) ExecuteBossSoundCue(LineCueTag, nullptr, Areas[0].Start);
	// All three lines hit at once; a player overlapping several lines is hit once.
	TSet<ANF_Player*> Victims;
	for (const FLineArea& Area : Areas)
	{
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Area.BoxTransform.GetLocation(), Area.BoxTransform.GetRotation(),
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(Area.Extent));
		for (const FOverlapResult& Overlap : Overlaps)
		{
			if (ANF_Player* Player = Cast<ANF_Player>(Overlap.GetActor()); IsLivingPlayer(Player)) Victims.Add(Player);
		}
	}
	const FGameplayEffectSpecHandle Spec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass), DamageMagnitudeTag,
		GetConfiguredDamage(LineDamageDataTag, LineDamage));
	if (Spec.IsValid()) Spec.Data->AddDynamicAssetTag(NFTag_AttackType::Attack_Type_Melee);
	for (ANF_Player* Player : Victims)
	{
		ApplyEffectToActor(Player, Spec);
		if (!IsActive()) return;
	}
	LineAreas.Reset();
	UE_LOG(LogTemp, Display, TEXT("[BossRadialSlam] Lines hit %d player(s)"), Victims.Num());

	if (RepeatInterval > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::AfterRepetition, RepeatInterval, false);
	}
	else AfterRepetition();
}

void UNFGA_BossRadialSlam::AfterRepetition()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss)) return;
	++CurrentRepeatIndex;
	if (CurrentRepeatIndex < FMath::Max(RepeatCount, 1))
	{
		StartTurn(StartYaw + TurnStepDegrees * CurrentRepeatIndex, false);
	}
	else
	{
		// Pattern finished: turn back to the starting yaw, then end.
		StartTurn(StartYaw, true);
	}
}

void UNFGA_BossRadialSlam::StartTurn(const float TargetYaw, const bool bFinalReturn)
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
		bFinalReturn ? FinishPattern() : BeginRepetition();
		return;
	}
	World->GetTimerManager().SetTimer(TurnTimer, this, &ThisClass::UpdateTurn, 1.0f / 60.0f, true);
}

void UNFGA_BossRadialSlam::UpdateTurn()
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
	bTurnIsFinalReturn ? FinishPattern() : BeginRepetition();
}

void UNFGA_BossRadialSlam::FinishPattern()
{
	if (IsActive()) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNFGA_BossRadialSlam::DestroyLineWarnings()
{
	for (const auto& Warning : LineWarnings) if (IsValid(Warning)) Warning->Destroy();
	LineWarnings.Reset();
}

void UNFGA_BossRadialSlam::PlaySlamMontage_Implementation(int32 InRepeatIndex)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !SlamMontage) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		ANF_SkillCastVisual::SpawnForCast(Boss, Mesh->GetFName(), SlamMontage,
			FMath::Max(SlamMontagePlayRate, 0.01f), SlamMontageStartSection);
	}
}

void UNFGA_BossRadialSlam::PlayCircleNiagara_Implementation(int32 InRepeatIndex, FVector Center, float Radius)
{
	if (ANF_BossBase* Boss = GetBoss(); IsValid(Boss) && Boss->HasAuthority() && CircleImpactNiagara)
	{
		ANF_BossNiagaraBurst::SpawnBurst(Boss, CircleImpactNiagara, Center, FRotator::ZeroRotator, CircleImpactNiagaraScale);
	}
}

void UNFGA_BossRadialSlam::PlayLineNiagara_Implementation(int32 InRepeatIndex, int32 LineIndex, FVector Start, FVector End)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss) || !Boss->HasAuthority() || !LineChainNiagara) return;
	FNF_BossLineChainParams Params;
	Params.System = LineChainNiagara;
	Params.Start = Start;
	Params.End = End;
	Params.Spacing = FMath::Max(LineChainSpacing, 10.0f);
	Params.Interval = FMath::Max(LineChainInterval, 0.0f);
	Params.Scale = LineChainScale;
	ANF_BossLineExplosionChain::SpawnChain(Boss, Params);
}

void UNFGA_BossRadialSlam::PlaySlamWindupSound_Implementation(int32 InRepeatIndex, FVector Location)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss) || !Boss->HasAuthority()) return;
	if (Location.IsZero())
	{
		Location = Boss->GetActorLocation();
		if (const USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh();
			IsValid(Mesh) && !WindupSoundSocket.IsNone() && Mesh->DoesSocketExist(WindupSoundSocket))
		{
			Location = Mesh->GetSocketLocation(WindupSoundSocket);
		}
	}
	ExecuteBossSoundCue(WindupCueTag, WindupSound, Location);
}

void UNFGA_BossRadialSlam::PlaySlamImpactSound_Implementation(int32 InRepeatIndex, FVector Location)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss) || !Boss->HasAuthority()) return;
	ExecuteBossSoundCue(ImpactCueTag, ImpactSound, Location.IsZero() ? Boss->GetActorLocation() : Location);
}

void UNFGA_BossRadialSlam::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimer);
		World->GetTimerManager().ClearTimer(TurnTimer);
	}
	DestroyLineWarnings();
	LineAreas.Reset();
	// A cancelled pattern still leaves the boss facing its starting direction.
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
