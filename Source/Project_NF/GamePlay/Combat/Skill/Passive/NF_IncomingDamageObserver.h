#pragma once

#include "AbilitySystemComponent.h"
#include "GameplayEffectExtension.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"

// IncomingDamage is executed before its AttributeSet changes Health with a setter.
// Pair that execution with its completion to retain the original hit context and actual HP loss.
struct FNF_IncomingDamageObserver
{
	void Bind(UObject* Listener, UAbilitySystemComponent* InASC, TFunction<void(const FOnAttributeChangeData&)> InCallback)
	{
		Unbind();
		if (!IsValid(Listener) || !IsValid(InASC) || !InASC->IsOwnerActorAuthoritative()) { return; }
		ASC = InASC;
		Callback = MoveTemp(InCallback);
		IncomingHandle = InASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetInComingDamageAttribute())
			.AddWeakLambda(Listener, [this](const FOnAttributeChangeData& Data)
			{
				if (!ASC.IsValid() || !Data.GEModData
					|| Data.GEModData->EvaluatedData.Attribute != UNF_PlayerStatusAttribute::GetInComingDamageAttribute()
					|| !FMath::IsFinite(Data.GEModData->EvaluatedData.Magnitude)
					|| Data.GEModData->EvaluatedData.Magnitude <= 0.f) { return; }
				const auto* Spec = &Data.GEModData->EffectSpec;
				if (!HealthBefore.Contains(Spec))
				{
					HealthBefore.Add(Spec, ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetHealthAttribute()));
				}
			});
		const auto Complete = [this](UAbilitySystemComponent*, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle)
		{
			float Before;
			if (!HealthBefore.RemoveAndCopyValue(&Spec, Before) || !ASC.IsValid()) { return; }
			const float After = ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetHealthAttribute());
			if (!FMath::IsFinite(Before) || !FMath::IsFinite(After) || After >= Before) { return; }
			FGameplayModifierEvaluatedData Evaluated(UNF_PlayerStatusAttribute::GetHealthAttribute(), EGameplayModOp::AddBase, After - Before);
			FGameplayEffectModCallbackData Context(Spec, Evaluated, *ASC.Get());
			FOnAttributeChangeData Change;
			Change.Attribute = Evaluated.Attribute;
			Change.OldValue = Before;
			Change.NewValue = After;
			Change.GEModData = &Context;
			// Callbacks may remove the passive and unbind this observer.
			auto Notify = Callback;
			if (Notify) { Notify(Change); }
		};
		AppliedHandle = InASC->OnGameplayEffectAppliedDelegateToSelf.AddWeakLambda(Listener, Complete);
		PeriodicHandle = InASC->OnPeriodicGameplayEffectExecuteDelegateOnSelf.AddWeakLambda(Listener, Complete);
	}

	void Unbind()
	{
		if (ASC.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetInComingDamageAttribute()).Remove(IncomingHandle);
			ASC->OnGameplayEffectAppliedDelegateToSelf.Remove(AppliedHandle);
			ASC->OnPeriodicGameplayEffectExecuteDelegateOnSelf.Remove(PeriodicHandle);
		}
		ASC.Reset();
		IncomingHandle.Reset(); AppliedHandle.Reset(); PeriodicHandle.Reset();
		HealthBefore.Reset(); Callback = nullptr;
	}

private:
	TWeakObjectPtr<UAbilitySystemComponent> ASC;
	FDelegateHandle IncomingHandle, AppliedHandle, PeriodicHandle;
	TMap<const FGameplayEffectSpec*, float> HealthBefore;
	TFunction<void(const FOnAttributeChangeData&)> Callback;
};
