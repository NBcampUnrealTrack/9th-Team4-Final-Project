#include "NF_AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "GAS/Tags/NFTag_Cooldown.h"
#include "GamePlay/Combat/Skill/NFGA_SkillBase.h"
#include "GamePlay/Combat/Skill/Active/NFGA_ActiveSkillBase.h"
#include "Project_NF.h"
#include "GAS/Attributes/NF_KeyHolderAttributeSet.h"
#include "GameplayEffectTypes.h"
#include "Engine/World.h"

UNF_AbilitySystemComponent::UNF_AbilitySystemComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

}

void UNF_AbilitySystemComponent::BeginPlay()
{
	Super::BeginPlay();
	
	if (!IsOwnerActorAuthoritative())
	{
		return;
	}
	
	OnActiveGameplayEffectAddedDelegateToSelf.AddUObject(this, &UNF_AbilitySystemComponent::OnGameplayEffectAdded);
	
	GetGameplayAttributeValueChangeDelegate(UNF_KeyHolderAttributeSet::GetCooldownReductionRateAttribute()).AddUObject(this, &UNF_AbilitySystemComponent::OnCooldownReductionRateChanged);
}

void UNF_AbilitySystemComponent::OnGameplayEffectAdded(UAbilitySystemComponent* TargetASC, const FGameplayEffectSpec& EffectSpec, FActiveGameplayEffectHandle ActiveHandle)
{
	if (!IsOwnerActorAuthoritative() || TargetASC != this || !ActiveHandle.IsValid())
	{
		return;
	}
	
	if (!EffectSpec.Def || EffectSpec.Def->DurationPolicy != EGameplayEffectDurationType::HasDuration || EffectSpec.GetDuration() <= 0.0f)
	{
		return;
	}
	
	FGameplayTagContainer GrantedTags;
	EffectSpec.GetAllGrantedTags(GrantedTags);
	
	if (!GrantedTags.HasTag(NFTag_Cooldown::Cooldown_Skill))
	{
		return;
	}
	
	bool bFoundAttribute = false;
	const float CooldownReductionRate = GetGameplayAttributeValue(
		UNF_KeyHolderAttributeSet::GetCooldownReductionRateAttribute(),
		bFoundAttribute);
	
	if (!bFoundAttribute || CooldownReductionRate <= 0.0f)
	{
		return;
	}
	
	const float ReductionRate = FMath::Clamp(CooldownReductionRate, 0.0f, 1.0f);
	const float BaseCooldown = EffectSpec.GetDuration();
	const float ReductionSeconds = BaseCooldown * ReductionRate;
	
	if (ReductionSeconds >= BaseCooldown)
	{
		RemoveActiveGameplayEffect(ActiveHandle);
		return;
	}
	
	const FString EffectName = GetNameSafe(EffectSpec.Def);
	
	ModifyActiveEffectStartTime(ActiveHandle, -ReductionSeconds);
}

void UNF_AbilitySystemComponent::OnCooldownReductionRateChanged(const FOnAttributeChangeData& Data)
{
	if (!IsOwnerActorAuthoritative())
	{
		return;
	}
	
	if (Data.OldValue > 0.0f || Data.NewValue <= 0.0f)
	{
		return;
	}
	
	const float ReductionRate = FMath::Clamp(Data.NewValue, 0.0f, 1.0f);
	
	FGameplayTagContainer CooldownTags;
	CooldownTags.AddTag(NFTag_Cooldown::Cooldown_Skill);
	
	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(CooldownTags);
	
	const TArray<FActiveGameplayEffectHandle> CooldownHandles = GetActiveEffects(Query);
	
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	
	for (const FActiveGameplayEffectHandle& Handle : CooldownHandles)
	{
		const FActiveGameplayEffect* ActiveEffect = GetActiveGameplayEffect(Handle);
		
		if (!ActiveEffect)
		{
			continue;
		}
		
		if (!ActiveEffect->Spec.Def || ActiveEffect->Spec.Def->DurationPolicy != EGameplayEffectDurationType::HasDuration)
		{
			continue;
		}
		
		const float BaseCooldown = ActiveEffect->Spec.GetDuration();
		
		if (BaseCooldown <= 0.0f)
		{
			continue;
		}
		
		const float RemainingCooldown = ActiveEffect->GetTimeRemaining(World->GetTimeSeconds());
		
		const float ReductionSeconds = BaseCooldown * ReductionRate;
		
		if (RemainingCooldown <= ReductionSeconds)
		{
			RemoveActiveGameplayEffect(Handle);
			continue;
		}
		
		const FString EffectName = GetNameSafe(ActiveEffect->Spec.Def);
		
		ModifyActiveEffectStartTime(Handle, -ReductionSeconds);
	}
}

void UNF_AbilitySystemComponent::AbilityLocalInputPressed(int32 InputID)
{
	if (FindSkillInputHandle(InputID).IsValid()) { PressSkillInput(InputID); return; }
	FGameplayAbilitySpecHandle ConfirmHandle;
	TArray<FGameplayAbilitySpecHandle> CancelHandles;
	for (const auto& Spec : GetActivatableAbilities())
	{
		const auto* Skill = Cast<UNFGA_SkillBase>(Spec.GetPrimaryInstance());
		if (!Skill || !Skill->ShouldActivateOnSecondPress()) { continue; }
		if (Spec.InputID == InputID) { ConfirmHandle = Spec.Handle; }
		else if (Skill->IsLocalInputHolding()) { CancelHandles.Add(Spec.Handle); }
	}
	// 취소 이벤트가 능력 목록을 변경할 수 있으므로 순회를 마친 다음 호출한다.
	for (const auto Handle : CancelHandles)
	{
		const auto* Spec = FindAbilitySpecFromHandle(Handle);
		if (auto* Skill = Spec ? Cast<UNFGA_SkillBase>(Spec->GetPrimaryInstance()) : nullptr) { Skill->CancelLocalInput(); }
	}
	if (ConfirmHandle.IsValid() && HandleSkillConfirmPress(ConfirmHandle)) { return; }
	Super::AbilityLocalInputPressed(InputID);
}

void UNF_AbilitySystemComponent::AbilityLocalInputReleased(int32 InputID)
{
	if (SkillInputs.Contains(InputID) || FindSkillInputHandle(InputID).IsValid())
	{
		ReleaseSkillInputByInputID(InputID);
		return;
	}
	for (const auto& Spec : GetActivatableAbilities())
	{
		const auto* Skill = Cast<UNFGA_SkillBase>(Spec.GetPrimaryInstance());
		if (Spec.InputID == InputID && Skill && Skill->ShouldActivateOnSecondPress()) { return; }
	}
	Super::AbilityLocalInputReleased(InputID);
}

FGameplayAbilitySpecHandle UNF_AbilitySystemComponent::FindSkillInputHandle(int32 InputID) const
{
	for (const auto& Spec : GetActivatableAbilities())
	{
		if (Spec.InputID == InputID && Cast<UNFGA_ActiveSkillBase>(Spec.GetPrimaryInstance())) { return Spec.Handle; }
	}
	return FGameplayAbilitySpecHandle();
}

bool UNF_AbilitySystemComponent::IsSkillInputCurrent(int32 InputID, const FSkillInputState& State) const
{
	const auto* Spec = FindAbilitySpecFromHandle(State.Handle);
	return State.Ability.IsValid() && Spec && Spec->InputID == InputID
		&& Spec->GetPrimaryInstance() == State.Ability.Get() && AbilityActorInfo.IsValid()
		&& AbilityActorInfo->IsLocallyControlled() && State.Avatar.Get() == GetAvatarActor();
}

bool UNF_AbilitySystemComponent::ActivateSkillInputTarget(const FSkillInputState& State, const FGameplayAbilityTargetDataHandle& TargetData)
{
	return TargetData.Num() > 0 ? RequestSkillActivationWithTarget(State.Handle, TargetData) : TryActivateAbility(State.Handle);
}

bool UNF_AbilitySystemComponent::PressSkillInput(int32 InputID)
{
	if (!AbilityActorInfo.IsValid() || !AbilityActorInfo->IsLocallyControlled()) { return false; }
	const auto Handle = FindSkillInputHandle(InputID);
	const auto* Spec = FindAbilitySpecFromHandle(Handle);
	auto* Ability = Spec ? Cast<UNFGA_ActiveSkillBase>(Spec->GetPrimaryInstance()) : nullptr;
	if (!Ability) { return false; }
	if (const auto* Existing = SkillInputs.Find(InputID); Existing && Existing->Handle != Handle) { CancelSkillInput(InputID); }
	FSkillInputState State;
	State.Handle = Handle; State.Ability = Ability; State.Avatar = GetAvatarActor();
	SkillInputs.Add(InputID, State);
	// GA owns the DA switch, local mouse input, target generation and execution request.
	const bool bHandled = Ability->HandleLocalSkillPressed();
	if (!bHandled && !Ability->IsActive() && !Ability->IsLocalInputHolding()) { SkillInputs.Remove(InputID); }
	return bHandled;
}

bool UNF_AbilitySystemComponent::ConfirmSkillInput(int32 InputID)
{
	const auto* State = SkillInputs.Find(InputID);
	if (!State || !IsSkillInputCurrent(InputID, *State)) { CancelSkillInput(InputID); return false; }
	TWeakObjectPtr<UNFGA_ActiveSkillBase> Ability = State->Ability;
	return Ability.IsValid() && Ability->ConfirmLocalSkillClick();
}

void UNF_AbilitySystemComponent::ReleaseSkillInputByInputID(int32 InputID)
{
	const auto* State = SkillInputs.Find(InputID);
	if (!State) { return; }
	if (!IsSkillInputCurrent(InputID, *State)) { CancelSkillInput(InputID); return; }
	if (State->Ability->IsLocalInputHolding()) { return; } // Mouse confirmation survives key release.
	const auto Handle = State->Handle;
	SkillInputs.Remove(InputID);
	ReleaseSkillInput(Handle);
}

void UNF_AbilitySystemComponent::CancelSkillInput(int32 InputID)
{
	FSkillInputState State;
	if (!SkillInputs.RemoveAndCopyValue(InputID, State)) { return; }
	const bool bWasAiming = State.Ability.IsValid() && State.Ability->IsLocalInputHolding();
	if (State.Ability.IsValid()) { State.Ability->CancelLocalInput(); }
	const auto* Spec = FindAbilitySpecFromHandle(State.Handle);
	if (!bWasAiming && Spec && State.Ability.IsValid() && Spec->GetPrimaryInstance() == State.Ability.Get()) { ReleaseSkillInput(State.Handle); }
}

void UNF_AbilitySystemComponent::CancelAllSkillInputs()
{
	TArray<int32> Keys;
	SkillInputs.GetKeys(Keys);
	for (int32 Key : Keys) { CancelSkillInput(Key); }
}

bool UNF_AbilitySystemComponent::ConfirmPendingSkillInput()
{
	for (const auto& Pair : SkillInputs)
	{
		if (IsSkillInputCurrent(Pair.Key, Pair.Value) && Pair.Value.Ability->IsLocalInputHolding())
		{
			const int32 Key = Pair.Key;
			ConfirmSkillInput(Key);
			return true;
		}
	}
	return false;
}

bool UNF_AbilitySystemComponent::CancelPendingSkillInput()
{
	TArray<int32> Keys;
	for (const auto& Pair : SkillInputs)
	{
		if (Pair.Value.Ability.IsValid() && Pair.Value.Ability->IsLocalInputHolding()) { Keys.Add(Pair.Key); }
	}
	for (int32 Key : Keys) { CancelSkillInput(Key); }
	return !Keys.IsEmpty();
}

void UNF_AbilitySystemComponent::InitAbilityActorInfo(AActor* InOwnerActor, AActor* InAvatarActor)
{
	if (GetAvatarActor() != InAvatarActor || GetOwnerActor() != InOwnerActor) { CancelAllSkillInputs(); }
	Super::InitAbilityActorInfo(InOwnerActor, InAvatarActor);
}

void UNF_AbilitySystemComponent::ClearActorInfo()
{
	CancelAllSkillInputs();
	Super::ClearActorInfo();
}

void UNF_AbilitySystemComponent::OnRemoveAbility(FGameplayAbilitySpec& AbilitySpec)
{
	TArray<int32> Keys;
	for (const auto& Pair : SkillInputs) { if (Pair.Value.Handle == AbilitySpec.Handle) { Keys.Add(Pair.Key); } }
	for (int32 Key : Keys) { CancelSkillInput(Key); }
	Super::OnRemoveAbility(AbilitySpec);
}

bool UNF_AbilitySystemComponent::HandleSkillConfirmPress(FGameplayAbilitySpecHandle Handle)
{
	const auto* Spec = FindAbilitySpecFromHandle(Handle);
	auto* Ability = Spec ? Cast<UNFGA_ActiveSkillBase>(Spec->GetPrimaryInstance()) : nullptr;
	return Ability ? PressSkillInput(Spec->InputID) : false;
}

bool UNF_AbilitySystemComponent::RequestSkillActivationWithTarget(FGameplayAbilitySpecHandle Handle,
                                                                  const FGameplayAbilityTargetDataHandle& TargetData)
{
	if (!FindAbilitySpecFromHandle(Handle))
	{
		return false;
	}
	if (IsOwnerActorAuthoritative())
	{
		return ActivateSkillWithTarget(Handle, TargetData);
	}
	if (!AbilityActorInfo.IsValid() || !AbilityActorInfo->IsLocallyControlled())
	{
		return false;
	}
	ServerActivateSkillWithTarget(Handle, TargetData);
	return true; // 요청을 전송했다는 의미. 실제 성공 여부는 서버가 결정한다.
}

void UNF_AbilitySystemComponent::ServerActivateSkillWithTarget_Implementation(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityTargetDataHandle& TargetData)
{
	FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
	const UGameplayAbility* Ability = Spec ? Spec->Ability.Get() : nullptr;
	if (!Ability || Ability->GetNetSecurityPolicy() == EGameplayAbilityNetSecurityPolicy::ServerOnly
		|| Ability->GetNetSecurityPolicy() == EGameplayAbilityNetSecurityPolicy::ServerOnlyExecution
		|| !ActivateSkillWithTarget(Handle, TargetData))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[Skill] Target activation rejected: ownership, policy, target or activation conditions."));
	}
}

bool UNF_AbilitySystemComponent::ActivateSkillWithTarget(FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityTargetDataHandle& TargetData)
{
	FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
	UNFGA_SkillBase* Skill = Spec ? Cast<UNFGA_SkillBase>(Spec->GetPrimaryInstance()) : nullptr;
	if (!IsOwnerActorAuthoritative() || !Skill || Spec->IsActive()
		|| Skill->GetNetExecutionPolicy() != EGameplayAbilityNetExecutionPolicy::ServerOnly
		|| !Skill->PrepareConfirmedTargetData(TargetData))
	{
		return false;
	}
	const bool bActivated = TryActivateAbility(Handle, false);
	if (!bActivated)
	{
		Skill->ClearConfirmedTargetData();
	}
	return bActivated;
}

void UNF_AbilitySystemComponent::ReleaseSkillInput(FGameplayAbilitySpecHandle Handle)
{
	if (IsOwnerActorAuthoritative())
	{
		FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
		if (auto* Skill = Spec ? Cast<UNFGA_SkillBase>(Spec->GetPrimaryInstance()) : nullptr) { Skill->ReleaseSkillInput(); }
	}
	else if (AbilityActorInfo.IsValid() && AbilityActorInfo->IsLocallyControlled()) { ServerReleaseSkillInput(Handle); }
}

void UNF_AbilitySystemComponent::ServerReleaseSkillInput_Implementation(FGameplayAbilitySpecHandle Handle)
{
	FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
	auto* Skill = Spec ? Cast<UNFGA_SkillBase>(Spec->GetPrimaryInstance()) : nullptr;
	if (Skill && Skill->GetNetSecurityPolicy() != EGameplayAbilityNetSecurityPolicy::ServerOnly
		&& Skill->GetNetSecurityPolicy() != EGameplayAbilityNetSecurityPolicy::ServerOnlyTermination) { Skill->ReleaseSkillInput(); }
}


