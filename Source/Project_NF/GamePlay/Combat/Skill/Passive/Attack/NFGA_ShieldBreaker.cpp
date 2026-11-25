#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_ShieldBreaker.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

UNFGA_ShieldBreaker::UNFGA_ShieldBreaker()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Passive;
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Attack;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutablePassiveDefaults().bActivatePassiveOnGrant = false;
}

float UNFGA_ShieldBreaker::GetShieldDamageBonusPercent() const
{
	return GetSkillType() == ENF_SkillType::Passive && FMath::IsFinite(ShieldDamageBonusPercent)
		? FMath::Max(0.f, ShieldDamageBonusPercent) : 0.f;
}

float UNFGA_ShieldBreaker::GetDamageMultiplier(UAbilitySystemComponent* SourceASC)
{
	AActor* Avatar = IsValid(SourceASC) ? SourceASC->GetAvatarActor_Direct() : nullptr;
	if (!IsValid(Avatar)) { return 1.f; }

	TArray<UAbilitySystemComponent*> Candidates;
	Candidates.Add(SourceASC);
	const auto Collect = [&Candidates](AActor* Actor)
	{
		if (!IsValid(Actor)) { return; }
		if (auto* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Actor))
		{
			Candidates.AddUnique(ASC);
		}
		TArray<UAbilitySystemComponent*> Components;
		Actor->GetComponents(Components);
		for (auto* ASC : Components) { Candidates.AddUnique(ASC); }
	};
	Collect(Avatar);
	if (const auto* Pawn = Cast<APawn>(Avatar)) { Collect(Pawn->GetPlayerState()); }

	double BonusPercent = 0.0;
	for (auto* ASC : Candidates)
	{
		if (!IsValid(ASC) || ASC->GetAvatarActor_Direct() != Avatar) { continue; }
		FScopedAbilityListLock AbilityLock(*ASC);
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.PendingRemove || Spec.RemoveAfterActivation) { continue; }
			if (const auto* Passive = Cast<UNFGA_ShieldBreaker>(Spec.GetPrimaryInstance()))
			{
				BonusPercent += Passive->GetShieldDamageBonusPercent();
			}
		}
	}

	return static_cast<float>(FMath::Min(1.0 + BonusPercent / 100.0, static_cast<double>(MAX_flt)));
}

FNF_ShieldBreakerDamageSplit UNFGA_ShieldBreaker::SplitDamage(float Damage, float Shield, float ShieldMultiplier)
{
	FNF_ShieldBreakerDamageSplit Result;
	if (!FMath::IsFinite(Damage) || Damage <= 0.f) { return Result; }
	const double AvailableShield = FMath::IsFinite(Shield) ? FMath::Max(0.0, static_cast<double>(Shield)) : 0.0;
	const double Multiplier = FMath::IsFinite(ShieldMultiplier) ? FMath::Max(1.0, static_cast<double>(ShieldMultiplier)) : 1.0;

	// 쉴드를 깨는 데 사용한 원래 피해를 빼고, 나머지만 기존 체력 피해로 넘긴다.
	const double SpentDamage = FMath::Min(static_cast<double>(Damage), AvailableShield / Multiplier);
	Result.ShieldDamage = static_cast<float>(FMath::Min(AvailableShield, static_cast<double>(Damage) * Multiplier));
	Result.HealthDamage = static_cast<float>(FMath::Max(0.0, static_cast<double>(Damage) - SpentDamage));
	return Result;
}

