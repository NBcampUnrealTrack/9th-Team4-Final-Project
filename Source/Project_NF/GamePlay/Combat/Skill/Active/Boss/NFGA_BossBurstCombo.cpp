#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossBurstCombo.h"
#include "GAS/Tags/NFTag_BossDamage.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GamePlay/Combat/Boss/NF_BossBase.h"
#include "GamePlay/Combat/GameplayCue/NF_BossNiagaraBurst.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"
#include "GameplayEffect.h"
#include "GAS/Tags/NFGameplayCueTags.h"
#include "GAS/Tags/NFTag_AttackType.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraSystem.h"
#include "Player/Character/NF_Player.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UNFGA_BossBurstCombo::UNFGA_BossBurstCombo()
{
	DamageDataTag = NFTag_BossDamage::BurstCombo_Front;
	DamageMagnitudeTag = NFTag_BossCombat::Data_Damage;
	WarningCueTag = NFGameplayCueTags::GameplayCue_Boss_BurstCombo_Warning;
	HitCueTag = NFGameplayCueTags::GameplayCue_Boss_BurstCombo_Hit;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CircleTelegraph(
		TEXT("/Game/ProjectNF/Dev/GamePlay/Boss/M_BossCircleTelegraph.M_BossCircleTelegraph"));
	WarningMaterial = CircleTelegraph.Object;

	// Attack4: the tail bursts out ~8 m in front (mesh +Y) at ~0.6 s.
	FNF_BossBurstComboStep Front;
	Front.HitDelay = 0.6f;
	Front.CenterDistance = 800.0f;
	Front.CenterYawOffset = 90.0f;
	Front.Radius = 450.0f;
	Front.DamageTag = NFTag_BossDamage::BurstCombo_Front;
	Front.Damage = 40.0f;
	// Attack5: the head bursts out around the boss at ~0.6 s; the circle is centred on the boss.
	FNF_BossBurstComboStep Center;
	Center.HitDelay = 0.6f;
	Center.CenterDistance = 0.0f;
	Center.Radius = 700.0f;
	Center.DamageTag = NFTag_BossDamage::BurstCombo_Center;
	Center.Damage = 50.0f;
	Steps = {Front, Center, Front};
}

void UNFGA_BossBurstCombo::GetDamageDataTags(TArray<FGameplayTag>& OutTags) const
{
	for (const FNF_BossBurstComboStep& Step : Steps)
	{
		if (Step.DamageTag.IsValid()) OutTags.AddUnique(Step.DamageTag);
	}
}

bool UNFGA_BossBurstCombo::IsLivingPlayer(ANF_Player* Player)
{
	if (!IsValid(Player)) return false;
	const UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Player);
	return !ASC || !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead);
}

float UNFGA_BossBurstCombo::ToGameTime(const FNF_BossBurstComboStep& Step, const float AnimTime)
{
	return FMath::Max(AnimTime, 0.0f) / FMath::Max(Step.PlayRate, 0.01f);
}

FVector UNFGA_BossBurstCombo::ProjectToGround(const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!World) return Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFBossBurstComboGround), false, GetBoss());
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.0f, 0.0f, 500.0f),
		Location - FVector(0.0f, 0.0f, 5000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint;
	}
	return Location;
}

void UNFGA_BossBurstCombo::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ANF_BossBase* Boss = GetBoss();
	if (!Boss || !ActorInfo || !ActorInfo->IsNetAuthority() || Steps.IsEmpty()
		|| !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	CurrentStepIndex = 0;
	BeginStep();
}

void UNFGA_BossBurstCombo::BeginStep()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	const FNF_BossBurstComboStep& Step = Steps[CurrentStepIndex];
	const FVector Direction = FRotator(0.0f, Boss->GetActorRotation().Yaw + Step.CenterYawOffset, 0.0f).Vector();
	StepCenter = ProjectToGround(Boss->GetActorLocation() + Direction * Step.CenterDistance);
	// The decal warns the exact circle that is hit; it fills and disappears at the hit.
	const float WarningLifetime = FMath::Max(Step.WarningLeadTime + ToGameTime(Step, Step.HitDelay), 0.01f);
	ShowTelegraph(StepCenter, Step.Radius, WarningLifetime, false, WarningLifetime, WarningMaterial.Get());
	if (WarningCueTag.IsValid()) ExecuteBossSoundCue(WarningCueTag, nullptr, StepCenter);
	UE_LOG(LogTemp, Display, TEXT("[BossBurstCombo] Step %d/%d warn Center=%s Radius=%.0f Hit in %.2fs"),
		CurrentStepIndex + 1, Steps.Num(), *StepCenter.ToString(), Step.Radius, WarningLifetime);
	if (Step.WarningLeadTime > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::StartStepMontage, Step.WarningLeadTime, false);
	}
	else StartStepMontage();
}

void UNFGA_BossBurstCombo::StartStepMontage()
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
	PlayStepMontage(CurrentStepIndex);
	if (!IsActive()) return;
	const float Delay = ToGameTime(Steps[CurrentStepIndex], Steps[CurrentStepIndex].HitDelay);
	if (Delay > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::HitStep, Delay, false);
	}
	else HitStep();
}

void UNFGA_BossBurstCombo::HitStep()
{
	ANF_BossBase* Boss = GetBoss();
	UWorld* World = GetWorld();
	if (!IsActive() || !IsValid(Boss) || !World || !Boss->HasAuthority()) return;
	if (Boss->IsDefeated())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	const FNF_BossBurstComboStep Step = Steps[CurrentStepIndex];
	PlayStepNiagara(CurrentStepIndex, StepCenter, Step.Radius);
	if (!IsActive()) return;
	if (HitCueTag.IsValid()) ExecuteBossSoundCue(HitCueTag, nullptr, StepCenter);

	const FGameplayEffectSpecHandle Spec = MakeBossEffectSpec(ResolveDamageEffect(DamageEffectClass), DamageMagnitudeTag,
		GetConfiguredDamage(Step.DamageTag, Step.Damage));
	if (Spec.IsValid()) Spec.Data->AddDynamicAssetTag(NFTag_AttackType::Attack_Type_Melee);
	int32 HitCount = 0;
	for (TActorIterator<ANF_Player> It(World); It; ++It)
	{
		ANF_Player* Player = *It;
		if (!IsLivingPlayer(Player)) continue;
		const FVector Location = Player->GetActorLocation();
		if (FVector::DistSquared2D(Location, StepCenter) > FMath::Square(Step.Radius)
			|| FMath::Abs(Location.Z - StepCenter.Z) > HitHalfHeight) continue;
		ApplyEffectToActor(Player, Spec);
		++HitCount;
		if (!IsActive()) return;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossBurstCombo] Step %d/%d hit %d player(s)"), CurrentStepIndex + 1, Steps.Num(), HitCount);

	// Let the montage finish before the next step's warning.
	const float MontageLength = Step.Montage ? ToGameTime(Step, Step.Montage->GetPlayLength()) : 0.0f;
	const float Remaining = FMath::Max(MontageLength - static_cast<float>(World->GetTimeSeconds() - MontageStartTime), 0.0f)
		+ FMath::Max(StepInterval, 0.0f);
	if (Remaining > 0.0f)
	{
		World->GetTimerManager().SetTimer(PhaseTimer, this, &ThisClass::FinishStep, Remaining, false);
	}
	else FinishStep();
}

void UNFGA_BossBurstCombo::FinishStep()
{
	if (!IsActive()) return;
	++CurrentStepIndex;
	if (Steps.IsValidIndex(CurrentStepIndex))
	{
		BeginStep();
		return;
	}
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNFGA_BossBurstCombo::PlayStepMontage_Implementation(int32 StepIndex)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsActive() || !IsValid(Boss) || !Boss->HasAuthority() || Boss->IsDefeated() || !Steps.IsValidIndex(StepIndex)) return;
	const FNF_BossBurstComboStep& Step = Steps[StepIndex];
	if (!Step.Montage) return;
	if (USkeletalMeshComponent* Mesh = Boss->GetBossSkeletalMesh(); IsValid(Mesh))
	{
		ANF_SkillCastVisual::SpawnForCast(Boss, Mesh->GetFName(), Step.Montage,
			FMath::Max(Step.PlayRate, 0.01f), Step.StartSection);
	}
}

void UNFGA_BossBurstCombo::PlayStepNiagara_Implementation(int32 StepIndex, FVector Center, float Radius)
{
	ANF_BossBase* Boss = GetBoss();
	if (!IsValid(Boss) || !Boss->HasAuthority() || !Steps.IsValidIndex(StepIndex) || !Steps[StepIndex].HitNiagara) return;
	ANF_BossNiagaraBurst::SpawnBurst(Boss, Steps[StepIndex].HitNiagara, Center, FRotator::ZeroRotator,
		Steps[StepIndex].HitNiagaraScale);
}

void UNFGA_BossBurstCombo::EndAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const bool bReplicateEndAbility, const bool bWasCancelled)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PhaseTimer);
	}
	CurrentStepIndex = 0;
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
