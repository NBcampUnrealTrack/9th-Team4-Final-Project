#include "NF_OnHitDamageZone.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GamePlay/Skill/Execution/Effects/NF_AreaDamageComponent.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TacticalTargeting.h"
#include "Enemy/Monster/GAS/Attribute/NF_MonsterAttributeSet.h"
#include "Common/GAS/GameplayEffect/NF_CommonDamageEffects.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Project_NF.h"
#include "TimerManager.h"

ANF_OnHitDamageZone::ANF_OnHitDamageZone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ZoneRoot")));
	AreaDamage = CreateDefaultSubobject<UNF_AreaDamageComponent>(TEXT("AreaDamage"));
	Niagara = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Niagara"));
	Niagara->SetupAttachment(GetRootComponent());
	Niagara->SetAutoActivate(false);
	Niagara->SetAutoDestroy(false);
	DamageEffectClass = UNFGE_CommonDamage::StaticClass();
}

void ANF_OnHitDamageZone::InitializeZone(AActor* Avatar, UAbilitySystemComponent* SourceASC, float AbilityLevel)
{
	if (!HasAuthority() || HasActorBegunPlay()) { return; }
	SourceAvatar = Avatar;
	SourceAbilitySystem = SourceASC;
	SourceAbilityLevel = AbilityLevel;
}

void ANF_OnHitDamageZone::BeginPlay()
{
	Super::BeginPlay();
	if (bEnding || IsActorBeingDestroyed()) { return; }
	if (GetNetMode() != NM_DedicatedServer) { Niagara->Activate(true); }
	if (!HasAuthority()) { return; }
	auto* ASC = SourceAbilitySystem.Get();
	if (!IsValid(SourceAvatar) || !ASC || ASC->GetAvatarActor_Direct() != SourceAvatar
		|| !FMath::IsFinite(Radius) || Radius < 1.f || !FMath::IsFinite(Duration) || Duration < .1f
		|| !FMath::IsFinite(DamageInterval) || DamageInterval < .1f || !FMath::IsFinite(DamagePerTick) || DamagePerTick <= 0.f
		|| !FMath::IsFinite(SourceAbilityLevel) || SourceAbilityLevel <= 0.f || !DamageEffectClass
		|| DamageEffectClass->GetDefaultObject<UGameplayEffect>()->DurationPolicy != EGameplayEffectDurationType::Instant)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[OnHitGroundZone] ZoneStartRejected Zone=%s Source=%s ASC=%s Radius=%.2f Duration=%.2f Interval=%.2f Damage=%.2f"),
			*GetName(), *GetNameSafe(SourceAvatar.Get()), *GetNameSafe(ASC), Radius, Duration, DamageInterval, DamagePerTick);
		Destroy();
		return;
	}
	auto Context = ASC->MakeEffectContext();
	Context.AddSourceObject(this);
	DamageSpec = ASC->MakeOutgoingSpec(DamageEffectClass, SourceAbilityLevel, Context);
	if (!DamageSpec.IsValid()) { Destroy(); return; }
	DamageSpec.Data->SetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, DamagePerTick);
	DamageSpec.Data->AddDynamicAssetTag(NFTag_Skill::Damage_GroundZone);
	AreaDamage->SetOcclusionPolicy(bRequireLineOfSight, ECC_Visibility);
	EndTime = GetWorld()->GetTimeSeconds() + Duration;
	SetLifeSpan(Duration);
	if (bEnableDebugLogs)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[OnHitGroundZone] ZoneStarted Zone=%s Location=%s Radius=%.2f Duration=%.2f Interval=%.2f Damage=%.2f"),
			*GetName(), *GetActorLocation().ToString(), Radius, Duration, DamageInterval, DamagePerTick);
	}
	ApplyDamageTick();
}

bool ANF_OnHitDamageZone::IsEnemyTarget(AActor* Target)
{
	if (bEnding || !IsValid(SourceAvatar) || !NFIsTacticalEnemy(SourceAvatar, Target)) { return false; }
	auto* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!ASC) { return false; }
	if (const auto* Player = ASC->GetSet<UNF_PlayerStatusAttribute>()) { return Player->GetHealth() > 0.f; }
	if (const auto* Monster = ASC->GetSet<UNF_MonsterAttributeSet>()) { return Monster->GetHealth() > 0.f; }
	return false;
}

void ANF_OnHitDamageZone::ApplyDamageTick()
{
	if (!HasAuthority() || bEnding || IsActorBeingDestroyed() || !GetWorld()) { return; }
	if (!IsValid(SourceAvatar) || SourceAvatar->IsActorBeingDestroyed() || !SourceAbilitySystem.IsValid()
		|| GetWorld()->GetTimeSeconds() >= EndTime) { Destroy(); return; }
	FNF_AreaDamageTargetFilter Filter;
	Filter.BindDynamic(this, &ThisClass::IsEnemyTarget);
	const int32 Submitted = AreaDamage->SubmitSphereDamage(GetActorLocation(), Radius, DamageSpec, SourceAvatar, Filter);
	if (bEnableDebugLogs)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[OnHitGroundZone] ZoneTick Zone=%s Submitted=%d"), *GetName(), Submitted);
	}
	if (!bEnding && !IsActorBeingDestroyed())
	{
		// 프레임 지연 때 여러 번의 피해가 한꺼번에 적용되지 않게 단발 타이머로 반복한다.
		GetWorld()->GetTimerManager().SetTimer(DamageTimer, this, &ThisClass::ApplyDamageTick, DamageInterval, false);
	}
}

void ANF_OnHitDamageZone::EndPlay(const EEndPlayReason::Type Reason)
{
	bEnding = true;
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(DamageTimer); }
	Niagara->Deactivate();
	Niagara->SetVisibility(false);
	Super::EndPlay(Reason);
}

void ANF_OnHitDamageZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_OnHitDamageZone, SourceAvatar);
}
