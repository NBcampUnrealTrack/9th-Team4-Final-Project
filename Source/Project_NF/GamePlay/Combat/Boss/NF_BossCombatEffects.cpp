#include "GamePlay/Combat/Boss/NF_BossCombatEffects.h"

#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "GamePlay/Combat/Boss/NF_BossAttributeSet.h"

namespace
{
	// 플레이어 AdditionalDamageToBoss 단위: 퍼센트 (60 = +60%)
	constexpr float MaxAdditionalDamageToBossPercent = 60.0f;

	// 공격자(Source) 플레이어의 보스 추가 피해(%) 캡처. Spec 생성 시점 값으로 스냅샷.
	const FGameplayEffectAttributeCaptureDefinition& GetAdditionalDamageToBossCaptureDef()
	{
		static const FGameplayEffectAttributeCaptureDefinition CaptureDef(
			UNF_PlayerStatusAttribute::GetAdditionalDamageToBossAttribute(),
			EGameplayEffectAttributeCaptureSource::Source,
			true);
		return CaptureDef;
	}
}

void UNFExecCalc_BossDamageToPlayer::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const float Damage = FMath::Max(ExecutionParams.GetOwningSpec().GetSetByCallerMagnitude(
		NFTag_BossCombat::Data_Damage, false, 0.0f), 0.0f);
	if (Damage > 0.0f)
	{
		const UAbilitySystemComponent* SourceASC = ExecutionParams.GetSourceAbilitySystemComponent();
		const UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
		const AActor* SourceActor = SourceASC ? SourceASC->GetAvatarActor() : nullptr;
		const AActor* TargetActor = TargetASC ? TargetASC->GetAvatarActor() : nullptr;

#if WITH_EDITOR
		if (GEngine)
		{
			const FString DamageMessage = FString::Printf(TEXT("Boss Damage | %s -> %s | %.2f"),
				*GetNameSafe(SourceActor), *GetNameSafe(TargetActor), Damage);
			const int32 MessageKey = TargetActor ? static_cast<int32>(TargetActor->GetUniqueID()) : INDEX_NONE;
			GEngine->AddOnScreenDebugMessage(MessageKey, 2.0f, FColor::Red, DamageMessage);
		}
#endif

		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
			UNF_PlayerStatusAttribute::GetHealthAttribute(), EGameplayModOp::Additive, -Damage));
	}
}

UNFExecCalc_PlayerDamageToBoss::UNFExecCalc_PlayerDamageToBoss()
{
	RelevantAttributesToCapture.Add(GetAdditionalDamageToBossCaptureDef());
}

void UNFExecCalc_PlayerDamageToBoss::Execute_Implementation(
	const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	// 보스 대상에만 적용 (프로젝트 기존 판별 방식: AttributeSet 보유 여부)
	const UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
	if (!TargetASC || !TargetASC->GetSet<UNF_BossAttributeSet>())
	{
		return;
	}

	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();
	const float BaseDamage = Spec.GetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, false, 0.0f);
	if (!FMath::IsFinite(BaseDamage) || BaseDamage <= 0.0f)
	{
		return;
	}

	FAggregatorEvaluateParameters EvaluateParams;
	EvaluateParams.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	EvaluateParams.TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	// 공격자에 PlayerStatusAttribute가 없으면(몬스터 등) 캡처 실패 → 추가 피해 0%
	float AdditionalDamagePercent = 0.0f;
	if (!ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(
		GetAdditionalDamageToBossCaptureDef(), EvaluateParams, AdditionalDamagePercent)
		|| !FMath::IsFinite(AdditionalDamagePercent))
	{
		AdditionalDamagePercent = 0.0f;
	}
	AdditionalDamagePercent = FMath::Clamp(AdditionalDamagePercent, 0.0f, MaxAdditionalDamageToBossPercent);

	const float FinalDamage = BaseDamage * (1.0f + AdditionalDamagePercent / 100.0f);

	// Positive damage into the boss meta attribute; UNF_BossAttributeSet subtracts it from Health.
	OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(
		UNF_BossAttributeSet::GetIncomingDamageAttribute(), EGameplayModOp::Additive, FinalDamage));
}

UNFGE_BossDamageToPlayer::UNFGE_BossDamageToPlayer()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Executions.AddDefaulted_GetRef().CalculationClass = UNFExecCalc_BossDamageToPlayer::StaticClass();
}

UNFGE_PlayerDamageToBoss::UNFGE_PlayerDamageToBoss()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;
	Executions.AddDefaulted_GetRef().CalculationClass = UNFExecCalc_PlayerDamageToBoss::StaticClass();
}

UNFGE_BossStun::UNFGE_BossStun()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FScalableFloat(1.0f);
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	InheritableOwnedTagsContainer.AddTag(NFTag_BossCombat::State_Stunned);
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
}

UNFGE_BossAirborne::UNFGE_BossAirborne()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FScalableFloat(2.0f);
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	InheritableOwnedTagsContainer.AddTag(NFTag_BossCombat::State_Airborne);
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
}
