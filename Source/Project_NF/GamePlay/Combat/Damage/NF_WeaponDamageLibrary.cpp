#include "GamePlay/Combat/Damage/NF_WeaponDamageLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GAS/Attributes/NF_OffenseAttributeSet.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_ReservePower.h"

bool UNF_WeaponDamageLibrary::EnsureOffenseAttributes(UAbilitySystemComponent* ASC)
{
	if (!IsValid(ASC) || !ASC->IsOwnerActorAuthoritative()) { return false; }
	if (!ASC->GetSet<UNF_OffenseAttributeSet>())
	{
		AActor* Owner = ASC->GetOwner();
		if (!IsValid(Owner)) { return false; }
		ASC->AddAttributeSetSubobject(NewObject<UNF_OffenseAttributeSet>(Owner));
	}
	return ASC->GetSet<UNF_OffenseAttributeSet>() != nullptr;
}

float UNF_WeaponDamageLibrary::EvaluateDamage(float BaseDamage, double Bonus, double Multiplier, bool bLastRound)
{
	const double Base = FMath::IsFinite(BaseDamage) ? FMath::Max(0.0, static_cast<double>(BaseDamage)) : 0.0;
	Bonus = FMath::IsFinite(Bonus) ? FMath::Max(0.0, Bonus) : 0.0;
	Multiplier = FMath::IsFinite(Multiplier) ? FMath::Max(1.0, Multiplier) : 1.0;
	return static_cast<float>(FMath::Clamp((Base + Bonus) * (bLastRound ? Multiplier : 1.0), 0.0, static_cast<double>(MAX_flt)));
}

float UNF_WeaponDamageLibrary::CalculateShotDamage(AActor* Shooter, float BaseDamage, bool bLastRound)
{
	TArray<UAbilitySystemComponent*> Candidates;
	const auto Collect = [&Candidates](AActor* Actor)
	{
		if (!IsValid(Actor)) { return; }
		if (auto* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor)) { Candidates.AddUnique(ASC); }
		TArray<UAbilitySystemComponent*> Components; Actor->GetComponents(Components);
		for (auto* ASC : Components) { Candidates.AddUnique(ASC); }
	};
	Collect(Shooter);
	if (APawn* Pawn = Cast<APawn>(Shooter)) { Collect(Pawn->GetPlayerState()); }
	double Bonus = 0.0, Multiplier = 1.0, ReserveBonusPercent = 0.0;
	for (UAbilitySystemComponent* ASC : Candidates)
	{
		// The temporary skill test ASC can coexist with the production PlayerState ASC.
		// Count each ASC only once, and never take bonuses from a previous pawn/avatar.
		if (!IsValid(ASC) || ASC->GetAvatarActor_Direct() != Shooter) { continue; }
		if (const auto* Stats = ASC->GetSet<UNF_OffenseAttributeSet>())
		{
			Bonus += Stats->GetAttackDamageBonus();
			Multiplier *= Stats->GetLastRoundDamageMultiplier();
		}
		// ReservePower는 GE 속성 대신 발사 시점의 확정 빌드를 조회하는 장착형 패시브다.
		FScopedAbilityListLock AbilityLock(*ASC);
		for (const auto& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.PendingRemove || Spec.RemoveAfterActivation) { continue; }
			const auto* Reserve = Cast<UNFGA_ReservePower>(Spec.GetPrimaryInstance());
			if (!Reserve) { continue; }
			const float Percent = Reserve->GetDamageBonusPercent();
			if (FMath::IsFinite(Percent) && Percent > 0.f) { ReserveBonusPercent += Percent; }
		}
	}
	const double Damage = static_cast<double>(EvaluateDamage(BaseDamage, Bonus, Multiplier, bLastRound))
		* (1.0 + ReserveBonusPercent / 100.0);
	return static_cast<float>(FMath::Clamp(Damage, 0.0, static_cast<double>(MAX_flt)));
}
