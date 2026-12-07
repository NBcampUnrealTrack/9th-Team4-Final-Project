#include "NFGA_OutOfCombatRegen.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/Pawn.h"
#include "Player/State/NF_PlayerState.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Player/Character/Component/NF_WeaponComponent.h"
#include "Common/GAS/GameplayEffect/NFGE_OutOfCombatHeal.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Skill.h"

namespace
{
	bool IsAttackAbility(const UGameplayAbility* Ability)
	{
		if (!Ability) { return false; }
		if (const auto* Skill = Cast<UNFGA_SkillBase>(Ability))
		{
			if (Skill->GetSkillType() == ENF_SkillType::Active && Skill->GetSkillCategory() == ENF_SkillCategory::Attack) { return true; }
		}
		return Ability->GetAssetTags().HasTag(NFTag_Player::Player_Ability_Fire);
	}
}

UNFGA_OutOfCombatRegen::UNFGA_OutOfCombatRegen()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Passive;
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Utility;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutablePassiveDefaults().bActivatePassiveOnGrant = false;
}

void UNFGA_OutOfCombatRegen::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);
	StartObserving();
}

void UNFGA_OutOfCombatRegen::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);
	StartObserving();
}

void UNFGA_OutOfCombatRegen::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	StopObserving();
	Super::OnRemoveAbility(ActorInfo, Spec);
}

void UNFGA_OutOfCombatRegen::ClearBindings()
{
	for (int32 Index = 0; Index < ObservedASCs.Num(); ++Index)
	{
		if (auto* ASC = ObservedASCs[Index].Get())
		{
			ASC->AbilityActivatedCallbacks.Remove(AbilityHandles[Index]);
			ASC->OnGameplayEffectAppliedDelegateToTarget.Remove(OutgoingHandles[Index]);
		}
	}
	if (auto* ASC = HealthASC.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetHealthAttribute()).Remove(HealthHandle);
		ASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetShieldAttribute()).Remove(ShieldHandle);
	}
	if (auto* Weapons = WeaponComponent.Get()) { Weapons->OnShotFired.Remove(ShotHandle); }
	ObservedASCs.Reset(); AbilityHandles.Reset(); OutgoingHandles.Reset();
	HealthASC.Reset(); WeaponComponent.Reset();
	HealthHandle.Reset(); ShieldHandle.Reset(); ShotHandle.Reset();
}

void UNFGA_OutOfCombatRegen::StopObserving()
{
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(UpdateTimer); }
	ClearBindings();
	bRegenActive = false;
}

void UNFGA_OutOfCombatRegen::StartObserving()
{
	StopObserving();
	const auto* Info = GetCurrentActorInfo();
	if (!Info || !Info->IsNetAuthority() || !GetWorld()) { return; }
	NotifyCombatActivity();
	GetWorld()->GetTimerManager().SetTimer(UpdateTimer, this, &ThisClass::UpdateRegen, .1f, true);
	RefreshBindings();
	ReportRegenState(TEXT("Observing"));
}

void UNFGA_OutOfCombatRegen::RefreshBindings()
{
	auto* Avatar = GetAvatarActorFromActorInfo();
	auto* OwnASC = GetAbilitySystemComponentFromActorInfo();
	auto* AvatarASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar);
	if (const auto* Pawn = Cast<APawn>(Avatar))
	{
		if (const auto* State = Pawn->GetPlayerState<ANF_PlayerState>()) { AvatarASC = State->GetAbilitySystemComponent(); }
	}
	TArray<UAbilitySystemComponent*> Candidates;
	for (auto* ASC : {OwnASC, AvatarASC})
	{
		if (IsValid(ASC) && ASC->GetAvatarActor_Direct() == Avatar) { Candidates.AddUnique(ASC); }
	}
	UAbilitySystemComponent* DesiredHealth = AvatarASC && Candidates.Contains(AvatarASC)
		&& AvatarASC->GetSet<UNF_PlayerStatusAttribute>() ? AvatarASC : nullptr;
	if (!DesiredHealth && OwnASC && Candidates.Contains(OwnASC) && OwnASC->GetSet<UNF_PlayerStatusAttribute>()) { DesiredHealth = OwnASC; }
	auto* Weapons = IsValid(Avatar) ? Avatar->FindComponentByClass<UNF_WeaponComponent>() : nullptr;
	bool bSame = HealthASC.Get() == DesiredHealth && WeaponComponent.Get() == Weapons && ObservedASCs.Num() == Candidates.Num();
	for (auto* ASC : Candidates)
	{
		bSame &= ObservedASCs.ContainsByPredicate([ASC](const auto& Existing) { return Existing.Get() == ASC; });
	}
	if (bSame) { return; }
	ClearBindings();
	HealthASC = DesiredHealth;
	WeaponComponent = Weapons;
	for (auto* ASC : Candidates)
	{
		ObservedASCs.Add(ASC);
		AbilityHandles.Add(ASC->AbilityActivatedCallbacks.AddUObject(this, &ThisClass::HandleAbilityActivated));
		OutgoingHandles.Add(ASC->OnGameplayEffectAppliedDelegateToTarget.AddUObject(this, &ThisClass::HandleOutgoingEffect));
	}
	if (DesiredHealth)
	{
		HealthHandle = DesiredHealth->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetHealthAttribute())
			.AddUObject(this, &ThisClass::HandleAttributeChanged);
		ShieldHandle = DesiredHealth->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetShieldAttribute())
			.AddUObject(this, &ThisClass::HandleAttributeChanged);
	}
	if (Weapons) { ShotHandle = Weapons->OnShotFired.AddUObject(this, &ThisClass::HandleShot); }
	NotifyCombatActivity();
}

void UNFGA_OutOfCombatRegen::NotifyCombatActivity()
{
	const auto* Info = GetCurrentActorInfo();
	if (!Info || !Info->IsNetAuthority() || !GetWorld()) { return; }
	LastCombatTime = GetWorld()->GetTimeSeconds();
	NextHealTime = LastCombatTime + (FMath::IsFinite(OutOfCombatTime) ? FMath::Max(0.f, OutOfCombatTime) : 0.f);
	bRegenActive = false;
}

void UNFGA_OutOfCombatRegen::HandleAttributeChanged(const FOnAttributeChangeData& Data)
{
	// IncomingDamage 내부의 Health/Shield setter도 잡는다. 회복은 전투 시간을 갱신하지 않는다.
	if (FMath::IsFinite(Data.OldValue) && FMath::IsFinite(Data.NewValue) && Data.NewValue < Data.OldValue) { NotifyCombatActivity(); }
}

void UNFGA_OutOfCombatRegen::HandleShot(AActor* Shooter, ANF_WeaponBase* Weapon, bool bLastRound)
{
	if (Shooter == GetAvatarActorFromActorInfo()) { NotifyCombatActivity(); }
}

void UNFGA_OutOfCombatRegen::HandleAbilityActivated(UGameplayAbility* Ability)
{
	if (IsAttackAbility(Ability) || IsAttacking()) { NotifyCombatActivity(); }
}

void UNFGA_OutOfCombatRegen::HandleOutgoingEffect(UAbilitySystemComponent* TargetASC, const FGameplayEffectSpec& Spec,
	FActiveGameplayEffectHandle Handle)
{
	if (!Spec.Def || Spec.Def->DurationPolicy != EGameplayEffectDurationType::Instant || Spec.GetPeriod() > 0.f
		|| !TargetASC || TargetASC == HealthASC.Get()) { return; }
	FGameplayTagContainer Tags;
	Spec.GetAllAssetTags(Tags);
	if (Tags.HasTag(NFTag_Skill::Damage_Bleed) || Tags.HasTag(NFTag_Skill::Damage_Reflected)) { return; }
	bool bDamage = Spec.GetSetByCallerMagnitude(NFTag_Player::Data_Damage, false, 0.f) > 0.f;
	for (int32 Index = 0; !bDamage && Index < Spec.Def->Modifiers.Num(); ++Index)
	{
		const auto Attribute = Spec.Def->Modifiers[Index].Attribute;
		const float Magnitude = Spec.GetModifierMagnitude(Index);
		bDamage = FMath::IsFinite(Magnitude) &&
			((Attribute == UNF_PlayerStatusAttribute::GetInComingDamageAttribute() && Magnitude > 0.f)
			|| ((Attribute == UNF_PlayerStatusAttribute::GetHealthAttribute()
				|| Attribute == UNF_PlayerStatusAttribute::GetShieldAttribute()) && Magnitude < 0.f));
	}
	if (bDamage) { NotifyCombatActivity(); }
}

bool UNFGA_OutOfCombatRegen::IsAlive() const
{
	const auto* ASC = HealthASC.Get();
	const auto* Stats = ASC ? ASC->GetSet<UNF_PlayerStatusAttribute>() : nullptr;
	return Stats && FMath::IsFinite(Stats->GetHealth()) && Stats->GetHealth() > 0.f
		&& !ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
		&& !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead)
		&& !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed);
}

bool UNFGA_OutOfCombatRegen::IsAttacking() const
{
	for (const auto& WeakASC : ObservedASCs)
	{
		auto* ASC = WeakASC.Get();
		if (!ASC) { continue; }
		if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Attack)
			|| ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_MeleeAttack)
			|| ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_SlayerAttack)) { return true; }
		FScopedAbilityListLock Lock(*ASC);
		for (const auto& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.IsActive() && IsAttackAbility(Spec.GetPrimaryInstance() ? Spec.GetPrimaryInstance() : Spec.Ability.Get())) { return true; }
		}
	}
	return false;
}

FString UNFGA_OutOfCombatRegen::GetRegenDebugInfo() const
{
	const auto* ASC = HealthASC.Get();
	const auto* Stats = ASC ? ASC->GetSet<UNF_PlayerStatusAttribute>() : nullptr;
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return FString::Printf(TEXT("ASC=%s HP=%.1f/%.1f Idle=%.2f/%.2f NextHeal=%.2f Attacking=%d Alive=%d"),
		*GetNameSafe(ASC), Stats ? Stats->GetHealth() : -1.f, Stats ? Stats->GetMaxHealth() : -1.f,
		FMath::Max(0.0, Now - LastCombatTime), OutOfCombatTime,
		FMath::Max(0.0, NextHealTime - Now), IsAttacking(), IsAlive());
}

void UNFGA_OutOfCombatRegen::ReportRegenState(FName State)
{
	if (LastDebugState == State) { return; }
	LastDebugState = State;
	RegenStateChanged(State, State.ToString() + TEXT(" | ") + GetRegenDebugInfo());
}

void UNFGA_OutOfCombatRegen::UpdateRegen()
{
	const auto* Info = GetCurrentActorInfo();
	auto* OwnASC = GetAbilitySystemComponentFromActorInfo();
	const auto* AbilitySpec = OwnASC ? OwnASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	auto* Avatar = GetAvatarActorFromActorInfo();
	if (!Info || !Info->IsNetAuthority() || !AbilitySpec || AbilitySpec->GetPrimaryInstance() != this
		|| !IsValid(Avatar) || Avatar->IsActorBeingDestroyed())
	{
		StopObserving();
		ReportRegenState(TEXT("NotGrantedOrNoAvatar"));
		return;
	}
	RefreshBindings();
	if (GetSkillType() != ENF_SkillType::Passive || !FMath::IsFinite(OutOfCombatTime) || OutOfCombatTime < 0.f
		|| !FMath::IsFinite(HealInterval) || HealInterval < .1f || !FMath::IsFinite(HealAmount) || HealAmount <= 0.f
		|| !HealthASC.IsValid() || !CanContinueSkillExecution() || !IsAlive() || IsAttacking())
	{
		const FName Reason = !HealthASC.IsValid() ? TEXT("WaitingForHealthASC")
			: !CanContinueSkillExecution() ? TEXT("BlockedByState")
			: !IsAlive() ? TEXT("DeadOrDowned")
			: IsAttacking() ? TEXT("Attacking") : TEXT("InvalidSettings");
		NotifyCombatActivity();
		ReportRegenState(Reason);
		return;
	}
	auto* ASC = HealthASC.Get();
	const auto* Stats = ASC->GetSet<UNF_PlayerStatusAttribute>();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < LastCombatTime + OutOfCombatTime)
	{
		bRegenActive = false;
		ReportRegenState(TEXT("WaitingForCombatTimeout"));
		return;
	}
	if (!FMath::IsFinite(Stats->GetMaxHealth()) || Stats->GetHealth() >= Stats->GetMaxHealth())
	{
		bRegenActive = false;
		ReportRegenState(TEXT("FullHealth"));
		return;
	}
	if (Now < NextHealTime) { ReportRegenState(TEXT("WaitingForHealInterval")); return; }
	const float Amount = FMath::Min(HealAmount, Stats->GetMaxHealth() - Stats->GetHealth());
	const float Before = Stats->GetHealth();
	NextHealTime = Now + HealInterval; // 적용 콜백이 재진입해도 중복 회복하지 않는다.
	auto Spec = OwnASC->MakeOutgoingSpec(UNFGE_OutOfCombatHeal::StaticClass(), GetAbilityLevel(), OwnASC->MakeEffectContext());
	if (!Spec.IsValid()) { ReportRegenState(TEXT("HealSpecFailed")); return; }
	Spec.Data->SetSetByCallerMagnitude(NFTag_Skill::Data_OutOfCombatHeal, Amount);
	ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	AbilitySpec = OwnASC->FindAbilitySpecFromHandle(CurrentSpecHandle);
	if (!AbilitySpec || AbilitySpec->GetPrimaryInstance() != this || HealthASC.Get() != ASC || !IsAlive()) { return; }
	const float ActualHeal = FMath::Max(0.f, Stats->GetHealth() - Before);
	bRegenActive = ActualHeal > 0.f && Stats->GetHealth() < Stats->GetMaxHealth()
		&& Now >= LastCombatTime + OutOfCombatTime;
	if (ActualHeal > 0.f)
	{
		NotifyPassiveTriggered(Avatar, Avatar->GetActorLocation(), ActualHeal);
		ReportRegenState(TEXT("Healing"));
		RegenHealed(ActualHeal);
	}
	else { ReportRegenState(TEXT("HealNotApplied")); }
}

bool UNFGA_OutOfCombatRegen::GetBuffStatus(FNF_BuffStatusEntry& Status) const
{
	Status = FNF_BuffStatusEntry();
	if (!bRegenActive || !IsAlive() || IsAttacking()) { return false; }
	Status.EffectTag = NFTag_Skill::UI_Status_OutOfCombatRegen;
	Status.bActive = true;
	Status.bInfinite = true; // 전투 재개 또는 체력 최대치 도달까지 유지된다.
	Status.StackCount = 1;
	Status.MaxStackCount = 1;
	return true;
}
