#pragma once

#include "AbilitySystemComponent.h"
#include "GameplayEffectExtension.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"

// IncomingDamage is executed before its AttributeSet changes Health/Shield with setters.
// Pair that execution with its completion to retain the original hit context and actual attribute loss.
struct FNF_IncomingDamageObserver
{
	void Bind(UObject* Listener, UAbilitySystemComponent* InASC, TFunction<void(const FOnAttributeChangeData&)> InCallback,
		FGameplayAttribute Attribute = UNF_PlayerStatusAttribute::GetHealthAttribute())
	{
		Unbind();
		if (!IsValid(Listener) || !IsValid(InASC) || !InASC->IsOwnerActorAuthoritative()) { return; }
		ASC = InASC;
		ObservedAttribute = Attribute;
		Callback = MoveTemp(InCallback);
		IncomingHandle = InASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetInComingDamageAttribute())
			.AddWeakLambda(Listener, [this](const FOnAttributeChangeData& Data)
			{
				if (!ASC.IsValid() || !Data.GEModData
					|| Data.GEModData->EvaluatedData.Attribute != UNF_PlayerStatusAttribute::GetInComingDamageAttribute()
					|| !FMath::IsFinite(Data.GEModData->EvaluatedData.Magnitude)
					|| Data.GEModData->EvaluatedData.Magnitude <= 0.f) { return; }
				const auto* Spec = &Data.GEModData->EffectSpec;
				if (!AttributeBefore.Contains(Spec))
				{
					AttributeBefore.Add(Spec, ASC->GetNumericAttribute(ObservedAttribute));
				}
			});
		const auto Complete = [this](UAbilitySystemComponent*, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle)
		{
			float Before;
			if (!AttributeBefore.RemoveAndCopyValue(&Spec, Before) || !ASC.IsValid()) { return; }
			const float After = ASC->GetNumericAttribute(ObservedAttribute);
			if (!FMath::IsFinite(Before) || !FMath::IsFinite(After) || After >= Before) { return; }
			FGameplayModifierEvaluatedData Evaluated(ObservedAttribute, EGameplayModOp::AddBase, After - Before);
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
		AttributeBefore.Reset(); Callback = nullptr;
	}

private:
	TWeakObjectPtr<UAbilitySystemComponent> ASC;
	FGameplayAttribute ObservedAttribute;
	FDelegateHandle IncomingHandle, AppliedHandle, PeriodicHandle;
	TMap<const FGameplayEffectSpec*, float> AttributeBefore;
	TFunction<void(const FOnAttributeChangeData&)> Callback;
};
