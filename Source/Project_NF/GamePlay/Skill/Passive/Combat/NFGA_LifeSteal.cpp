#include "NFGA_LifeSteal.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Pawn.h"
#include "Common/Data/HelperFunction/NF_DamageLibrary.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TacticalTargeting.h"
#include "Common/GAS/GameplayEffect/NFGE_LifeStealHeal.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Player/State/NF_PlayerState.h"
#include "Project_NF.h"

UNFGA_LifeSteal::UNFGA_LifeSteal()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Passive;
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Attack;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutablePassiveDefaults().bActivatePassiveOnGrant = false;
	GetMutablePassiveDefaults().ActivationCueTag = NFTag_Skill::GameplayCue_Skill_LifeSteal_Activate;
}

void UNFGA_LifeSteal::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);
	BindDamage();
}

void UNFGA_LifeSteal::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);
	BindDamage();
}

void UNFGA_LifeSteal::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	UnbindDamage();
	LogLifeSteal(TEXT("Removed"), TEXT("Stopped observing damage"));
	Super::OnRemoveAbility(ActorInfo, Spec);
}

void UNFGA_LifeSteal::LogLifeSteal(const TCHAR* Stage, const FString& Details) const
{
	if (bEnableDebugLogs)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[LifeSteal] %s GA=%s Avatar=%s %s"),
			Stage, *GetName(), *GetNameSafe(GetAvatarActorFromActorInfo()), *Details);
	}
}

void UNFGA_LifeSteal::UnbindDamage()
{
	UNF_DamageLibrary::OnDamageResolved().Remove(DamageResolvedHandle);
	DamageResolvedHandle.Reset();
}

void UNFGA_LifeSteal::BindDamage()
{
	UnbindDamage();
	const auto* Info = GetCurrentActorInfo();
	auto* ASC = GetAbilitySystemComponentFromActorInfo();
	const auto* Spec = ASC ? ASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (!Info || !Info->IsNetAuthority() || !Spec || Spec->GetPrimaryInstance() != this
		|| !GetPassiveData() || GetSkillType() != ENF_SkillType::Passive) { return; }
	DamageResolvedHandle = UNF_DamageLibrary::OnDamageResolved().AddUObject(this, &ThisClass::HandleDamageResolved);
	LogLifeSteal(TEXT("Bound"), FString::Printf(TEXT("Percent=%.2f HealthASC=%s"), LifeStealPercent, *GetNameSafe(ResolveHealthASC())));
}

UAbilitySystemComponent* UNFGA_LifeSteal::ResolveHealthASC() const
{
	auto* Avatar = GetAvatarActorFromActorInfo();
	auto* OwnASC = GetAbilitySystemComponentFromActorInfo();
	auto* AvatarASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar);
	UAbilitySystemComponent* StateASC = nullptr;
	if (const auto* Pawn = Cast<APawn>(Avatar))
	{
		if (const auto* State = Pawn->GetPlayerState<ANF_PlayerState>()) { StateASC = State->GetAbilitySystemComponent(); }
	}
	// 테스트 ASC와 실제 플레이어 ASC가 달라도 회복은 실제 체력에 적용한다.
	for (auto* ASC : {StateASC, AvatarASC, OwnASC})
	{
		if (IsValid(ASC) && ASC->GetAvatarActor_Direct() == Avatar && ASC->GetSet<UNF_PlayerStatusAttribute>()) { return ASC; }
	}
	return nullptr;
}

void UNFGA_LifeSteal::HandleDamageResolved(AActor* Source, AActor* Target, float HealthDamage, float ShieldDamage,
	const FGameplayEffectSpec& DamageSpec)
{
	auto* Avatar = GetAvatarActorFromActorInfo();
	if (Source != Avatar || bHealing) { return; }
	const auto* Info = GetCurrentActorInfo();
	auto* OwnASC = GetAbilitySystemComponentFromActorInfo();
	const auto* AbilitySpec = OwnASC ? OwnASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (!Info || !Info->IsNetAuthority() || !AbilitySpec || AbilitySpec->GetPrimaryInstance() != this
		|| !IsValid(Avatar) || Avatar->IsActorBeingDestroyed() || !IsValid(Target) || !NFIsTacticalEnemy(Avatar, Target)
		|| !DamageSpec.Def || DamageSpec.Def->DurationPolicy != EGameplayEffectDurationType::Instant || DamageSpec.GetPeriod() > 0.f
		|| !FMath::IsFinite(HealthDamage) || !FMath::IsFinite(ShieldDamage)
		|| !FMath::IsFinite(LifeStealPercent) || LifeStealPercent <= 0.f) { return; }
	FGameplayTagContainer Tags;
	DamageSpec.GetAllAssetTags(Tags);
	if (Tags.HasTag(NFTag_Skill::Damage_Reflected) || Tags.HasTag(NFTag_Skill::Damage_Bleed)) { return; }
	auto* HealthASC = ResolveHealthASC();
	const auto* Stats = HealthASC ? HealthASC->GetSet<UNF_PlayerStatusAttribute>() : nullptr;
	if (!Stats || Stats->GetHealth() <= 0.f
		|| HealthASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
		|| HealthASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead)
		|| HealthASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed))
	{
		LogLifeSteal(TEXT("HealRejected"), TEXT("Reason=MissingHealthASCOrNotAlive"));
		return;
	}
	const float ActualDamage = FMath::Max(HealthDamage, 0.f) + FMath::Max(ShieldDamage, 0.f);
	const float RequestedHeal = ActualDamage * FMath::Clamp(LifeStealPercent, 0.f, 100.f) / 100.f;
	const float Amount = FMath::Min(RequestedHeal, FMath::Max(0.f, Stats->GetMaxHealth() - Stats->GetHealth()));
	if (!FMath::IsFinite(Amount) || Amount <= 0.f) { return; }
	TGuardValue<bool> HealingGuard(bHealing, true);
	const float Before = Stats->GetHealth();
	const TWeakObjectPtr<UAbilitySystemComponent> HealthGuard = HealthASC;
	const TWeakObjectPtr<UAbilitySystemComponent> OwnGuard = OwnASC;
	const TWeakObjectPtr<AActor> AvatarGuard = Avatar;
	const TWeakObjectPtr<AActor> TargetGuard = Target;
	auto Context = OwnASC->MakeEffectContext();
	Context.AddSourceObject(this);
	auto HealSpec = OwnASC->MakeOutgoingSpec(UNFGE_LifeStealHeal::StaticClass(), GetAbilityLevel(), Context);
	if (!HealSpec.IsValid()) { return; }
	HealSpec.Data->SetSetByCallerMagnitude(NFTag_Skill::Data_LifeSteal_Heal, Amount);
	HealthASC->ApplyGameplayEffectSpecToSelf(*HealSpec.Data.Get());
	if (!HealthGuard.IsValid() || !OwnGuard.IsValid() || !AvatarGuard.IsValid()) { return; }
	const auto* CurrentStats = HealthASC->GetSet<UNF_PlayerStatusAttribute>();
	const float ActualHeal = CurrentStats ? FMath::Max(0.f, CurrentStats->GetHealth() - Before) : 0.f;
	LogLifeSteal(TEXT("Healed"), FString::Printf(TEXT("Target=%s HPDamage=%.2f ShieldDamage=%.2f Percent=%.2f ActualHeal=%.2f"),
		*GetNameSafe(TargetGuard.Get()), HealthDamage, ShieldDamage, LifeStealPercent, ActualHeal));
	AbilitySpec = OwnASC->FindAbilitySpecFromHandle(CurrentSpecHandle);
	if (ActualHeal > 0.f && AbilitySpec && AbilitySpec->GetPrimaryInstance() == this)
	{
		NotifyPassiveTriggered(TargetGuard.Get(), Avatar->GetActorLocation(), ActualHeal);
		LifeStealHealed(TargetGuard.Get(), ActualDamage, ActualHeal);
	}
}
