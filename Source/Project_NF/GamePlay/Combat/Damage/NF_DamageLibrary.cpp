#include "GamePlay/Combat/Damage/NF_DamageLibrary.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "GamePlay/Combat/Components/NF_ApplyEffectComponent.h"
#include "GAS/Attributes/NF_MonsterAttributeSet.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"

namespace
{
	struct FDamageVitals
	{
		float Health = 0.f;
		float Shield = 0.f;
	};

	FDamageVitals ReadDamageVitals(const UAbilitySystemComponent* ASC)
	{
		FDamageVitals Result;
		if (const auto* Player = ASC->GetSet<UNF_PlayerStatusAttribute>())
		{
			Result.Health = Player->GetHealth();
			Result.Shield = Player->GetShield();
		}
		else if (const auto* Monster = ASC->GetSet<UNF_MonsterAttributeSet>()) { Result.Health = Monster->GetHealth(); }
		Result.Health = FMath::IsFinite(Result.Health) ? FMath::Max(0.f, Result.Health) : 0.f;
		Result.Shield = FMath::IsFinite(Result.Shield) ? FMath::Max(0.f, Result.Shield) : 0.f;
		return Result;
	}

	struct FDamageApplication
	{
		UAbilitySystemComponent* TargetASC = nullptr;
		FDamageVitals NestedLoss;
	};
	// GE 콜백에서 추가 피해가 발생해도 같은 피해를 두 번 흡혈하지 않는다. 게임 스레드 전용.
	TArray<FDamageApplication*> DamageApplications;
}

FNF_OnDamageResolved& UNF_DamageLibrary::OnDamageResolved()
{
	static FNF_OnDamageResolved Delegate;
	return Delegate;
}

FActiveGameplayEffectHandle UNF_DamageLibrary::ApplyEffectAndReportDamage(UAbilitySystemComponent* TargetASC, const FGameplayEffectSpec& Spec)
{
	if (!IsValid(TargetASC)) { return {}; }
	if (!OnDamageResolved().IsBound() || !TargetASC->IsOwnerActorAuthoritative() || !Spec.Def
		|| Spec.Def->DurationPolicy != EGameplayEffectDurationType::Instant || Spec.GetPeriod() > 0.f)
	{
		return TargetASC->ApplyGameplayEffectSpecToSelf(Spec);
	}
	const TWeakObjectPtr<UAbilitySystemComponent> TargetGuard = TargetASC;
	const TWeakObjectPtr<AActor> Target = TargetASC->GetAvatarActor_Direct();
	auto* SourceASC = Spec.GetContext().GetOriginalInstigatorAbilitySystemComponent();
	const TWeakObjectPtr<AActor> Source = SourceASC ? SourceASC->GetAvatarActor_Direct() : nullptr;
	const auto Before = ReadDamageVitals(TargetASC);
	FDamageApplication Application;
	Application.TargetASC = TargetASC;
	DamageApplications.Add(&Application);
	const auto Handle = TargetASC->ApplyGameplayEffectSpecToSelf(Spec);
	DamageApplications.Pop(EAllowShrinking::No);
	if (!TargetGuard.IsValid()) { return Handle; }
	const auto After = ReadDamageVitals(TargetASC);
	const float HealthLoss = FMath::Max(0.f, Before.Health - After.Health);
	const float ShieldLoss = FMath::Max(0.f, Before.Shield - After.Shield);
	for (int32 Index = DamageApplications.Num() - 1; Index >= 0; --Index)
	{
		if (DamageApplications[Index]->TargetASC == TargetASC)
		{
			DamageApplications[Index]->NestedLoss.Health += HealthLoss;
			DamageApplications[Index]->NestedLoss.Shield += ShieldLoss;
			break;
		}
	}
	const float ActualHealthLoss = FMath::Max(0.f, HealthLoss - Application.NestedLoss.Health);
	const float ActualShieldLoss = FMath::Max(0.f, ShieldLoss - Application.NestedLoss.Shield);
	if (Source.IsValid() && Target.IsValid() && (ActualHealthLoss > 0.f || ActualShieldLoss > 0.f))
	{
		OnDamageResolved().Broadcast(Source.Get(), Target.Get(), ActualHealthLoss, ActualShieldLoss, Spec);
	}
	return Handle;
}

bool UNF_DamageLibrary::SubmitDamageSpec(AActor* AuthorityActor, AActor* Target,
	const FGameplayEffectSpecHandle& DamageSpec, FVector DamageOrigin, const FHitResult& TargetHit)
{
	return UNF_ApplyEffectComponent::SubmitSpec(AuthorityActor, Target, DamageSpec, DamageOrigin, TargetHit);
}
