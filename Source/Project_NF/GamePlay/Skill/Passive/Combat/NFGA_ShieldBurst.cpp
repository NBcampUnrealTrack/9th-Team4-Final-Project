#include "NFGA_ShieldBurst.h"

#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Player/State/NF_PlayerState.h"
#include "TimerManager.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TargetQueryComponent.h"
#include "Common/Data/HelperFunction/NF_DamageLibrary.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TacticalTargeting.h"
#include "Common/GAS/GameplayEffect/NF_CommonDamageEffects.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Project_NF.h"

void UNFGA_ShieldBurst::LogShieldBurst(const TCHAR* Stage, const FString& Details) const
{
	if (!bEnableDebugLogs) { return; }
	UE_LOG(LogProject_NF, Warning, TEXT("[ShieldBurst] %s GA=%s Avatar=%s NetMode=%d %s"),
		Stage, *GetName(), *GetNameSafe(GetAvatarActorFromActorInfo()),
		GetWorld() ? static_cast<int32>(GetWorld()->GetNetMode()) : -1, *Details);
}

UNFGA_ShieldBurst::UNFGA_ShieldBurst()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Passive;
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Attack;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutablePassiveDefaults().bActivatePassiveOnGrant = false;
	GetMutablePassiveDefaults().ActivationCueTag = NFTag_Skill::GameplayCue_Skill_ShieldBurst_Activate;
	DamageEffectClass = UNFGE_CommonDamage::StaticClass();
}

void UNFGA_ShieldBurst::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	LogShieldBurst(TEXT("Granted"), FString::Printf(TEXT("Authority=%d Source=%s"),
		ActorInfo && ActorInfo->IsNetAuthority(), *GetNameSafe(Spec.SourceObject.Get())));
	Super::OnGiveAbility(ActorInfo, Spec);
	BindShield();
}

void UNFGA_ShieldBurst::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	LogShieldBurst(TEXT("AvatarSet"), FString::Printf(TEXT("Authority=%d"), ActorInfo && ActorInfo->IsNetAuthority()));
	Super::OnAvatarSet(ActorInfo, Spec);
	BindShield();
}

void UNFGA_ShieldBurst::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	LogShieldBurst(TEXT("Removed"), TEXT("Stop observing shield"));
	UnbindShield();
	Super::OnRemoveAbility(ActorInfo, Spec);
}

void UNFGA_ShieldBurst::UnbindShield()
{
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(ShieldBindingRetryTimer); }
	if (ShieldChangedHandle.IsValid()) { LogShieldBurst(TEXT("Unbound"), FString::Printf(TEXT("ASC=%s"), *GetNameSafe(ShieldASC.Get()))); }
	IncomingDamageObserver.Unbind();
	if (auto* ASC = ShieldASC.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetShieldAttribute()).Remove(ShieldChangedHandle);
	}
	ShieldChangedHandle.Reset();
	ShieldASC.Reset();
	ObservedAvatar.Reset();
}

void UNFGA_ShieldBurst::BindShield()
{
	const auto* Info = GetCurrentActorInfo();
	auto* OwnASC = GetAbilitySystemComponentFromActorInfo();
	const auto* Spec = OwnASC ? OwnASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (!Info || !Info->IsNetAuthority() || !Spec || Spec->GetPrimaryInstance() != this)
	{
		LogShieldBurst(TEXT("BindRejected"), FString::Printf(TEXT("Reason=AuthorityOrGrant Info=%d Authority=%d ASC=%s Spec=%d PrimaryMatches=%d"),
			Info != nullptr, Info && Info->IsNetAuthority(), *GetNameSafe(OwnASC), Spec != nullptr, Spec && Spec->GetPrimaryInstance() == this));
		return;
	}
	auto* Avatar = GetAvatarActorFromActorInfo();
	auto* ASC = OwnASC->GetSet<UNF_PlayerStatusAttribute>() ? OwnASC
		: UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar);
	// NF_SkillTest는 스킬 부여 전용 ASC다. 실제 실드는 PlayerState의 ASC에 있다.
	if (!ASC || !ASC->GetSet<UNF_PlayerStatusAttribute>() || ASC->GetAvatarActor_Direct() != Avatar)
	{
		if (const auto* Pawn = Cast<APawn>(Avatar))
		{
			if (const auto* State = Pawn->GetPlayerState<ANF_PlayerState>())
			{
				ASC = State->GetAbilitySystemComponent();
			}
		}
	}
	if (ShieldASC.Get() == ASC && ObservedAvatar.Get() == Avatar && ShieldChangedHandle.IsValid())
	{
		LogShieldBurst(TEXT("AlreadyBound"), FString::Printf(TEXT("ASC=%s"), *GetNameSafe(ASC)));
		return;
	}
	UnbindShield();
	if (!IsValid(Avatar) || !ASC || ASC->GetAvatarActor_Direct() != Avatar
		|| !ASC->GetSet<UNF_PlayerStatusAttribute>() || !GetPassiveData())
	{
		LogShieldBurst(TEXT("BindRejected"), FString::Printf(TEXT("Reason=AvatarASCOrDefinition OwnASC=%s CandidateASC=%s AvatarMatches=%d HasStats=%d PassiveDA=%s"),
			*GetNameSafe(OwnASC), *GetNameSafe(ASC), ASC && ASC->GetAvatarActor_Direct() == Avatar,
			ASC && ASC->GetSet<UNF_PlayerStatusAttribute>() != nullptr, *GetNameSafe(GetPassiveData())));
		// BeginPlay 이후 Possess/PlayerState 초기화가 완료되는 경우 다시 연결한다.
		if (GetWorld() && IsValid(Avatar) && GetPassiveData())
		{
			GetWorld()->GetTimerManager().SetTimer(ShieldBindingRetryTimer, this, &ThisClass::BindShield, .5f, false);
		}
		return;
	}
	ShieldASC = ASC;
	ObservedAvatar = Avatar;
	// IncomingDamage 내부의 SetShield는 GE 문맥을 잃으므로 처리 완료 시 실드 감소를 확인한다.
	IncomingDamageObserver.Bind(this, ASC, [this](const FOnAttributeChangeData& Data) { HandleShieldChanged(Data, true); },
		UNF_PlayerStatusAttribute::GetShieldAttribute());
	ShieldChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetShieldAttribute())
		.AddWeakLambda(this, [this](const FOnAttributeChangeData& Data) { HandleShieldChanged(Data, false); });
	LogShieldBurst(TEXT("Bound"), FString::Printf(TEXT("ASC=%s Shield=%.2f Health=%.2f Radius=%.2f Damage=%.2f Cooldown=%.2f Effect=%s LOS=%d Cue=%s"),
		*GetNameSafe(ASC), ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetShieldAttribute()),
		ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetHealthAttribute()), ExplosionRadius, ExplosionDamage, Cooldown,
		*GetNameSafe(DamageEffectClass.Get()), bRequireLineOfSight, *GetPassiveSettings().ActivationCueTag.ToString()));
}

void UNFGA_ShieldBurst::HandleShieldChanged(const FOnAttributeChangeData& Data, bool bIncomingDamage)
{
	LogShieldBurst(TEXT("ShieldChanged"), FString::Printf(TEXT("Old=%.2f New=%.2f IncomingPath=%d HasGEContext=%d Exploding=%d Effect=%s"),
		Data.OldValue, Data.NewValue, bIncomingDamage, Data.GEModData != nullptr, bExploding,
		*GetNameSafe(Data.GEModData ? Data.GEModData->EffectSpec.Def.Get() : nullptr)));
	if (bExploding || !ShieldASC.IsValid() || !GetWorld() || !Data.GEModData
		|| !FMath::IsFinite(Data.OldValue) || !FMath::IsFinite(Data.NewValue)
		|| Data.OldValue <= 0.f || Data.NewValue > 0.f)
	{
		LogShieldBurst(TEXT("HitIgnored"), FString::Printf(TEXT("Reason=%s"), bExploding ? TEXT("AlreadyExploding")
			: !ShieldASC.IsValid() || !GetWorld() ? TEXT("MissingASCOrWorld")
			: !Data.GEModData ? TEXT("NoGEContext_WaitForIncomingCompletion")
			: !FMath::IsFinite(Data.OldValue) || !FMath::IsFinite(Data.NewValue) ? TEXT("InvalidShieldValue") : TEXT("NotPositiveToZero")));
		return;
	}
	const auto& Hit = *Data.GEModData;
	FGameplayTagContainer DamageTags;
	Hit.EffectSpec.GetAllAssetTags(DamageTags);
	if (DamageTags.HasTag(NFTag_Skill::Damage_ShieldBurst))
	{
		LogShieldBurst(TEXT("HitIgnored"), TEXT("Reason=ShieldBurstChainDamage"));
		return;
	}
	// 피격이 아닌 실드 소모 GE나 직접 수치 변경은 발동시키지 않는다.
	const bool bCommonDamage = Hit.EffectSpec.GetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, false, 0.f) > 0.f;
	if (!bIncomingDamage && !bCommonDamage)
	{
		LogShieldBurst(TEXT("HitIgnored"), TEXT("Reason=NotIncomingDamageAndNoPositiveData.Damage"));
		return;
	}
	LogShieldBurst(TEXT("ShieldBroken"), FString::Printf(TEXT("IncomingPath=%d CommonDamage=%d Tags=%s"),
		bIncomingDamage, bCommonDamage, *DamageTags.ToStringSimple()));
	Explode();
}

void UNFGA_ShieldBurst::Explode()
{
	auto* ASC = ShieldASC.Get();
	auto* SourceASC = GetAbilitySystemComponentFromActorInfo();
	auto* Avatar = ObservedAvatar.Get();
	const auto* Info = GetCurrentActorInfo();
	const auto* Spec = SourceASC ? SourceASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (bExploding || !Info || !Info->IsNetAuthority() || !GetWorld() || !IsValid(Avatar) || Avatar->IsActorBeingDestroyed()
		|| !ASC || !Spec || Spec->GetPrimaryInstance() != this || GetSkillType() != ENF_SkillType::Passive
		|| ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
		|| ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead)
		|| ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetHealthAttribute()) <= 0.f
		|| !FMath::IsFinite(ExplosionRadius) || ExplosionRadius < 1.f
		|| !FMath::IsFinite(ExplosionDamage) || ExplosionDamage <= 0.f
		|| !FMath::IsFinite(Cooldown) || Cooldown < 0.f || GetWorld()->GetTimeSeconds() < NextExplosionTime
		|| !DamageEffectClass || DamageEffectClass->GetDefaultObject<UGameplayEffect>()->DurationPolicy != EGameplayEffectDurationType::Instant)
	{
		LogShieldBurst(TEXT("ExplosionRejected"), FString::Printf(TEXT("Exploding=%d Authority=%d World=%d AvatarValid=%d ASC=%s Granted=%d Passive=%d Health=%.2f Death=%d LifeDead=%d Radius=%.2f Damage=%.2f Cooldown=%.2f Remaining=%.3f Effect=%s Instant=%d"),
			bExploding, Info && Info->IsNetAuthority(), GetWorld() != nullptr, IsValid(Avatar) && !Avatar->IsActorBeingDestroyed(),
			*GetNameSafe(ASC), Spec && Spec->GetPrimaryInstance() == this, GetSkillType() == ENF_SkillType::Passive,
			ASC ? ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetHealthAttribute()) : -1.f,
			ASC && ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death), ASC && ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead),
			ExplosionRadius, ExplosionDamage, Cooldown, GetWorld() ? FMath::Max(0.0, NextExplosionTime - GetWorld()->GetTimeSeconds()) : -1.0,
			*GetNameSafe(DamageEffectClass.Get()), DamageEffectClass && DamageEffectClass->GetDefaultObject<UGameplayEffect>()->DurationPolicy == EGameplayEffectDurationType::Instant));
		return;
	}

	auto Context = SourceASC->MakeEffectContext();
	Context.AddSourceObject(this);
	auto DamageSpec = SourceASC->MakeOutgoingSpec(DamageEffectClass, GetAbilityLevel(), Context);
	if (!DamageSpec.IsValid())
	{
		LogShieldBurst(TEXT("ExplosionRejected"), TEXT("Reason=MakeOutgoingSpecFailed"));
		return;
	}
	DamageSpec.Data->SetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, ExplosionDamage);
	// 다른 실드 폭발로 시작한 피해는 새 실드 폭발을 만들지 않는다.
	DamageSpec.Data->AddDynamicAssetTag(NFTag_Skill::Damage_ShieldBurst);
	NextExplosionTime = GetWorld()->GetTimeSeconds() + Cooldown;
	TGuardValue<bool> ExplodingGuard(bExploding, true);
	const FVector Center = Avatar->GetActorLocation();
	FNF_TargetQuerySettings Query;
	Query.Shape.Radius = ExplosionRadius;
	Query.Filter.bRequireAbilitySystem = true;
	Query.Filter.BlockedTags.AddTag(NFTag_Player::Player_State_Death);
	Query.Filter.BlockedTags.AddTag(NFTag_LifeState::State_Life_Dead);
	Query.bRequireLineOfSight = bRequireLineOfSight;
	Query.bDeduplicateAbilitySystems = true;
	TArray<FNF_TargetQueryResult> Targets;
	UNF_TargetQueryComponent::Query(GetWorld(), Avatar, Avatar, FTransform(Center), Query, {}, Targets);
	LogShieldBurst(TEXT("TargetsFound"), FString::Printf(TEXT("Count=%d Center=%s Radius=%.2f LOS=%d"),
		Targets.Num(), *Center.ToString(), ExplosionRadius, bRequireLineOfSight));
	int32 Submitted = 0;
	for (const auto& Target : Targets)
	{
		if (!ShieldASC.IsValid())
		{
			LogShieldBurst(TEXT("ExplosionStopped"), TEXT("Reason=PassiveUnboundDuringDamage"));
			break;
		}
		if (!NFIsTacticalEnemy(Avatar, Target.Target))
		{
			LogShieldBurst(TEXT("TargetIgnored"), FString::Printf(TEXT("Target=%s Reason=NotEnemyOrUnknownTeam"), *GetNameSafe(Target.Target.Get())));
			continue;
		}
		const bool bSubmitted = UNF_DamageLibrary::SubmitDamageSpec(Avatar, Target.Target, DamageSpec, Center, Target.Hit);
		Submitted += bSubmitted ? 1 : 0;
		LogShieldBurst(TEXT("DamageSubmitted"), FString::Printf(TEXT("Target=%s Submitted=%d Damage=%.2f Effect=%s"),
			*GetNameSafe(Target.Target.Get()), bSubmitted, ExplosionDamage, *GetNameSafe(DamageEffectClass.Get())));
	}
	LogShieldBurst(TEXT("Exploded"), FString::Printf(TEXT("Candidates=%d Submitted=%d Cue=%s"),
		Targets.Num(), Submitted, *GetPassiveSettings().ActivationCueTag.ToString()));
	NotifyPassiveTriggered(Avatar, Center, ExplosionDamage);
	ShieldBurstTriggered(Submitted);
}
