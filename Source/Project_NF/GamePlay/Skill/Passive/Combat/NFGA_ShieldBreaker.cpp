#include "NFGA_ShieldBreaker.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Common/GAS/GEManager/Data/NF_SkillGEDataAsset.h"
#include "Common/GAS/GameplayEffect/NFGE_ShieldBreakerBonusDamage.h"
#include "Common/GAS/GameplayEffect/NFGE_ShieldBreakerDamage.h"
#include "Common/GAS/GameplayEffect/NFGE_TacticalSkills.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TacticalTargeting.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Project_NF.h"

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

void UNFGA_ShieldBreaker::ApplyRegisteredBonus(UAbilitySystemComponent* SourceASC, UAbilitySystemComponent* TargetASC,
	const FGameplayEffectSpec& OriginalSpec, float ActualShieldDamage, float ShieldMultiplier)
{
	if (!IsValid(SourceASC) || !IsValid(TargetASC) || !TargetASC->IsOwnerActorAuthoritative()
		|| !FMath::IsFinite(ActualShieldDamage) || ActualShieldDamage <= 0.f
		|| !FMath::IsFinite(ShieldMultiplier) || ShieldMultiplier <= 1.f || !OriginalSpec.Def
		|| OriginalSpec.Def->IsA<UNFGE_ShieldBreakerDamage>()) { return; } // 구형 전용 피해 GE와 중복 적용하지 않는다.
	FGameplayTagContainer Tags;
	OriginalSpec.GetAllAssetTags(Tags);
	if (Tags.HasTag(NFTag_Skill::Damage_ShieldBreakerBonus)) { return; }
	const auto* Stats = TargetASC->GetSet<UNF_PlayerStatusAttribute>();
	if (!Stats || !FMath::IsFinite(Stats->GetShield()) || Stats->GetShield() <= 0.f || Stats->GetHealth() <= 0.f) { return; }
	if (!NFIsTacticalEnemy(SourceASC->GetAvatarActor_Direct(), TargetASC->GetAvatarActor_Direct())
		|| TargetASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Invincible)
		|| TargetASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead)
		|| NFGetSkillDamageMultiplier(TargetASC) <= 0.f) { return; }
	const auto* Settings = UNF_GEManagerSubsystem::FindData<UNF_SkillGEDataAsset>(SourceASC);
	const auto EffectClass = Settings ? Settings->ShieldBreakerDamageEffectClass : TSubclassOf<UNFGE_ShieldBreakerBonusDamage>();
	if (!EffectClass)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ShieldBreaker] DA_NF_SkillGE.ShieldBreakerDamageEffectClass is not configured."));
		return;
	}
	const auto* Effect = EffectClass->GetDefaultObject<UGameplayEffect>();
	const auto Shield = UNF_PlayerStatusAttribute::GetShieldAttribute();
	// 등록 GE가 HP/다른 스탯을 변경하거나 피해 계산을 한 번 더 실행하지 못하게 검증한다.
	if (Effect->DurationPolicy != EGameplayEffectDurationType::Instant || !Effect->Executions.IsEmpty()
		|| Effect->Modifiers.Num() != 1 || Effect->Modifiers[0].Attribute != Shield
		|| Effect->Modifiers[0].ModifierOp != EGameplayModOp::Additive)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ShieldBreaker] Invalid bonus GE %s: use an Instant Shield-only GE derived from NFGE_ShieldBreakerBonusDamage."), *GetNameSafe(EffectClass.Get()));
		return;
	}
	const float Amount = static_cast<float>(FMath::Min(static_cast<double>(Stats->GetShield()),
		static_cast<double>(ActualShieldDamage) * (static_cast<double>(ShieldMultiplier) - 1.0)));
	if (Amount <= 0.f) { return; }
	auto Bonus = SourceASC->MakeOutgoingSpec(EffectClass, OriginalSpec.GetLevel(), OriginalSpec.GetContext().Duplicate());
	if (!Bonus.IsValid()) { return; }
	for (const auto& Tag : Tags) { Bonus.Data->AddDynamicAssetTag(Tag); }
	Bonus.Data->AddDynamicAssetTag(NFTag_Skill::Damage_ShieldBreakerBonus);
	Bonus.Data->SetSetByCallerMagnitude(NFTag_Skill::Data_ShieldBreaker_BonusDamage, -Amount);
	// ShieldBurst도 피격으로 인한 실드 파괴임을 인식할 수 있게 피해 식별값을 전달한다.
	Bonus.Data->SetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, Amount);
	TargetASC->ApplyGameplayEffectSpecToSelf(*Bonus.Data.Get());
}

