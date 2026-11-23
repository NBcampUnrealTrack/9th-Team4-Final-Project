#include "GamePlay/Combat/Skill/Active/Utility/NFGA_DamageReduction.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "AbilitySystemGlobals.h"
#include "GAS/Data/NF_SkillGEDataAsset.h"
#include "GAS/Effects/NFGE_TacticalSkills.h"
#include "GAS/Manager/NF_GEManagerSubsystem.h"

UNFGA_DamageReduction::UNFGA_DamageReduction()
{
 GetMutableActiveDefaults().ExecutionMode = ENF_SkillExecutionMode::Timed;
 GetMutableActiveDefaults().ExecutionDuration = 5.f;
}

TSubclassOf<UGameplayEffect> UNFGA_DamageReduction::ResolveEffect(const UObject* Context) const
{
 return UNF_GEManagerSubsystem::FindEffect(Context, &UNF_SkillGEDataAsset::DamageReductionEffectClass);
}
bool UNFGA_DamageReduction::HasValidSettings(const UObject* Context) const
{
 if (GetActiveSettings().ExecutionActorClass || GetActiveSettings().bRequiresConfirmedTargetData
  || !FMath::IsFinite(GetCastTime()) || GetCastTime() < 0
  || NetExecutionPolicy != EGameplayAbilityNetExecutionPolicy::ServerOnly) return false;
 if (GetSkillExecutionMode() != ENF_SkillExecutionMode::Timed || !FMath::IsFinite(GetExecutionDuration()) || GetExecutionDuration() <= 0) return false;
 if (!FMath::IsFinite(ReductionRate) || ReductionRate < 0 || ReductionRate > 1) return false;
 const auto Effect = ResolveEffect(Context);
 if (!Effect) return false;
 const auto* CDO = Effect->GetDefaultObject<UGameplayEffect>();
 return CDO->DurationPolicy == EGameplayEffectDurationType::HasDuration && CDO->GetGrantedTags().HasTagExact(NFTacticalTags::DamageReduction.GetTag());
}
bool UNFGA_DamageReduction::CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* RelevantTags) const
{
 return Info && Info->AvatarActor.IsValid() && Info->AbilitySystemComponent.IsValid()
  && HasValidSettings(Info->AvatarActor.Get()) && Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, RelevantTags);
}
void UNFGA_DamageReduction::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
 if (!Info || !Info->IsNetAuthority() || !HasValidSettings(Info->AvatarActor.Get()) || !CanContinueSkillExecution())
 { EndAbility(Handle, Info, Activation, true, true); return; }
 OriginalAvatar = Info->AvatarActor;

 StartChargeVisual();
 if (GetCastTime() > 0) GetWorld()->GetTimerManager().SetTimer(CastTimer, this, &ThisClass::ExecuteSkill, GetCastTime(), false);
 else ExecuteSkill();
}
void UNFGA_DamageReduction::ExecuteSkill()
{
	if (DeferExecutionForCastMontage(FSimpleDelegate::CreateUObject(this, &ThisClass::ExecuteSkill))) { return; }
 if (!IsActive()) return;
 AActor* Avatar = OriginalAvatar.Get();
 auto* ASC = GetAbilitySystemComponentFromActorInfo();
 if (!IsValid(Avatar) || Avatar->IsActorBeingDestroyed() || Avatar != GetAvatarActorFromActorInfo() || !ASC
  || !CanContinueSkillExecution() || !HasValidSettings(Avatar))
 { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
 { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 if (!IsActive()) return;

 auto Spec = ASC->MakeOutgoingSpec(ResolveEffect(Avatar), GetAbilityLevel(), MakeEffectContext(CurrentSpecHandle, CurrentActorInfo));
 if (!Spec.IsValid()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 Spec.Data->SetSetByCallerMagnitude(NFTacticalTags::Duration, GetExecutionDuration());
 Spec.Data->SetDuration(GetExecutionDuration(), true);
 Spec.Data->SetSetByCallerMagnitude(NFTacticalTags::ReductionAmount, ReductionRate);
 // Production damage/minimap read the avatar ASC, even when a test GA lives on another ASC.
 auto* Receiver = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar);
 if (!Receiver) Receiver = ASC;
 AppliedASC = Receiver;
 const auto EffectHandle = ASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, Receiver);
 if (!IsActive()) { Receiver->RemoveActiveGameplayEffect(EffectHandle); return; }
 AppliedEffect = EffectHandle;
 if (!AppliedEffect.IsValid()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }

 EndsAt = GetWorld()->GetTimeSeconds() + GetExecutionDuration();
 GetWorld()->GetTimerManager().SetTimer(LifetimeTimer, this, &ThisClass::CheckLifetime, .05f, true);

}
void UNFGA_DamageReduction::CheckLifetime()
{
 if (!IsActive()) return;
 const bool bInvalid = !OriginalAvatar.IsValid() || OriginalAvatar->IsActorBeingDestroyed()
  || OriginalAvatar.Get() != GetAvatarActorFromActorInfo() || !CanContinueSkillExecution()
  || (!AppliedASC.IsValid() || !AppliedASC->GetActiveGameplayEffect(AppliedEffect));
 if (bInvalid || GetWorld()->GetTimeSeconds() >= EndsAt) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bInvalid);
}
void UNFGA_DamageReduction::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled)
{
 if (!IsEndAbilityValid(Handle, Info)) return;
 if (ScopeLockCount > 0) { Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled); return; }
 if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(CastTimer); GetWorld()->GetTimerManager().ClearTimer(LifetimeTimer); }
 if (AppliedASC.IsValid() && AppliedEffect.IsValid()) AppliedASC->RemoveActiveGameplayEffect(AppliedEffect);
 AppliedEffect = FActiveGameplayEffectHandle(); AppliedASC.Reset();
 OriginalAvatar.Reset();
 Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled);
}
