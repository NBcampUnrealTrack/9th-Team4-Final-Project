#include "NFGA_Berserker.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameplayEffectExtension.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GamePlay/Weapons/Combat/NF_WeaponDamageLibrary.h"
#include "Common/GAS/GEManager/Data/NF_SkillGEDataAsset.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Project_NF.h"

UNFGA_Berserker::UNFGA_Berserker()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Passive; GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Attack;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutablePassiveDefaults().bActivatePassiveOnGrant = false; GetMutableSkillDefaults().BuildCost = 4;
	GetMutablePassiveDefaults().ActivationCueTag = NFTag_Skill::GameplayCue_Skill_Berserker_Activate;
}
void UNFGA_Berserker::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec); BindHealth();
}
void UNFGA_Berserker::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec); BindHealth();
}
void UNFGA_Berserker::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	UnbindHealth(); Super::OnRemoveAbility(ActorInfo, Spec);
}
void UNFGA_Berserker::ResetStacks()
{
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(ExpiryTimer); }
	const auto Previous = BonusEffect;
	BonusEffect = FActiveGameplayEffectHandle(); StackCount = 0;
	StackExpiresAt = 0.0;
	StopPassiveActiveCue();
	if (BonusASC.IsValid() && Previous.IsValid()) { BonusASC->RemoveActiveGameplayEffect(Previous); }
}
void UNFGA_Berserker::UnbindHealth()
{
	IncomingDamageObserver.Unbind();
	if (HealthASC.IsValid())
	{
		HealthASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetHealthAttribute()).Remove(HealthDelegate);
		HealthASC->RegisterGameplayTagEvent(NFTag_Player::Player_State_Death).Remove(HealthDeathDelegate);
	}
	if (BonusASC.IsValid() && OwnDeathDelegate.IsValid())
	{
		BonusASC->RegisterGameplayTagEvent(NFTag_Player::Player_State_Death).Remove(OwnDeathDelegate);
	}
	HealthDelegate.Reset(); HealthDeathDelegate.Reset(); OwnDeathDelegate.Reset();
	ResetStacks(); HealthASC.Reset(); BonusASC.Reset(); ObservedAvatar.Reset();
}
void UNFGA_Berserker::BindHealth()
{
	const auto* Info = GetCurrentActorInfo();
	if (!Info || !Info->IsNetAuthority()) { return; }
	auto* OwnASC = GetAbilitySystemComponentFromActorInfo();
	auto* Avatar = GetAvatarActorFromActorInfo();
	const auto* Spec = OwnASC ? OwnASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (!Spec || Spec->GetPrimaryInstance() != this) { return; }
	auto* ASC = OwnASC->GetSet<UNF_PlayerStatusAttribute>() ? OwnASC
		: UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar);
	if (HealthASC.Get() == ASC && BonusASC.Get() == OwnASC && ObservedAvatar.Get() == Avatar && HealthDelegate.IsValid()) { return; }
	UnbindHealth();
	if (GetSkillType() != ENF_SkillType::Passive || !IsValid(Avatar) || !ASC || ASC->GetAvatarActor_Direct() != Avatar
		|| !ASC->GetSet<UNF_PlayerStatusAttribute>() || !UNF_WeaponDamageLibrary::EnsureOffenseAttributes(OwnASC))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[Berserker] Player Health and offense attributes are required: %s"), *GetNameSafe(Avatar)); return;
	}
	HealthASC = ASC; BonusASC = OwnASC; ObservedAvatar = Avatar;
	IncomingDamageObserver.Bind(this, ASC, [this](const FOnAttributeChangeData& Data) { HandleHealthChanged(Data); });
	HealthDelegate = ASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetHealthAttribute())
		.AddUObject(this, &ThisClass::HandleHealthChanged);
	HealthDeathDelegate = ASC->RegisterGameplayTagEvent(NFTag_Player::Player_State_Death)
		.AddUObject(this, &ThisClass::HandleDeathTag);
	if (ASC != OwnASC)
	{
		OwnDeathDelegate = OwnASC->RegisterGameplayTagEvent(NFTag_Player::Player_State_Death)
			.AddUObject(this, &ThisClass::HandleDeathTag);
	}
}
bool UNFGA_Berserker::IsDead() const
{
	return !HealthASC.IsValid() || HealthASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetHealthAttribute()) <= 0
		|| HealthASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
		|| (BonusASC.IsValid() && BonusASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death));
}
void UNFGA_Berserker::HandleDeathTag(FGameplayTag Tag, int32 Count)
{
	if (Count > 0) { ResetStacks(); }
}
void UNFGA_Berserker::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
	if (IsDead()) { ResetStacks(); return; }
	// Only executed GE health loss counts: shield loss, healing and direct setters do not.
	if (!Data.GEModData || !FMath::IsFinite(Data.OldValue) || !FMath::IsFinite(Data.NewValue)
		|| Data.OldValue <= Data.NewValue || Data.OldValue <= 0 || !BonusASC.IsValid() || !GetWorld()
		|| MaxStacks < 1 || !FMath::IsFinite(DamageBonusPerStack) || DamageBonusPerStack <= 0
		|| !FMath::IsFinite(StackDuration) || StackDuration < 0) { return; }
	auto* ASC = BonusASC.Get();
	const auto* AbilitySpec = ASC->FindAbilitySpecFromHandle(CurrentSpecHandle);
	if (!AbilitySpec || AbilitySpec->GetPrimaryInstance() != this) { return; }
	if (!BonusEffect.IsValid() || !ASC->GetActiveGameplayEffect(BonusEffect)) { StackCount = 0; BonusEffect = FActiveGameplayEffectHandle(); }
	const int32 NextCount = StackCount >= MaxStacks ? MaxStacks : StackCount + 1;
	const bool bAddedStack = NextCount > StackCount;
	const float Magnitude = static_cast<float>(FMath::Min(static_cast<double>(DamageBonusPerStack) * NextCount, static_cast<double>(MAX_flt)));
	StackCount = NextCount;
	if (BonusEffect.IsValid())
	{
		ASC->UpdateActiveGameplayEffectSetByCallerMagnitude(BonusEffect, NFTag_Skill::Data_Weapon_AttackDamageBonus, Magnitude);
	}
	else
	{
		const auto EffectClass = UNF_GEManagerSubsystem::FindEffect(GetAvatarActorFromActorInfo(), &UNF_SkillGEDataAsset::AttackDamageBonusEffectClass);
		if (!EffectClass)
		{
			StackCount = 0;
			UE_LOG(LogProject_NF, Error, TEXT("[Berserker] DA_NF_SkillGE.AttackDamageBonusEffectClass 조회 실패"));
			return;
		}
		const auto Spec = MakeOutgoingGameplayEffectSpec(EffectClass, GetAbilityLevel());
		if (!Spec.IsValid()) { StackCount = 0; return; }
		Spec.Data->SetSetByCallerMagnitude(NFTag_Skill::Data_Weapon_AttackDamageBonus, Magnitude);
		const auto Applied = ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		AbilitySpec = ASC->FindAbilitySpecFromHandle(CurrentSpecHandle);
		if (!AbilitySpec || AbilitySpec->GetPrimaryInstance() != this || BonusASC.Get() != ASC || IsDead())
		{
			ASC->RemoveActiveGameplayEffect(Applied); ResetStacks(); return;
		}
		BonusEffect = Applied;
		if (!Applied.IsValid()) { StackCount = 0; return; }
	}
	if (StackCount > 0 && StackDuration > 0)
	{
		StackExpiresAt = GetWorld()->GetTimeSeconds() + static_cast<double>(StackDuration);
		GetWorld()->GetTimerManager().SetTimer(ExpiryTimer, this, &ThisClass::ResetStacks, StackDuration, false);
	}
	else
	{
		StackExpiresAt = 0.0;
		GetWorld()->GetTimerManager().ClearTimer(ExpiryTimer);
	}
	if (StackCount > 0)
	{
		StartPassiveActiveCue();
		if (bAddedStack && StackCount > 0)
		{
			if (auto* Avatar = GetAvatarActorFromActorInfo()) { NotifyPassiveTriggered(Avatar, Avatar->GetActorLocation(), StackCount); }
		}
	}
}

bool UNFGA_Berserker::GetBuffStatus(FNF_BuffStatusEntry& Status) const
{
	Status = FNF_BuffStatusEntry();
	const auto* ASC = BonusASC.Get();
	if (!ASC || StackCount <= 0 || IsDead() || !ASC->GetActiveGameplayEffect(BonusEffect)
		|| (StackExpiresAt > 0.0 && GetWorld() && GetWorld()->GetTimeSeconds() >= StackExpiresAt)) { return false; }
	Status.EffectTag = NFTag_Skill::UI_Status_Berserker;
	Status.bActive = true;
	Status.bInfinite = StackExpiresAt <= 0.0;
	Status.StackCount = StackCount;
	Status.MaxStackCount = MaxStacks;
	Status.Duration = Status.bInfinite ? 0.f : StackDuration;
	Status.EndServerTime = StackExpiresAt;
	return true;
}
