#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossLineStrike.h"
#include "GAS/Tags/NFTag_BossDamage.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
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
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraSystem.h"
#include "Player/Character/NF_Player.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	bool IsLivingPlayer(ANF_Player* Player)
	{
		return IsValid(Player) && Player->GetAbilitySystemComponent()
			&& !Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
	}
}

UNFGA_BossLineStrike::UNFGA_BossLineStrike()
{
	DamageDataTag = NFTag_BossDamage::LineStrike;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
		TEXT("/Game/ProjectNF/Dev/GamePlay/Boss/M_BossLineTelegraph.M_BossLineTelegraph"));
	WarningMaterial = Material.Object;
	WarningCueTag = NFGameplayCueTags::GameplayCue_Boss_LineStrike_Warning;
	StrikeCueTag = NFGameplayCueTags::GameplayCue_Boss_LineStrike_Strike;
}

void UNFGA_BossLineStrike::ActivateAbility(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ANF_BossBase* Boss = GetBoss();
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] Start GA=%s Boss=%s Authority=%d Material=%s Montage=%s Niagara=%s Socket=%s Range=%.1f Warning=%.2f Delay=%.2f"),
		*GetClass()->GetPathName(), *GetNameSafe(Boss), ActorInfo && ActorInfo->IsNetAuthority(), *GetPathNameSafe(WarningMaterial.Get()),
		*GetPathNameSafe(ShotMontage.Get()), *GetPathNameSafe(LaunchNiagaraSystem.Get()), *LaunchEffectSocket.ToString(), TargetRange, WarningDuration, StrikeDelay);
	if (!Boss || !ActorInfo || !ActorInfo->IsNetAuthority() || !WarningMaterial
		|| !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossLineDiag] Activation rejected: invalid boss/authority/material or CommitAbility failed."));
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	CurrentStrikeIndex = 0;
	BeginCycle();
}

ANF_Player* UNFGA_BossLineStrike::PickRandomTargetInRange() const
{
	const ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsValid(Boss) || !World) return nullptr;
	const FVector BossLocation = Boss->GetActorLocation();
	const double RangeSquared = FMath::Square(static_cast<double>(FMath::Max(TargetRange, 1.f)));
	TArray<ANF_Player*> Candidates;
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		if (IsLivingPlayer(Player) && IsInBossArena(Player) && FVector::DistSquared2D(Player->GetActorLocation(), BossLocation) <= RangeSquared)
			Candidates.Add(Player);
	}
	return Candidates.IsEmpty() ? nullptr : Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
}

FVector UNFGA_BossLineStrike::GetMeshForward2D() const
{
	const ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss)) return FVector::ForwardVector;
	FVector Forward = Boss->GetActorForwardVector();
	if (const USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh) && !MeshForwardAxis.IsNearlyZero())
		Forward = Mesh->GetComponentTransform().TransformVectorNoScale(MeshForwardAxis);
	Forward.Z = 0.f;
	return Forward.IsNearlyZero() ? FVector::ForwardVector : Forward.GetSafeNormal();
}

void UNFGA_BossLineStrike::BeginCycle()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || !World) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	// Every cycle re-selects one target from the players' current positions.
	const float FacingYaw = GetMeshForward2D().Rotation().Yaw;
	AimYaw = FacingYaw;
	ANF_Player* Target = PickRandomTargetInRange();
	FVector ToTarget = Target ? Target->GetActorLocation() - Boss->GetActorLocation() : FVector::ZeroVector;
	ToTarget.Z = 0.f;
	if (Target && !ToTarget.IsNearlyZero()) AimYaw = ToTarget.Rotation().Yaw;
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] Cycle %d/%d Target=%s AimYaw=%.1f"),
		CurrentStrikeIndex + 1, FMath::Max(StrikeCount, 1), *GetNameSafe(Target), AimYaw);

	TurnDeltaYaw = FRotator::NormalizeAxis(AimYaw - FacingYaw);
	if (!bFaceTarget || FMath::IsNearlyZero(TurnDeltaYaw, 1.f))
	{
		BeginWarning();
		return;
	}
	TurnFromYaw = Boss->GetActorRotation().Yaw;
	if (TurnDuration <= 0.f)
	{
		const FRotator Current = Boss->GetActorRotation();
		Boss->SetActorRotation(FRotator(Current.Pitch, TurnFromYaw + TurnDeltaYaw, Current.Roll));
		BeginWarning();
		return;
	}
	TurnStartTime = World->GetTimeSeconds();
	World->GetTimerManager().SetTimer(TurnTimer, this, &ThisClass::UpdateTurn, 1.f / 60.f, true);
}

void UNFGA_BossLineStrike::UpdateTurn()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World)
	{
		if (World) World->GetTimerManager().ClearTimer(TurnTimer);
		return;
	}
	const float Alpha = FMath::Clamp(static_cast<float>((World->GetTimeSeconds() - TurnStartTime) / TurnDuration), 0.f, 1.f);
	const FRotator Current = Boss->GetActorRotation();
	Boss->SetActorRotation(FRotator(Current.Pitch,
		TurnFromYaw + TurnDeltaYaw * FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f), Current.Roll));
	if (Alpha < 1.f) return;
	World->GetTimerManager().ClearTimer(TurnTimer);
	BeginWarning();
}

void UNFGA_BossLineStrike::BeginWarning()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	FVector Origin;
	FindGroundPoint(Boss, Origin);
	StrikeOrigin = Origin;
	const float Length = FMath::Max(LineLength, 1.f);
	const float StartOffset = FMath::Clamp(LineStartOffset, 0.f, Length - 1.f);
	for (const float AngleOffset : LineAngles)
	{
		const float Yaw = FRotator::NormalizeAxis(AimYaw + AngleOffset);
		const FVector Direction = FRotator(0, Yaw, 0).Vector();
		const FVector Start = Origin + Direction * StartOffset;
		const FVector End = Origin + Direction * Length;
		const FRotator Rotation(0, Yaw, 0);
		const FVector Center = (Start + End) * 0.5f;
		const FVector Extent((Length - StartOffset) * 0.5f, FMath::Max(StrikeWidth, 1.f) * 0.5f,
			FMath::Max(StrikeHalfHeight, 1.f));
		const FTransform DecalTransform(FRotator(-90, Yaw, 0), Center);
		auto* Warning = GetWorld()->SpawnActorDeferred<ANF_BossLineTelegraph>(
			ANF_BossLineTelegraph::StaticClass(), DecalTransform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Warning) { UE_LOG(LogTemp, Warning, TEXT("[BossLineDiag] Warning actor spawn failed.")); continue; } // Never damage an area for which a warning could not be created.
		Warning->Initialize(WarningMaterial, Extent);
		Warning->FinishSpawning(DecalTransform);
		Warnings.Add(Warning);
		StrikeTransforms.Emplace(Rotation, Center);
		StrikeExtents.Add(Extent);
		StrikeStarts.Add(Start);
		StrikeEnds.Add(End);
	}
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] Strike %d/%d Lines=%d WarningsCreated=%d"),
		CurrentStrikeIndex + 1, FMath::Max(StrikeCount, 1), LineAngles.Num(), Warnings.Num());
	if (Warnings.IsEmpty())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
		return;
	}
	if (WarningCueTag.IsValid()) ExecuteBossSoundCue(WarningCueTag, nullptr, StrikeOrigin);
	GetWorld()->GetTimerManager().SetTimer(WarningTimer, this, &ThisClass::BeginStrikeWindup,
		FMath::Max(WarningDuration, 0.01f), false);
}

void UNFGA_BossLineStrike::BeginStrikeWindup()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] Windup: calling PlayStrikeMontage; strike in %.2fs"), StrikeDelay);
	WindupStartTime = GetWorld()->GetTimeSeconds();
	PlayStrikeMontage();
	if (!IsActive() || !IsValid(Boss) || Boss->IsDefeated()) return;
	if (StrikeDelay > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(StrikeTimer, this, &ThisClass::Strike, StrikeDelay, false);
	}
	else Strike();
}

void UNFGA_BossLineStrike::Strike()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !Boss || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] Strike: Areas=%d calling PlayStrikeNiagara"), StrikeTransforms.Num());
	PlayStrikeNiagara();
	if (!IsActive() || !IsValid(Boss) || Boss->IsDefeated()) return;
	if (StrikeCueTag.IsValid()) ExecuteBossSoundCue(StrikeCueTag, nullptr, StrikeOrigin);
	// Cosmetic chain per line; damage below hits the whole warned rectangle at once regardless of the chain.
	const TArray<FVector> Starts = StrikeStarts;
	const TArray<FVector> Ends = StrikeEnds;
	for (int32 Index = 0; Index < Starts.Num() && Index < Ends.Num(); ++Index)
	{
		PlayLineExplosionChain(Index, Starts[Index], Ends[Index]);
		if (!IsActive() || !IsValid(Boss) || Boss->IsDefeated()) return;
	}
	TSet<ANF_Player*> Victims;
	for (int32 Index = 0; Index < StrikeTransforms.Num(); ++Index)
	{
		TArray<FOverlapResult> Overlaps;
		GetWorld()->OverlapMultiByObjectType(Overlaps, StrikeTransforms[Index].GetLocation(),
			StrikeTransforms[Index].GetRotation(), FCollisionObjectQueryParams(ECC_Pawn),
			FCollisionShape::MakeBox(StrikeExtents[Index]));
		for (const FOverlapResult& Overlap : Overlaps)
			if (ANF_Player* Player = Cast<ANF_Player>(Overlap.GetActor()); IsLivingPlayer(Player))
				Victims.Add(Player);
	}
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] HitCandidates=%d"), Victims.Num());
	const FGameplayEffectSpecHandle Spec = MakeBossEffectSpec(ResolveDamageEffect(),
		NFTag_BossCombat::Data_Damage, GetConfiguredDamage(DamageDataTag, Damage));
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] DamageSpecValid=%d"), Spec.IsValid());
	for (ANF_Player* Player : Victims)
	{
		if (!IsActive()) return;
		ApplyEffectToActor(Player, Spec);
	}
	if (!IsActive()) return;

	// This strike is done: clear its warnings/areas, then either warn the next strike or finish.
	ClearCurrentStrike();
	++CurrentStrikeIndex;
	LastStrikeTime = GetWorld()->GetTimeSeconds();
	if (ReturnMontage && ShotMontage)
	{
		// Walk back once the attack starts blending out (Attack1 holds its lunge until then).
		const float ShotRate = FMath::Max(ShotMontagePlayRate, 0.01f);
		float ShotStart = 0.f;
		float SectionEnd = 0.f;
		if (const int32 Section = ShotMontage->GetSectionIndex(ShotMontageStartSection); Section != INDEX_NONE)
		{
			ShotMontage->GetSectionStartAndEndTime(Section, ShotStart, SectionEnd);
		}
		const double ShotBlendOutTime = WindupStartTime + (ShotMontage->GetPlayLength() - ShotStart) / ShotRate
			- ShotMontage->GetDefaultBlendOutTime();
		const float Delay = static_cast<float>(ShotBlendOutTime - LastStrikeTime);
		if (Delay > 0.f)
		{
			GetWorld()->GetTimerManager().SetTimer(ReturnTimer, this, &ThisClass::BeginReturn, Delay, false);
		}
		else BeginReturn();
		return;
	}
	if (CurrentStrikeIndex < FMath::Max(StrikeCount, 1) && StrikeInterval > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(NextStrikeTimer, this, &ThisClass::ContinueAfterStrike, StrikeInterval, false);
		return;
	}
	ContinueAfterStrike();
}

void UNFGA_BossLineStrike::BeginReturn()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || !World) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	const float Rate = FMath::Max(ReturnMontagePlayRate, 0.01f);
	float ReturnTime = 0.f;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh)
		&& ANF_SkillCastVisual::SpawnForCast(Boss, Mesh->GetFName(), ReturnMontage, Rate, NAME_None))
	{
		ReturnTime = FMath::Max(ReturnMontage->GetPlayLength() / Rate - ReturnMontage->GetDefaultBlendOutTime(), 0.f);
	}
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] Return montage=%s duration=%.2fs"), *GetNameSafe(ReturnMontage.Get()), ReturnTime);
	// Keep at least StrikeInterval between the strike and the next cycle, as without a return montage.
	const bool bMoreStrikes = CurrentStrikeIndex < FMath::Max(StrikeCount, 1);
	const float SinceStrike = static_cast<float>(World->GetTimeSeconds() - LastStrikeTime);
	const float Wait = FMath::Max(ReturnTime, bMoreStrikes ? StrikeInterval - SinceStrike : 0.f);
	if (Wait > 0.f)
	{
		World->GetTimerManager().SetTimer(ReturnEndTimer, this, &ThisClass::ContinueAfterStrike, Wait, false);
	}
	else ContinueAfterStrike();
}

void UNFGA_BossLineStrike::ContinueAfterStrike()
{
	if (!IsActive()) return;
	if (CurrentStrikeIndex < FMath::Max(StrikeCount, 1))
	{
		BeginCycle();
		return;
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNFGA_BossLineStrike::ClearCurrentStrike()
{
	for (const auto& Warning : Warnings) if (IsValid(Warning)) Warning->Destroy();
	Warnings.Reset();
	StrikeTransforms.Reset();
	StrikeExtents.Reset();
	StrikeStarts.Reset();
	StrikeEnds.Reset();
}

void UNFGA_BossLineStrike::PlayStrikeMontage_Implementation()
{
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] Native PlayStrikeMontage invoked (BP parent implementation)."));
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated()) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh) && ShotMontage)
	{
		const auto* MontageRelay = ANF_SkillCastVisual::SpawnForCast(Boss, Mesh->GetFName(), ShotMontage,
			FMath::Max(ShotMontagePlayRate, 0.01f), ShotMontageStartSection);
		UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] Montage request Relay=%s Montage=%s"), *GetNameSafe(MontageRelay), *GetPathNameSafe(ShotMontage.Get()));
	}
}

void UNFGA_BossLineStrike::PlayStrikeNiagara_Implementation()
{
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] Native PlayStrikeNiagara invoked (BP parent implementation)."));
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated()) return;
	if (LaunchNiagaraSystem)
	{
		USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh();
		if (IsValid(Mesh) && !LaunchEffectSocket.IsNone() && Mesh->DoesSocketExist(LaunchEffectSocket))
		{
			const FTransform SocketTransform = Mesh->GetSocketTransform(LaunchEffectSocket);
			const FQuat Rotation = SocketTransform.GetRotation() * LaunchEffectLocalRotation.Quaternion();
			ANF_BossNiagaraBurst::SpawnBurst(Boss, LaunchNiagaraSystem,
				SocketTransform.TransformPosition(LaunchEffectLocalOffset), Rotation.Rotator(), LaunchNiagaraScale);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[BossLineStrike] Launch VFX socket '%s' is missing on %s."),
				*LaunchEffectSocket.ToString(), *GetNameSafe(Boss));
		}
	}
}

void UNFGA_BossLineStrike::PlayLineExplosionChain_Implementation(int32 LineIndex, FVector Start, FVector End)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss) || !Boss->HasAuthority() || !ChainNiagaraSystem) return;
	const FVector Direction = FVector(End.X - Start.X, End.Y - Start.Y, 0.f).GetSafeNormal();
	const float Length = FVector::Dist2D(Start, End);
	const float Offset = FMath::Clamp(ChainStartOffset, 0.f, Length);
	FNF_BossLineChainParams Params;
	Params.System = ChainNiagaraSystem;
	Params.Start = Start + Direction * Offset;
	Params.End = End;
	Params.Spacing = FMath::Max(ChainSpacing, 10.f);
	Params.Interval = FMath::Max(ChainInterval, 0.f);
	Params.Scale = ChainNiagaraScale;
	Params.ZOffset = ChainZOffset;
	Params.bSnapToGround = bChainSnapToGround;
	ANF_BossLineExplosionChain::SpawnChain(Boss, Params);
}

void UNFGA_BossLineStrike::EndAbility(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, FGameplayAbilityActivationInfo ActivationInfo,
	bool bReplicateEndAbility, bool bWasCancelled)
{
	UE_LOG(LogTemp, Display, TEXT("[BossLineDiag] End GA=%s Boss=%s Cancelled=%d Active=%d Warnings=%d Areas=%d"),
		*GetClass()->GetPathName(), *GetNameSafe(GetBoss()), bWasCancelled, IsActive(), Warnings.Num(), StrikeTransforms.Num());
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(WarningTimer);
		GetWorld()->GetTimerManager().ClearTimer(StrikeTimer);
		GetWorld()->GetTimerManager().ClearTimer(NextStrikeTimer);
		GetWorld()->GetTimerManager().ClearTimer(TurnTimer);
		GetWorld()->GetTimerManager().ClearTimer(ReturnTimer);
		GetWorld()->GetTimerManager().ClearTimer(ReturnEndTimer);
	}
	ClearCurrentStrike();
	CurrentStrikeIndex = 0;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
