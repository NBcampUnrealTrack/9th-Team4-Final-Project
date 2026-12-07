#include "NFGE_Bleed.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Pawn.h"
#include "Player/State/NF_PlayerState.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "GameplayEffectComponents/TargetTagRequirementsGameplayEffectComponent.h"

UNFGE_Bleed::UNFGE_Bleed()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FScalableFloat(5.f);
	Period = FScalableFloat(1.f);
	bExecutePeriodicEffectOnApplication = false;

	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	StackingType = EGameplayEffectStackingType::AggregateBySource;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	StackLimitCount = 100; // GA의 MaxStacks로 실제 상한을 제한한다.
	StackDurationRefreshPolicy = EGameplayEffectStackingDurationPolicy::RefreshOnSuccessfulApplication;
	StackPeriodResetPolicy = EGameplayEffectStackingPeriodPolicy::NeverReset;
	StackExpirationPolicy = EGameplayEffectStackingExpirationPolicy::ClearEntireStack;
	Executions.AddDefaulted_GetRef().CalculationClass = UNFExecCalc_BleedDamage::StaticClass();

	auto* Tags = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("BleedTags"));
	GEComponents.Add(Tags);
	FInheritedTagContainer Changes;
	Changes.AddTag(NFTag_Skill::State_Debuff_Bleed);
	Tags->SetAndApplyTargetTagChanges(Changes);

	auto* Requirements = CreateDefaultSubobject<UTargetTagRequirementsGameplayEffectComponent>(TEXT("BleedRequirements"));
	GEComponents.Add(Requirements);
	FGameplayTagContainer DeathTags;
	DeathTags.AddTag(NFTag_Player::Player_State_Death);
	DeathTags.AddTag(NFTag_LifeState::State_Life_Dead);
	Requirements->RemovalTagRequirements.TagQuery = FGameplayTagQuery::MakeQuery_MatchAnyTags(DeathTags);
	Requirements->ApplicationTagRequirements.IgnoreTags.AddTag(NFTag_Player::Player_State_Invincible);
}

void UNFExecCalc_BleedDamage::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& Parameters,
	FGameplayEffectCustomExecutionOutput& Output) const
{
	// 아래에서 스택을 직접 곱하므로 GAS가 다시 곱하지 않도록 한다.
	Output.MarkStackCountHandledManually();
	const auto& Spec = Parameters.GetOwningSpec();
	auto* TargetASC = Parameters.GetTargetAbilitySystemComponent();
	auto* SourceASC = Spec.GetContext().GetOriginalInstigatorAbilitySystemComponent();
	const auto* TargetPawn = TargetASC ? Cast<APawn>(TargetASC->GetAvatarActor_Direct()) : nullptr;
	const auto* SourcePawn = SourceASC ? Cast<APawn>(SourceASC->GetAvatarActor_Direct()) : nullptr;
	const auto* TargetState = TargetPawn ? TargetPawn->GetPlayerState<ANF_PlayerState>() : nullptr;
	const auto* SourceState = SourcePawn ? SourcePawn->GetPlayerState<ANF_PlayerState>() : nullptr;
	const auto* Stats = TargetASC ? TargetASC->GetSet<UNF_PlayerStatusAttribute>() : nullptr;
	if (!TargetState || !SourceState || SourcePawn == TargetPawn || !Stats || Stats->GetHealth() <= 0.f
		|| TargetState->GetNFTeamID() < 1 || SourceState->GetNFTeamID() < 1
		|| TargetState->GetNFTeamID() == SourceState->GetNFTeamID()
		|| TargetASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Invincible)
		|| TargetASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
		|| TargetASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead)) { return; }

	const float PerStack = Spec.GetSetByCallerMagnitude(NFTag_Skill::Data_Bleed_DamagePerStack, false, 0.f);
	if (!FMath::IsFinite(PerStack) || PerStack <= 0.f) { return; }
	const float Damage = static_cast<float>(FMath::Min(static_cast<double>(PerStack) * Spec.GetStackCount(), static_cast<double>(MAX_flt)));
	// 기존 IncomingDamage 경로가 쉴드·방어력·피격/사망 처리를 맡는다.
	Output.AddOutputModifier(FGameplayModifierEvaluatedData(UNF_PlayerStatusAttribute::GetInComingDamageAttribute(),
		EGameplayModOp::AddBase, Damage));
}
