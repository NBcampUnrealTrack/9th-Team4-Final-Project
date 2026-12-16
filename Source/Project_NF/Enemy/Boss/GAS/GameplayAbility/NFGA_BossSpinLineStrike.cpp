#include "NFGA_BossSpinLineStrike.h"
#include "Common/GAS/Tags/NFTag_BossDamage.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Enemy/Boss/Character/NF_BossBase.h"
#include "Enemy/Boss/GAS/GameplayCue/NF_BossLineExplosionChain.h"
#include "Enemy/Boss/GAS/GameplayCue/NF_BossLineTelegraph.h"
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

UNFGA_BossSpinLineStrike::UNFGA_BossSpinLineStrike()
{
	DamageDataTag = NFTag_BossDamage::SpinLineStrike_Line;
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	WindupCueTag = NFGameplayCueTags::GameplayCue_Boss_SpinLineStrike_Windup;
	ImpactCueTag = NFGameplayCueTags::GameplayCue_Boss_SpinLineStrike_Impact;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LineTelegraph(
		TEXT("/Game/ProjectNF/Dev/GamePlay/Boss/M_BossLineTelegraph.M_BossLineTelegraph"));
	WarningMaterial = LineTelegraph.Object;
}

bool UNFGA_BossSpinLineStrike::IsLivingPlayer(ANF_Player* Player)
{
	if (!IsValid(Player)) return false;
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Player);
	return !ASC || !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
}

float UNFGA_BossSpinLineStrike::ToGameTime(const float AnimTime) const
{
	return FMath::Max(AnimTime, 0.0f) / FMath::Max(StrikeMontagePlayRate, 0.01f);
}

FVector UNFGA_BossSpinLineStrike::ProjectToGround(const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!World) return Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossSpinLineGround), false, GetBoss());
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.0f, 0.0f, 500.0f),
		Location - FVector(0.0f, 0.0f, 5000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint;
	}
	return Location;
}

void UNFGA_BossSpinLineStrike::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ANF_BossBase* Boss = GetBoss();
	if (!Boss || !ActorInfo || !ActorInfo->IsNetAuthority() || !WarningMaterial
		|| !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	StartYaw = Boss->GetActorRotation().Yaw;
	CurrentRepeatIndex = 0;
	BeginRepetition();
}

void UNFGA_BossSpinLineStrike::BeginRepetition()
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	const float CurrentYaw = Boss->GetActorRotation().Yaw;
	float TargetYaw;
	if (const ANF_Player* Target = PickTargetPlayer())
	{
		// Turn so the strike direction (actor yaw + StrikeYawOffset) points at the target.
		const FVector ToTarget = Target->GetActorLocation() - Boss->GetActorLocation();
		TargetYaw = ToTarget.Rotation().Yaw - StrikeYawOffset;
		UE_LOG(LogTemp, Display, TEXT("[BossSpinLineStrike] Repeat %d/%d aiming at %s"),
			CurrentRepeatIndex + 1, FMath::Max(RepeatCount, 1), *GetNameSafe(Target));
	}
	else
	{
		// No living player: random direction, at least MinTurnAngle away from the current facing (either side).
		const float MinAngle = FMath::Clamp(MinTurnAngle, 0.0f, 180.0f);
		TargetYaw = CurrentYaw + FMath::FRandRange(MinAngle, 180.0f) * (FMath::RandBool() ? 1.0f : -1.0f);
		UE_LOG(LogTemp, Display, TEXT("[BossSpinLineStrike] Repeat %d/%d no target, random turn"),
			CurrentRepeatIndex + 1, FMath::Max(RepeatCount, 1));
	}
	StartTurn(TargetYaw, false);
}

ANF_Player* UNFGA_BossSpinLineStrike::PickTargetPlayer() const
{
	const ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsValid(Boss) || !World) return nullptr;
	TArray<ANF_Player*> Candidates;
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		if (IsLivingPlayer(*It) && IsInBossArena(*It)) Candidates.Add(*It);
	}
	if (Candidates.IsEmpty()) return nullptr;
	const FVector BossLocation = Boss->GetActorLocation();
	// 일정 확률로 가장 먼 플레이어를 노린다(멀리서 버티는 플레이어 견제).
	if (FarthestTargetChance > 0.0f && FMath::FRand() < FarthestTargetChance)
	{
		ANF_Player* Farthest = nullptr;
		double FarthestDistSq = -1.0;
		for (ANF_Player* Player : Candidates)
		{
			const double DistSq = FVector::DistSquared2D(Player->GetActorLocation(), BossLocation);
			if (DistSq > FarthestDistSq)
			{
				FarthestDistSq = DistSq;
				Farthest = Player;
			}
		}
		return Farthest;
	}
	if (!bTargetNearestPlayer) return Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
	ANF_Player* Nearest = nullptr;
	double NearestDistSq = TNumericLimits<double>::Max();
	for (ANF_Player* Player : Candidates)
	{
		const double DistSq = FVector::DistSquared2D(Player->GetActorLocation(), BossLocation);
		if (DistSq < NearestDistSq)
		{
			NearestDistSq = DistSq;
			Nearest = Player;
		}
	}
	return Nearest;
}

void UNFGA_BossSpinLineStrike::ShowWarning()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	// Snapshot the strike line from the facing reached after the turn; the warning and the damage box match it.
	const float Yaw = Boss->GetActorRotation().Yaw + StrikeYawOffset;
	const FVector Direction = FRotator(0.0f, Yaw, 0.0f).Vector();
	const float Length = FMath::Max(LineLength, 1.0f);
	const FVector Origin = ProjectToGround(Boss->GetActorLocation());
	LineStart = Origin + Direction * LineStartOffset;
	LineEnd = LineStart + Direction * Length;
	const FVector Center = (LineStart + LineEnd) * 0.5f;
	LineExtent = FVector(Length * 0.5f, FMath::Max(LineWidth, 1.0f) * 0.5f, FMath::Max(LineHalfHeight, 1.0f));
	LineBoxTransform = FTransform(FRotator(0.0f, Yaw, 0.0f), Center);

	DestroyWarning();
	const FTransform DecalTransform(FRotator(-90.0f, Yaw, 0.0f), Center);
	Warning = World->SpawnActorDeferred<ANF_BossLineTelegraph>(ANF_BossLineTelegraph::StaticClass(),
		DecalTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Warning)
	{
		// Never damage a line that was not warned.
		UE_LOG(LogTemp, Warning, TEXT("[BossSpinLineStrike] Warning spawn failed; ending pattern."));
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	Warning->Initialize(WarningMaterial, LineExtent);
	Warning->FinishSpawning(DecalTransform);

	if (WarningLeadTime > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::StartStrike, WarningLeadTime, false);
	}
	else StartStrike();
}

void UNFGA_BossSpinLineStrike::StartStrike()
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
	if (bIgnorePlayersDuringStrike) Boss->SetMeshIgnoresPlayers(true);
	PlayStrikeMontage(CurrentRepeatIndex);
	if (!IsActive()) return;
	PlayStrikeWindupSound(CurrentRepeatIndex, FVector::ZeroVector);
	if (!IsActive()) return;
	const float Delay = ToGameTime(StrikeDelay);
	if (Delay > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::Strike, Delay, false);
	}
	else Strike();
}

void UNFGA_BossSpinLineStrike::Strike()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	DestroyWarning();
	PlayStrikeNiagara(CurrentRepeatIndex, LineStart, LineEnd);
	if (!IsActive()) return;
	PlayStrikeImpactSound(CurrentRepeatIndex, LineEnd);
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
		GetConfiguredDamage(DamageDataTag, Damage));
	if (Spec.IsValid()) Spec.Data->AddDynamicAssetTag(NFTag_AttackType::Attack_Type_Melee);
	for (ANF_Player* Player : Victims)
	{
		ApplyEffectToActor(Player, Spec);
		if (!IsActive()) return;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossSpinLineStrike] Strike %d/%d hit %d player(s)"),
		CurrentRepeatIndex + 1, FMath::Max(RepeatCount, 1), Victims.Num());

	// Let the montage finish before turning again.
	const float MontageLength = StrikeMontage ? ToGameTime(StrikeMontage->GetPlayLength()) : 0.0f;
	const float Remaining = FMath::Max(MontageLength - static_cast<float>(World->GetTimeSeconds() - MontageStartTime), 0.0f)
		+ FMath::Max(RepeatInterval, 0.0f);
	if (Remaining > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::FinishRepetition, Remaining, false);
	}
	else FinishRepetition();
}

void UNFGA_BossSpinLineStrike::FinishRepetition()
{
	if (!IsActive()) return;
	// The strike montage has finished (the head is back up): players are blocked by the body again.
	if (ANF_BossBase* Boss = GetBoss(); IsValid(Boss)) Boss->SetMeshIgnoresPlayers(false);
	++CurrentRepeatIndex;
	if (CurrentRepeatIndex < FMath::Max(RepeatCount, 1))
	{
		BeginRepetition();
		return;
	}
	// All repetitions done: turn back to the starting yaw, then end.
	StartTurn(StartYaw, true);
}

void UNFGA_BossSpinLineStrike::StartTurn(const float TargetYaw, const bool bFinalReturn)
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
		bFinalReturn ? FinishPattern() : ShowWarning();
		return;
	}
	World->GetTimerManager().SetTimer(TurnTimer, this, &ThisClass::UpdateTurn, 1.0f / 60.0f, true);
}

void UNFGA_BossSpinLineStrike::UpdateTurn()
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
	bTurnIsFinalReturn ? FinishPattern() : ShowWarning();
}

void UNFGA_BossSpinLineStrike::FinishPattern()
{
	if (IsActive()) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNFGA_BossSpinLineStrike::DestroyWarning()
{
	if (IsValid(Warning)) Warning->Destroy();
	Warning = nullptr;
}

void UNFGA_BossSpinLineStrike::PlayStrikeMontage_Implementation(int32 InRepeatIndex)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !StrikeMontage) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		Boss->PlayCastMontage(StrikeMontage,
			FMath::Max(StrikeMontagePlayRate, 0.01f), StrikeMontageStartSection);
	}
}

void UNFGA_BossSpinLineStrike::PlayStrikeNiagara_Implementation(int32 InRepeatIndex, FVector Start, FVector End)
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

void UNFGA_BossSpinLineStrike::PlayStrikeWindupSound_Implementation(int32 InRepeatIndex, FVector Location)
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

void UNFGA_BossSpinLineStrike::PlayStrikeImpactSound_Implementation(int32 InRepeatIndex, FVector Location)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss) || !Boss->HasAuthority()) return;
	ExecuteBossSoundCue(ImpactCueTag, ImpactSound, Location.IsZero() ? Boss->GetActorLocation() : Location);
}

void UNFGA_BossSpinLineStrike::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimer);
		World->GetTimerManager().ClearTimer(TurnTimer);
	}
	DestroyWarning();
	// Never leave the mesh ignoring players (cancel, death, stage change...).
	if (ANF_BossBase* Boss = GetBoss(); IsValid(Boss) && Boss->HasAuthority()) Boss->SetMeshIgnoresPlayers(false);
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
