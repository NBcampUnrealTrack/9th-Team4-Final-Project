#include "NFGA_SkillBase.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameplayEffect.h"
#include "Common/GAS/GEManager/Data/NF_SkillGEDataAsset.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Common/GAS/Tags/NFTag_Cooldown.h"
#include "Project_NF.h"
#include "GameFramework/Actor.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "GamePlay/Skill/Compatibility/NF_SkillRedirects.h"

namespace
{
	FGameplayTag GetActiveSlotUITag(int32 InputId)
	{
		switch (InputId)
		{
		case 0: return NFTag_Skill::State_Skill_ActiveSlot_0;
		case 1: return NFTag_Skill::State_Skill_ActiveSlot_1;
		case 2: return NFTag_Skill::State_Skill_ActiveSlot_2;
		default: return FGameplayTag();
		}
	}
}

UNFGA_SkillBase::UNFGA_SkillBase()
{
	NFRegisterSkillOwnershipRedirects();
	ActivationBlockedTags.AddTag(NFTag_Player::Player_State_Death);
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
}

void UNFGA_SkillBase::PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
	const FGameplayEventData* TriggerEventData)
{
	Super::PreActivate(Handle, ActorInfo, ActivationInfo, OnGameplayAbilityEndedDelegate, TriggerEventData);
	// Super에서 태그/취소 콜백으로 이미 종료된 실행에는 UI 태그를 남기지 않는다.
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !IsActive() || GetSkillType() != ENF_SkillType::Active) { return; }
	auto* ASC = ActorInfo->AbilitySystemComponent.Get();
	const auto* Spec = ASC ? ASC->FindAbilitySpecFromHandle(Handle) : nullptr;
	const FGameplayTag Tag = Spec ? GetActiveSlotUITag(Spec->InputID) : FGameplayTag();
	if (!Tag.IsValid()) { return; }
	// Add의 태그 변경 콜백에서 취소돼도 EndAbility가 이 태그를 제거할 수 있도록 먼저 기록한다.
	ActiveSlotUITag = Tag;
	ActiveSlotUIASC = ASC;
	ASC->AddLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::CountToOwner);
}

void UNFGA_SkillBase::ClearActiveSlotUITag()
{
	const FGameplayTag Tag = ActiveSlotUITag;
	const TWeakObjectPtr<UAbilitySystemComponent> ASC = ActiveSlotUIASC;
	ActiveSlotUITag = FGameplayTag();
	ActiveSlotUIASC.Reset();
	// Remove의 태그 변경 콜백으로 재진입해도 중복 차감하지 않는다.
	if (Tag.IsValid() && ASC.IsValid())
	{
		ASC->RemoveLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::CountToOwner);
	}
}

void UNFGA_SkillBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (!IsEndAbilityValid(Handle, ActorInfo)) { return; }
	if (ScopeLockCount > 0)
	{
		Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
		return;
	}
	ClearActiveSlotUITag();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

TSubclassOf<UGameplayEffect> UNFGA_SkillBase::ResolveSharedCooldownEffect(const UObject* WorldContext) const
{
	const auto EffectClass = UNF_GEManagerSubsystem::FindEffect(WorldContext, &UNF_SkillGEDataAsset::SharedCooldownEffectClass);
	if (!EffectClass) { return nullptr; }
	const auto* Effect = EffectClass->GetDefaultObject<UGameplayEffect>();
	// 고정 태그나 클래스 공유 중첩으로 다른 스킬까지 잠기지 않도록 제한한다.
	PRAGMA_DISABLE_DEPRECATION_WARNINGS
	const bool bNoStacking = Effect->StackingType == EGameplayEffectStackingType::None;
	PRAGMA_ENABLE_DEPRECATION_WARNINGS
	return Effect->DurationPolicy == EGameplayEffectDurationType::HasDuration && bNoStacking
		&& Effect->DurationMagnitude.GetMagnitudeCalculationType() == EGameplayEffectMagnitudeCalculation::SetByCaller
		&& Effect->DurationMagnitude.GetSetByCallerFloat().DataTag == NFTag_Cooldown::Data_Cooldown_Duration
		&& Effect->GetGrantedTags().IsEmpty() && Effect->Period.GetValueAtLevel(1.f) == 0.f
		&& Effect->Modifiers.IsEmpty() && Effect->Executions.IsEmpty() ? EffectClass : nullptr;
}

UGameplayEffect* UNFGA_SkillBase::GetCooldownGameplayEffect() const
{
	const auto* Data = GetSkillData();
	if (!Data || !Data->bUseSharedCooldown) { return Super::GetCooldownGameplayEffect(); }
	if (HasAnyFlags(RF_ClassDefaultObject) || !GetCurrentActorInfo()) { return nullptr; }
	if (Data->CooldownDuration <= 0.f) { return nullptr; }
	const auto EffectClass = ResolveSharedCooldownEffect(GetAvatarActorFromActorInfo());
	return EffectClass ? EffectClass->GetDefaultObject<UGameplayEffect>() : nullptr;
}

const FGameplayTagContainer* UNFGA_SkillBase::GetCooldownTags() const
{
	const auto* Data = GetSkillData();
	if (!Data || !Data->bUseSharedCooldown) { return Super::GetCooldownTags(); }
	CachedCooldownTags.Reset();
	if (Data->CooldownTag.IsValid()) { CachedCooldownTags.AddTag(Data->CooldownTag); }
	return &CachedCooldownTags;
}

bool UNFGA_SkillBase::CheckCooldown(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	const auto* Data = ResolveSkillData(Handle, ActorInfo);
	if (!Data || !Data->bUseSharedCooldown) { return Super::CheckCooldown(Handle, ActorInfo, OptionalRelevantTags); }
	auto* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const bool bSettingsValid = Data->HasValidCooldownSettings();
	const bool bCoolingDown = ASC && Data->CooldownTag.IsValid() && ASC->HasMatchingGameplayTag(Data->CooldownTag);
	const bool bEffectValid = Data->CooldownDuration == 0.f || ResolveSharedCooldownEffect(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr) != nullptr;
	if (!ASC || !bSettingsValid || !bEffectValid || bCoolingDown)
	{
		if (OptionalRelevantTags)
		{
			const auto FailureTag = UAbilitySystemGlobals::Get().ActivateFailCooldownTag;
			if (FailureTag.IsValid()) { OptionalRelevantTags->AddTag(FailureTag); }
			if (bCoolingDown) { OptionalRelevantTags->AddTag(Data->CooldownTag); }
		}
		if (!bSettingsValid || !bEffectValid) { UE_LOG(LogProject_NF, Warning, TEXT("[SkillCooldown] 스킬 DA 시간/하위 태그 또는 Manager 공용 GE 설정 오류: %s"), *GetNameSafe(Data)); }
		return false;
	}
	return true;
}

void UNFGA_SkillBase::ApplyCooldown(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo) const
{
	const auto* Data = ResolveSkillData(Handle, ActorInfo);
	if (!Data || !Data->bUseSharedCooldown) { Super::ApplyCooldown(Handle, ActorInfo, ActivationInfo); return; }
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !Data->HasValidCooldownSettings() || Data->CooldownDuration <= 0.f) { return; }
	auto* ASC = ActorInfo->AbilitySystemComponent.Get();
	const auto EffectClass = ResolveSharedCooldownEffect(ActorInfo->AvatarActor.Get());
	if (!ASC || !EffectClass) { return; }
	const auto Spec = ASC->MakeOutgoingSpec(EffectClass, GetAbilityLevel(Handle, ActorInfo), MakeEffectContext(Handle, ActorInfo));
	if (!Spec.IsValid()) { return; }
	Spec.Data->SetSetByCallerMagnitude(NFTag_Cooldown::Data_Cooldown_Duration, Data->CooldownDuration);
	Spec.Data->DynamicGrantedTags.AddTag(Data->CooldownTag);
	ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, Spec);
}

void UNFGA_SkillBase::GetCooldownTimeRemainingAndDuration(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, float& TimeRemaining, float& CooldownDuration) const
{
	const auto* Data = ResolveSkillData(Handle, ActorInfo);
	if (!Data || !Data->bUseSharedCooldown)
	{
		Super::GetCooldownTimeRemainingAndDuration(Handle, ActorInfo, TimeRemaining, CooldownDuration); return;
	}
	TimeRemaining = CooldownDuration = 0.f;
	const auto* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC || !Data->CooldownTag.IsValid()) { return; }
	FGameplayTagContainer Tags; Tags.AddTag(Data->CooldownTag);
	const auto Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(Tags);
	for (const auto& Time : ASC->GetActiveEffectsTimeRemainingAndDuration(Query))
	{
		if (Time.Key > TimeRemaining) { TimeRemaining = Time.Key; CooldownDuration = Time.Value; }
	}
}

bool UNFGA_SkillBase::ReadLegacyCooldown(float Level, float& Duration, FGameplayTag& Tag) const
{
	Duration = 0.f; Tag = FGameplayTag();
	const auto* Effect = Super::GetCooldownGameplayEffect();
	if (!Effect || Effect->DurationPolicy != EGameplayEffectDurationType::HasDuration
		|| !Effect->Modifiers.IsEmpty() || !Effect->Executions.IsEmpty()
		|| Effect->Period.GetValueAtLevel(Level) != 0.f
		|| !Effect->DurationMagnitude.GetStaticMagnitudeIfPossible(Level, Duration)
		|| !FMath::IsFinite(Duration) || Duration <= 0.f) { return false; }
	for (const auto& Granted : Effect->GetGrantedTags())
	{
		if (!Granted.MatchesTag(NFTag_Cooldown::Cooldown_Skill) || Granted == NFTag_Cooldown::Cooldown_Skill) { return false; }
		if (Tag.IsValid()) { return false; }
		Tag = Granted;
	}
	return Tag.IsValid();
}

const UNF_SkillDataAsset* UNFGA_SkillBase::GetSkillData() const
{
	return SkillData ? SkillData.Get() : (SkillDefinition ? SkillDefinition.Get() : NativeSkillDefaults.Get());
}
UNF_SkillDataAsset& UNFGA_SkillBase::GetMutableSkillDefaults() { check(NativeSkillDefaults); return *NativeSkillDefaults; }
ENF_SkillType UNFGA_SkillBase::GetSkillType() const { return NativeSkillDefaults ? NativeSkillDefaults->SkillType : ENF_SkillType::Active; }
ENF_SkillCategory UNFGA_SkillBase::GetSkillCategory() const
{
	const auto* Data = GetSkillData();
	return Data ? Data->SkillCategory : ENF_SkillCategory::Utility;
}
int32 UNFGA_SkillBase::GetBuildCost() const
{
	const auto* Data = GetSkillData();
	return Data ? Data->BuildCost : -1;
}
ENF_SkillActivationMethod UNFGA_SkillBase::GetSkillActivationMethod() const
{
	const auto* Data = GetSkillData();
	return Data ? Data->SkillActivationMethod : ENF_SkillActivationMethod::Input;
}

void UNFGA_SkillBase::BindSkillDefinition(const FGameplayAbilitySpec& Spec)
{
	SkillData = Cast<UNF_SkillDataAsset>(Spec.SourceObject.Get());
	if (!SkillData) { SkillData = SkillDefinition; }
}

bool UNFGA_SkillBase::HasBlockingStateRule(const UAbilitySystemComponent* ASC) const
{
	if (!ASC) { return false; }
	const auto* Data = GetSkillData();
	if (!Data) { return false; }
	for (const auto& Rule : Data->StateRules)
	{
		if (Rule.bCancelRunning && (Rule.bForceCancel || CanBeCanceled()) && Rule.StateTag.IsValid()
			&& ASC->HasMatchingGameplayTag(Rule.StateTag)) { return true; }
	}
	return false;
}

bool UNFGA_SkillBase::CanContinueSkillExecution() const
{
	const auto* ASC = GetAbilitySystemComponentFromActorInfo();
	return ASC && !ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)
		&& !HasBlockingStateRule(ASC) && !ASC->HasAnyMatchingGameplayTags(ActivationBlockedTags);
}

bool UNFGA_SkillBase::CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const auto* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC || ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)) { return false; }
	const auto* Definition = ResolveSkillData(Handle, ActorInfo);
	if (!Definition) { return false; }
	if (Definition)
	{
		if (!Definition->HasValidSettings() || !IsA(Definition->AbilityClass.Get())) { return false; }
		for (const auto& Rule : Definition->StateRules)
		{
			if (Rule.bBlockActivation && Rule.StateTag.IsValid() && ASC->HasMatchingGameplayTag(Rule.StateTag)) { return false; }
		}
	}
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

void UNFGA_SkillBase::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	BindSkillDefinition(Spec);
	Super::OnGiveAbility(ActorInfo, Spec);
	BindCancellationTags();
}

void UNFGA_SkillBase::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	CancelLocalInput();
	AActor* NewAvatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	if (RegisteredAvatar.Get() != NewAvatar)
	{
		if (IsActive()) { EndAbility(Spec.Handle, ActorInfo, CurrentActivationInfo, true, true); }
		ClearActiveSlotUITag();
		ClearConfirmedTargetData();
	}
	RegisteredAvatar = NewAvatar;
	Super::OnAvatarSet(ActorInfo, Spec);
	BindCancellationTags();
}

void UNFGA_SkillBase::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	ClearActiveSlotUITag();
	UnbindCancellationTags();
	Super::OnRemoveAbility(ActorInfo, Spec);
	SkillData = nullptr;
}

void UNFGA_SkillBase::BindCancellationTags()
{
	UnbindCancellationTags();
	auto* ASC = GetAbilitySystemComponentFromActorInfo();
	RegisteredASC = ASC;
	if (!ASC) { return; }
	FGameplayTagContainer Tags = ActivationBlockedTags;
	Tags.AddTag(NFTag_Player::Player_State_Death);
	if (const auto* Data = GetSkillData())
	{
		for (const auto& Rule : Data->StateRules) { if (Rule.StateTag.IsValid()) { Tags.AddTag(Rule.StateTag); } }
	}
	CollectStateRestrictionTags(Tags);
	for (const auto& Tag : Tags)
	{
		CancellationDelegates.Add(Tag, ASC->RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &UNFGA_SkillBase::OnCancellationTagChanged));
	}
}

void UNFGA_SkillBase::UnbindCancellationTags()
{
	if (auto* ASC = RegisteredASC.Get())
	{
		for (const auto& Entry : CancellationDelegates)
		{
			ASC->RegisterGameplayTagEvent(Entry.Key, EGameplayTagEventType::NewOrRemoved).Remove(Entry.Value);
		}
	}
	CancellationDelegates.Empty();
	RegisteredASC.Reset();
}

void UNFGA_SkillBase::OnCancellationTagChanged(FGameplayTag Tag, int32 NewCount)
{
	if (NewCount <= 0) { return; }
	const auto* Data = GetSkillData();
	const auto Rules = Data ? Data->StateRules : TArray<FNF_SkillStateRule>();
	for (const auto& Rule : Rules)
	{
		if (!Rule.StateTag.IsValid() || Rule.StateTag != Tag) { continue; }
		if (Rule.bBlockActivation) { CancelLocalInput(); }
		if (Rule.bCancelRunning && IsActive() && (Rule.bForceCancel || CanBeCanceled()))
		{
			EndAbility(CurrentSpecHandle, GetCurrentActorInfo(), CurrentActivationInfo, true, true);
			break;
		}
	}
	if (ActivationBlockedTags.HasTagExact(Tag) || Tag == NFTag_Player::Player_State_Death)
	{
		CancelLocalInput();
		if (IsActive() && CanBeCanceled()) { CancelAbility(CurrentSpecHandle, GetCurrentActorInfo(), CurrentActivationInfo, true); }
	}
	HandleStateRestrictionChanged(Tag, NewCount);
}

bool UNFGA_SkillBase::ConfirmLocalInput(FGameplayAbilityTargetDataHandle& OutTargetData)
{
	OutTargetData.Clear(); return false;
}

void UNFGA_SkillBase::InitializeNativeSkillDefaults(UNF_SkillDataAsset* Data)
{
	check(Data);
	NativeSkillDefaults = Data;
	Data->AbilityClass = GetClass();
}

const UNF_SkillDataAsset* UNFGA_SkillBase::ResolveSkillData(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo) const
{
	const auto* Source = ActorInfo ? Cast<UNF_SkillDataAsset>(GetSourceObject(Handle, ActorInfo)) : nullptr;
	return Source ? Source : GetSkillData();
}

FGameplayAbilityTargetDataHandle UNFGA_SkillBase::MakeSkillTargetData(ENF_SkillTargetKind Kind,
	FVector Location, FVector AimDirection)
{
	FGameplayAbilityTargetDataHandle Result;
	FNF_SkillTargetData* Data = new FNF_SkillTargetData();
	Data->Kind = Kind;
	Data->Location = Location;
	Data->AimDirection = AimDirection.GetSafeNormal();
	Result.Add(Data);
	return Result;
}

bool UNFGA_SkillBase::ReadSkillTargetData(const FGameplayAbilityTargetDataHandle& TargetData,
	ENF_SkillTargetKind& Kind, FVector& Location, FVector& AimDirection)
{
	Kind = ENF_SkillTargetKind::None;
	Location = FVector::ZeroVector;
	AimDirection = FVector::ZeroVector;
	const FNF_SkillTargetData* Data = FNF_SkillTargetData::Get(TargetData);
	if (!Data) { return false; }
	Kind = Data->Kind;
	Location = Data->Location;
	AimDirection = Data->AimDirection;
	return true;
}
