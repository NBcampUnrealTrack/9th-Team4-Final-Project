#include "NFGA_BleedingRounds.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Pawn.h"
#include "Player/State/NF_PlayerState.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Common/GAS/GameplayEffect/NFGE_Bleed.h"
#include "Common/GAS/GameplayEffect/NFGE_TacticalSkills.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Project_NF.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Common/Component/NF_BuffStatusComponent.h"

void UNFGA_BleedingRounds::LogBleed(const TCHAR* Stage, const FString& Details) const
{
	if (bDebugLogs)
	{
		UE_LOG(LogProject_NF, Log, TEXT("[BleedingRounds][%s] GA=%s Avatar=%s %s"),
			Stage, *GetName(), *GetNameSafe(GetAvatarActorFromActorInfo()), *Details);
	}
}

UNFGA_BleedingRounds::UNFGA_BleedingRounds()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Passive;
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Attack;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutablePassiveDefaults().bActivatePassiveOnGrant = false;
}

void UNFGA_BleedingRounds::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);
	LogBleed(TEXT("Granted"), FString::Printf(TEXT("Authority=%d ASC=%s"),
		ActorInfo && ActorInfo->IsNetAuthority(), *GetNameSafe(GetAbilitySystemComponentFromActorInfo())));
	BindHits();
}

void UNFGA_BleedingRounds::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);
	BindHits();
}

void UNFGA_BleedingRounds::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	UnbindHits();
	LogBleed(TEXT("Removed"), TEXT("Stopped observing new hits"));
	// 이미 대상에게 부여한 출혈은 대상 GE의 지속시간까지 유지한다.
	Super::OnRemoveAbility(ActorInfo, Spec);
}

void UNFGA_BleedingRounds::UnbindHits()
{
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(HitBindingTimer); }
	for (int32 Index = 0; Index < ObservedASCs.Num(); ++Index)
	{
		if (auto* ASC = ObservedASCs[Index].Get())
		{
			ASC->OnGameplayEffectAppliedDelegateToTarget.Remove(HitDelegates[Index]);
		}
	}
	ObservedASCs.Reset();
	HitDelegates.Reset();
}

void UNFGA_BleedingRounds::BindHits()
{
	UnbindHits();
	const auto* Info = GetCurrentActorInfo();
	if (!Info || !Info->IsNetAuthority() || GetSkillType() != ENF_SkillType::Passive)
	{
		LogBleed(TEXT("BindSkipped"), FString::Printf(TEXT("ActorInfo=%d Authority=%d Passive=%d"),
			Info != nullptr, Info && Info->IsNetAuthority(), GetSkillType() == ENF_SkillType::Passive));
		return;
	}
	auto* OwnASC = GetAbilitySystemComponentFromActorInfo();
	const auto* Spec = OwnASC ? OwnASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (!Spec || Spec->GetPrimaryInstance() != this)
	{
		LogBleed(TEXT("BindSkipped"), TEXT("Reason=Granted primary instance not found"));
		return;
	}
	RefreshHitBindings();
	// 테스트 ASC의 GA 부여가 PlayerState ASC 초기화보다 먼저 올 수 있다.
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(HitBindingTimer, this, &ThisClass::RefreshHitBindings, .1f, true);
	}
}

void UNFGA_BleedingRounds::RefreshHitBindings()
{
	auto* OwnASC = GetAbilitySystemComponentFromActorInfo();
	const auto* Info = GetCurrentActorInfo();
	const auto* Spec = OwnASC ? OwnASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	auto* Avatar = GetAvatarActorFromActorInfo();
	if (!Info || !Info->IsNetAuthority() || !Spec || Spec->GetPrimaryInstance() != this
		|| !IsValid(Avatar) || Avatar->IsActorBeingDestroyed())
	{
		UnbindHits();
		return;
	}
	TArray<UAbilitySystemComponent*> Candidates;
	Candidates.Add(OwnASC);
	Candidates.AddUnique(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar));
	if (const auto* Pawn = Cast<APawn>(Avatar))
	{
		if (const auto* State = Pawn->GetPlayerState<ANF_PlayerState>())
		{
			Candidates.AddUnique(State->GetAbilitySystemComponent());
		}
	}
	// 이미 연결된 ASC는 유지하고, 아바타가 바뀌거나 제거된 연결만 정리한다.
	for (int32 Index = ObservedASCs.Num() - 1; Index >= 0; --Index)
	{
		auto* ASC = ObservedASCs[Index].Get();
		if (!IsValid(ASC) || !Candidates.Contains(ASC) || ASC->GetAvatarActor_Direct() != Avatar)
		{
			if (IsValid(ASC)) { ASC->OnGameplayEffectAppliedDelegateToTarget.Remove(HitDelegates[Index]); }
			ObservedASCs.RemoveAt(Index);
			HitDelegates.RemoveAt(Index);
		}
	}
	for (auto* ASC : Candidates)
	{
		if (!IsValid(ASC) || ASC->GetAvatarActor_Direct() != Avatar) { continue; }
		if (ObservedASCs.ContainsByPredicate([ASC](const TWeakObjectPtr<UAbilitySystemComponent>& Existing)
			{ return Existing.Get() == ASC; })) { continue; }
		ObservedASCs.Add(ASC);
		HitDelegates.Add(ASC->OnGameplayEffectAppliedDelegateToTarget.AddUObject(this, &ThisClass::HandleHit));
		LogBleed(TEXT("Bound"), FString::Printf(TEXT("ASC=%s Owner=%s"), *GetNameSafe(ASC), *GetNameSafe(ASC->GetOwnerActor())));
	}
}

void UNFGA_BleedingRounds::HandleHit(UAbilitySystemComponent* TargetASC, const FGameplayEffectSpec& Spec,
	FActiveGameplayEffectHandle Handle)
{
	if (bApplyingBleed) { return; }
	LogBleed(TEXT("HitReceived"), FString::Printf(TEXT("Target=%s Effect=%s Period=%.3f"),
		*GetNameSafe(TargetASC ? TargetASC->GetAvatarActor_Direct() : nullptr), *GetNameSafe(Spec.Def), Spec.GetPeriod()));
	if (!IsValid(TargetASC) || !Spec.Def
		|| Spec.Def->DurationPolicy != EGameplayEffectDurationType::Instant || Spec.GetPeriod() > 0.f)
	{
		LogBleed(TEXT("HitRejected"), TEXT("Reason=Not a valid instant effect"));
		return;
	}
	FGameplayTagContainer Tags;
	Spec.GetAllAssetTags(Tags);
	if (Tags.HasTag(NFTag_Skill::Damage_Bleed) || Tags.HasTag(NFTag_Skill::Damage_Reflected)
		|| Tags.HasTag(NFTag_Skill::Damage_ShieldBreakerBonus))
	{
		LogBleed(TEXT("HitRejected"), TEXT("Reason=Bleed, reflected or ShieldBreaker bonus damage"));
		return;
	}
	auto* SourceASC = Spec.GetContext().GetOriginalInstigatorAbilitySystemComponent();
	if (!SourceASC || SourceASC->GetAvatarActor_Direct() != GetAvatarActorFromActorInfo())
	{
		LogBleed(TEXT("HitRejected"), FString::Printf(TEXT("Reason=Source avatar mismatch SourceASC=%s SourceAvatar=%s"),
			*GetNameSafe(SourceASC), *GetNameSafe(SourceASC ? SourceASC->GetAvatarActor_Direct() : nullptr)));
		return;
	}

	// Data.Damage를 사용하는 기존 공격과 직접 피해 모디파이어를 지원한다.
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
	if (bDamage)
	{
		AActor* Target = TargetASC->GetAvatarActor_Direct();
		const bool bApplied = TryApplyBleed(Target);
		BleedHitChecked(Target, bApplied);
	}
	else { LogBleed(TEXT("HitRejected"), TEXT("Reason=No positive Data.Damage or recognized damage modifier")); }
}

bool UNFGA_BleedingRounds::TryApplyBleed(AActor* Target)
{
	auto* SourceASC = GetAbilitySystemComponentFromActorInfo();
	const auto* Info = GetCurrentActorInfo();
	const auto* AbilitySpec = SourceASC ? SourceASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (bApplyingBleed || !Info || !Info->IsNetAuthority() || !AbilitySpec || AbilitySpec->GetPrimaryInstance() != this
		|| GetSkillType() != ENF_SkillType::Passive || !FMath::IsFinite(DamagePerStack) || DamagePerStack <= 0.f
		|| !FMath::IsFinite(BleedDuration) || !FMath::IsFinite(TickInterval) || TickInterval < .1f
		|| BleedDuration < TickInterval || MaxStacks < 1 || MaxStacks > 100)
	{
		LogBleed(TEXT("ApplyRejected"), FString::Printf(
			TEXT("Reason=Authority, grant or settings invalid Authority=%d Granted=%d Damage=%.3f Duration=%.3f Interval=%.3f MaxStacks=%d"),
			Info && Info->IsNetAuthority(), AbilitySpec && AbilitySpec->GetPrimaryInstance() == this,
			DamagePerStack, BleedDuration, TickInterval, MaxStacks));
		return false;
	}

	const auto* SourcePawn = Cast<APawn>(GetAvatarActorFromActorInfo());
	const auto* TargetPawn = Cast<APawn>(Target);
	const auto* SourceState = SourcePawn ? SourcePawn->GetPlayerState<ANF_PlayerState>() : nullptr;
	const auto* TargetState = TargetPawn ? TargetPawn->GetPlayerState<ANF_PlayerState>() : nullptr;
	auto* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	// 일반 테스트 Pawn도 PlayerState의 ASC를 사용한다.
	if (!TargetASC && TargetState) { TargetASC = TargetState->GetAbilitySystemComponent(); }
	const auto* Stats = TargetASC ? TargetASC->GetSet<UNF_PlayerStatusAttribute>() : nullptr;
	if (!SourceState || !TargetState || SourcePawn == TargetPawn || !Stats || Stats->GetHealth() <= 0.f
		|| !IsValid(Target) || Target->IsActorBeingDestroyed() || TargetASC->GetAvatarActor_Direct() != Target
		|| SourceState->GetNFTeamID() < 1 || TargetState->GetNFTeamID() < 1
		|| SourceState->GetNFTeamID() == TargetState->GetNFTeamID()
		|| TargetASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
		|| TargetASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead)
		|| TargetASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Invincible)
		|| NFGetSkillDamageMultiplier(TargetASC) <= 0.f)
	{
		LogBleed(TEXT("ApplyRejected"), FString::Printf(
			TEXT("Reason=Invalid player, team, health or protection Target=%s SourceTeam=%d TargetTeam=%d Health=%.3f TargetASC=%s AvatarMatches=%d Death=%d Dead=%d Invincible=%d DamageMultiplier=%.3f"),
			*GetNameSafe(Target), SourceState ? SourceState->GetNFTeamID() : INDEX_NONE,
			TargetState ? TargetState->GetNFTeamID() : INDEX_NONE, Stats ? Stats->GetHealth() : -1.f,
			*GetNameSafe(TargetASC), TargetASC && TargetASC->GetAvatarActor_Direct() == Target,
			TargetASC && TargetASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death),
			TargetASC && TargetASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead),
			TargetASC && TargetASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Invincible), NFGetSkillDamageMultiplier(TargetASC)));
		return false;
	}

	TGuardValue<bool> ApplyingGuard(bApplyingBleed, true);
	auto Context = SourceASC->MakeEffectContext();
	Context.AddSourceObject(this);
	auto Spec = SourceASC->MakeOutgoingSpec(UNFGE_Bleed::StaticClass(), GetAbilityLevel(), Context);
	if (!Spec.IsValid()) { LogBleed(TEXT("ApplyRejected"), TEXT("Reason=Could not create bleed spec")); return false; }
	Spec.Data->SetDuration(BleedDuration, true);
	Spec.Data->Period = TickInterval;
	Spec.Data->SetSetByCallerMagnitude(NFTag_Skill::Data_Bleed_DamagePerStack, DamagePerStack);
	Spec.Data->SetSetByCallerMagnitude(NFTag_Skill::Data_Bleed_MaxStacks, static_cast<float>(MaxStacks));
	Spec.Data->AddDynamicAssetTag(NFTag_Skill::Damage_Bleed);
	const auto Applied = SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetASC);
	if (!Applied.WasSuccessfullyApplied() || !Applied.IsValid() || !IsValid(TargetASC))
	{
		LogBleed(TEXT("ApplyRejected"), TEXT("Reason=Target ASC rejected bleed GE (immunity/tag requirements)"));
		return false;
	}

	// GE 스택을 GA 설정 상한으로 맞춘다. 주기 재시작/즉시 틱이 없어 최대치에서도 안전하다.
	const int32 Excess = TargetASC->GetCurrentStackCount(Applied) - MaxStacks;
	if (Excess > 0) { TargetASC->RemoveActiveGameplayEffect(Applied, Excess); }
	const int32 StackCount = TargetASC->GetCurrentStackCount(Applied);
	if (StackCount <= 0) { LogBleed(TEXT("ApplyRejected"), TEXT("Reason=Bleed was removed during application")); return false; }
	if (auto* StatusComponent = UNF_BuffStatusComponent::EnsureForActor(Target)) { StatusComponent->RefreshStatuses(); }
	LogBleed(TEXT("Applied"), FString::Printf(TEXT("Target=%s Stacks=%d"), *GetNameSafe(Target), StackCount));
	BleedApplied(Target, StackCount);
	return true;
}
