#include "GamePlay/Combat/Skill/Active/Utility/NFGA_MeleeStun.h"
#include "GamePlay/Combat/Components/NF_TeamBarrierComponent.h"
#include "Project_NF.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/Character.h"
#include "Player/State/NF_PlayerState.h"
#include "GAS/Data/NF_SkillGEDataAsset.h"
#include "GAS/Manager/NF_GEManagerSubsystem.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GamePlay/Combat/Components/NF_TargetQueryComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_MeleeStunState.h"
#include "GamePlay/Combat/Skill/Execution/NF_TacticalTargeting.h"

UNFGA_MeleeStun::UNFGA_MeleeStun()
{
 GetMutableActiveDefaults().ExecutionMode = ENF_SkillExecutionMode::Instant;
 GetMutableActiveDefaults().ExecutionDuration = 0.f;
}

TSubclassOf<UGameplayEffect> UNFGA_MeleeStun::ResolveEffect(const UObject* Context) const
{
 return UNF_GEManagerSubsystem::FindEffect(Context, &UNF_SkillGEDataAsset::SkillStunnedEffectClass);
}
bool UNFGA_MeleeStun::HasValidSettings(const UObject* Context, const TCHAR** FailureReason) const
{
 if (FailureReason) *FailureReason = TEXT("None");
 const auto Reject = [FailureReason](const TCHAR* Reason)
 {
  if (FailureReason) *FailureReason = Reason;
  return false;
 };
 if (GetActiveSettings().ExecutionActorClass) return Reject(TEXT("ExecutionActorClass must be None"));
 if (GetActiveSettings().bRequiresConfirmedTargetData) return Reject(TEXT("RequiresConfirmedTargetData must be false"));
 if (!FMath::IsFinite(GetCastTime()) || GetCastTime() < 0) return Reject(TEXT("Invalid CastTime"));
 if (NetExecutionPolicy != EGameplayAbilityNetExecutionPolicy::ServerOnly) return Reject(TEXT("Net policy must be ServerOnly"));
 if (GetSkillExecutionMode() != ENF_SkillExecutionMode::Instant) return Reject(TEXT("ExecutionMode must be Instant"));
 if (!FMath::IsFinite(MeleeRange) || MeleeRange <= 0) return Reject(TEXT("Invalid MeleeRange"));
 if (!FMath::IsFinite(MeleeHalfWidth) || MeleeHalfWidth <= 0) return Reject(TEXT("Invalid MeleeHalfWidth"));
 if (!FMath::IsFinite(StunDuration) || StunDuration <= 0) return Reject(TEXT("Invalid StunDuration"));
 const auto Effect = ResolveEffect(Context);
 if (!Effect) return Reject(TEXT("GE Manager SkillStunnedEffectClass missing"));
 const auto* CDO = Effect->GetDefaultObject<UGameplayEffect>();
 if (CDO->DurationPolicy != EGameplayEffectDurationType::HasDuration) return Reject(TEXT("Stun GE must have duration"));
 if (!CDO->GetGrantedTags().HasTagExact(NFTag_BossCombat::State_Stunned.GetTag())) return Reject(TEXT("Stun GE must grant State.Stunned"));
 return true;
}
bool UNFGA_MeleeStun::CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* RelevantTags) const
{
 const TCHAR* Reason = TEXT("ActorInfo/Avatar/ASC missing");
 if (Info && Info->AvatarActor.IsValid() && Info->AbilitySystemComponent.IsValid()
  && HasValidSettings(Info->AvatarActor.Get(), &Reason))
 {
  FGameplayTagContainer LocalFailureTags;
  auto* FailureTags = RelevantTags ? RelevantTags : &LocalFailureTags;
  if (Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, FailureTags)) return true;
  FGameplayTagContainer OwnedTags;
  Info->AbilitySystemComponent->GetOwnedGameplayTags(OwnedTags);
  UE_LOG(LogProject_NF, Warning, TEXT("[MeleeStun] ActivationRejected GA=%s Avatar=%s Authority=%d Reason=ParentConditions FailureTags=[%s] OwnedTags=[%s]"),
   *GetName(), *GetNameSafe(Info->AvatarActor.Get()), Info->IsNetAuthority(), *FailureTags->ToStringSimple(), *OwnedTags.ToStringSimple());
  return false;
 }
 UE_LOG(LogProject_NF, Warning, TEXT("[MeleeStun] ActivationRejected GA=%s Avatar=%s Authority=%d Reason=%s"),
  *GetName(), *GetNameSafe(Info ? Info->AvatarActor.Get() : nullptr), Info && Info->IsNetAuthority(), Reason);
 return false;
}
void UNFGA_MeleeStun::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
 UE_LOG(LogProject_NF, Log, TEXT("[MeleeStun] Activate GA=%s Avatar=%s Authority=%d CastTime=%.2f"),
  *GetName(), *GetNameSafe(Info ? Info->AvatarActor.Get() : nullptr), Info && Info->IsNetAuthority(), GetCastTime());
 if (!Info || !Info->IsNetAuthority() || !HasValidSettings(Info->AvatarActor.Get()) || !CanContinueSkillExecution())
 {
  UE_LOG(LogProject_NF, Warning, TEXT("[MeleeStun] Activate canceled: authority/settings/continuation check failed"));
  EndAbility(Handle, Info, Activation, true, true); return;
 }
 OriginalAvatar = Info->AvatarActor;

 StartChargeVisual();
 if (GetCastTime() > 0) GetWorld()->GetTimerManager().SetTimer(CastTimer, this, &ThisClass::ExecuteSkill, GetCastTime(), false);
 else ExecuteSkill();
}
void UNFGA_MeleeStun::ExecuteSkill()
{
	if (DeferExecutionForCastMontage(FSimpleDelegate::CreateUObject(this, &ThisClass::ExecuteSkill))) { return; }
 if (!IsActive()) return;
 AActor* Avatar = OriginalAvatar.Get();
 auto* ASC = GetAbilitySystemComponentFromActorInfo();
 if (!IsValid(Avatar) || Avatar->IsActorBeingDestroyed() || Avatar != GetAvatarActorFromActorInfo() || !ASC
  || !CanContinueSkillExecution() || !HasValidSettings(Avatar))
 {
  UE_LOG(LogProject_NF, Warning, TEXT("[MeleeStun] Execute canceled: avatar/ASC/settings/continuation check failed Avatar=%s"), *GetNameSafe(Avatar));
  EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return;
 }
 if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
 {
  UE_LOG(LogProject_NF, Warning, TEXT("[MeleeStun] Commit failed (cost/cooldown) Avatar=%s"), *GetNameSafe(Avatar));
  EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return;
 }
 if (!IsActive()) return;

 FNF_TargetQuerySettings Query;
 Query.Shape.Shape = ENF_AreaDamageShape::Box;
 Query.Shape.BoxHalfExtent = FVector(MeleeRange * .5f, MeleeHalfWidth, MeleeHalfWidth);
 Query.ObjectChannels = {ECC_Pawn}; Query.bRequireLineOfSight = false; Query.bSortByDistance = true;
 FVector Eyes; FRotator Aim; Avatar->GetActorEyesViewPoint(Eyes, Aim);
 const FTransform Transform(Aim, Eyes + Aim.Vector() * (MeleeRange * .5f));
 TArray<FNF_TargetQueryResult> Results;
 UNF_TargetQueryComponent::Query(GetWorld(), Avatar, Avatar, Transform, Query, FNF_AreaDamageTargetFilter(), Results);
 const auto* SourcePawn = Cast<APawn>(Avatar);
 const auto* SourceState = SourcePawn ? SourcePawn->GetPlayerState<ANF_PlayerState>() : nullptr;
 UE_LOG(LogProject_NF, Log, TEXT("[MeleeStun] Query Avatar=%s SourceTeam=%d Eyes=%s Aim=%s Center=%s Range=%.1f HalfWidth=%.1f Candidates=%d"),
  *GetNameSafe(Avatar), SourceState ? SourceState->NF_TeamID : INDEX_NONE,
  *Eyes.ToString(), *Aim.ToString(), *Transform.GetLocation().ToString(), MeleeRange, MeleeHalfWidth, Results.Num());
 bool bApplied = false;
 for (const auto& Result : Results)
 {
  auto* Target = Cast<ACharacter>(Result.Target);
  if (!Target)
  {
   UE_LOG(LogProject_NF, Log, TEXT("[MeleeStun] Skip Target=%s Reason=NotCharacter"), *GetNameSafe(Result.Target));
   continue;
  }
  if (!NFIsTacticalEnemy(Avatar, Target))
  {
   const auto* State = Target->GetPlayerState<ANF_PlayerState>();
   UE_LOG(LogProject_NF, Log, TEXT("[MeleeStun] Skip Target=%s TargetTeam=%d Reason=NotEnemy (ally or unresolved team)"),
    *GetNameSafe(Target), State ? State->NF_TeamID : INDEX_NONE);
   continue;
  }
  {
   FHitResult Obstacle; FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(NF_MeleeStun), false, Avatar);
   UNF_TeamBarrierComponent::AddFriendlyBarriersToQuery(Avatar, TraceParams);
   if (GetWorld()->LineTraceSingleByChannel(Obstacle, Eyes, Target->GetActorLocation(), ECC_Visibility, TraceParams)
    && Obstacle.GetActor() != Target)
   {
    UE_LOG(LogProject_NF, Log, TEXT("[MeleeStun] Skip Target=%s Reason=Obstacle Blocker=%s"), *GetNameSafe(Target), *GetNameSafe(Obstacle.GetActor()));
    continue;
   }
   bApplied = ANF_MeleeStunState::Apply(Avatar, Target, ResolveEffect(Avatar), StunDuration);
   UE_LOG(LogProject_NF, Log, TEXT("[MeleeStun] Apply Target=%s Success=%d Duration=%.2f"), *GetNameSafe(Target), bApplied, StunDuration);
   if (bApplied) break;
  }
 }
 UE_LOG(LogProject_NF, Log, TEXT("[MeleeStun] QueryFinished Avatar=%s StunApplied=%d"), *GetNameSafe(Avatar), bApplied);
 EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false); return;

}
void UNFGA_MeleeStun::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled)
{
 if (!IsEndAbilityValid(Handle, Info)) return;
 if (ScopeLockCount > 0) { Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled); return; }
 UE_LOG(LogProject_NF, Log, TEXT("[MeleeStun] End GA=%s Avatar=%s Canceled=%d"), *GetName(), *GetNameSafe(OriginalAvatar.Get()), bCancelled);
 if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(CastTimer); }
 OriginalAvatar.Reset();
 Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled);
}
