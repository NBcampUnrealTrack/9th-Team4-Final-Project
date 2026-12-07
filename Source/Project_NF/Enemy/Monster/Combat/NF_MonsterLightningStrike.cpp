#include "NF_MonsterLightningStrike.h"
#include "Enemy/Monster/AI/NF_MonsterAIController.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Enemy/Monster/GAS/Attribute/NF_MonsterAttributeSet.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "Common/GAS/Tags/NFTag_Monster.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Net/UnrealNetwork.h"

ANF_MonsterLightningStrike::ANF_MonsterLightningStrike()
{
	bReplicates = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("StrikeRoot")));
}

void ANF_MonsterLightningStrike::InitializeStrike(float InDelay, float InRadius,
	float InMultiplier, TSubclassOf<UGameplayEffect> InDamageEffect,
	const TSharedRef<FDamageTargets>& InDamagedTargets)
{
	StrikeDelay = InDelay;
	DamageRadius = InRadius;
	DamageMultiplier = InMultiplier;
	DamageEffect = InDamageEffect;
	DamagedTargets = InDamagedTargets;
}

void ANF_MonsterLightningStrike::BeginPlay()
{
	Super::BeginPlay();
	if (bStruck)
	{
		OnRep_Struck();
	}
	else if (GetNetMode() != NM_DedicatedServer && WarningVfx)
	{
		WarningComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			this, WarningVfx, GetActorLocation(), FRotator::ZeroRotator, VfxScale);
	}
	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(StrikeTimer, this,
			&ThisClass::Strike, FMath::Max(StrikeDelay, 0.05f), false);
	}
}

void ANF_MonsterLightningStrike::Strike()
{
	if (!HasAuthority() || bStruck) { return; }

	const ANF_Monster* Monster = Cast<ANF_Monster>(GetOwner());
	UAbilitySystemComponent* SourceASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	if (!IsValid(Monster) || Monster->IsDead() || !IsValid(SourceASC) || !DamageEffect || !DamagedTargets
		|| SourceASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Stunned)
		|| SourceASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_HitReact))
	{
		Destroy();
		return;
	}
	bStruck = true;
	OnRep_Struck();
	ForceNetUpdate();
	const UNF_MonsterAttributeSet* Attributes = SourceASC->GetSet<UNF_MonsterAttributeSet>();
	if (!Attributes) { Destroy(); return; }
	const float Damage = FMath::Max(Attributes->GetAttackPower(), 0.0f) * DamageMultiplier;
	FCollisionObjectQueryParams Objects(ECC_Pawn);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MonsterLightning), false, Monster);
	TArray<FOverlapResult> Hits;
	GetWorld()->OverlapMultiByObjectType(Hits, GetActorLocation(), FQuat::Identity, Objects,
		FCollisionShape::MakeSphere(DamageRadius), Query);
	for (const FOverlapResult& Hit : Hits)
	{
		AActor* TargetActor = Hit.GetActor();
		if (!ANF_MonsterAIController::IsValidPlayerTarget(TargetActor)) { continue; }
		UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(TargetActor);
		if (!IsValid(TargetASC)) { continue; }
		const TWeakObjectPtr<UAbilitySystemComponent> TargetKey(TargetASC);
		if (DamagedTargets->Contains(TargetKey)) { continue; }
		FGameplayEffectContextHandle Context = SourceASC->MakeEffectContext();
		Context.AddSourceObject(this);
		Context.AddOrigin(GetActorLocation());
		FGameplayEffectSpecHandle Spec = SourceASC->MakeOutgoingSpec(DamageEffect, 1.0f, Context);
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, Damage);
			DamagedTargets->Add(TargetKey);
			SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC);
		}
	}
	SetLifeSpan(2.0f);
}

void ANF_MonsterLightningStrike::OnRep_Struck()
{
	if (!bStruck || bStrikeVisualPlayed) { return; }
	bStrikeVisualPlayed = true;
	if (IsValid(WarningComponent)) { WarningComponent->DestroyComponent(); }
	if (GetNetMode() != NM_DedicatedServer && StrikeVfx)
	{
		StrikeComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, StrikeVfx,
			GetActorLocation(), FRotator::ZeroRotator, VfxScale);
		if (IsValid(StrikeComponent))
		{
			GetWorldTimerManager().SetTimer(StrikeVfxTimer, this, &ThisClass::ClearStrikeVfx, 1.0f, false);
		}
	}
}

void ANF_MonsterLightningStrike::ClearStrikeVfx()
{
	if (IsValid(StrikeComponent))
	{
		StrikeComponent->DestroyComponent();
	}
	StrikeComponent = nullptr;
}

void ANF_MonsterLightningStrike::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_MonsterLightningStrike, bStruck);
}

void ANF_MonsterLightningStrike::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(StrikeTimer);
	GetWorldTimerManager().ClearTimer(StrikeVfxTimer);
	ClearStrikeVfx();
	if (IsValid(WarningComponent)) { WarningComponent->DestroyComponent(); }
	Super::EndPlay(EndPlayReason);
}
