#include "GamePlay/Combat/Skill/Active/Utility/NFGA_TacticalSkills.h"
#include "Project_NF.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GAS/Data/NF_SkillGEDataAsset.h"
#include "GAS/Effects/NFGE_TacticalSkills.h"
#include "GAS/Manager/NF_GEManagerSubsystem.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GamePlay/Combat/Components/NF_TargetQueryComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_MeleeStunState.h"
#include "GamePlay/Combat/Skill/Execution/NF_ReconDrone.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "GamePlay/Combat/Skill/Execution/NF_TacticalTargeting.h"
#include "TimerManager.h"

UNFGA_TacticalSkillBase::UNFGA_TacticalSkillBase()
{
 GetMutableActiveDefaults().ExecutionMode = ENF_SkillExecutionMode::Timed;
 GetMutableActiveDefaults().ExecutionDuration = 5.f;
}
UNFGA_Stealth::UNFGA_Stealth() { Mode = ENF_TacticalSkill::Stealth; }
UNFGA_DamageReduction::UNFGA_DamageReduction() { Mode = ENF_TacticalSkill::DamageReduction; }
UNFGA_MeleeStun::UNFGA_MeleeStun()
{
 Mode = ENF_TacticalSkill::MeleeStun;
 GetMutableActiveDefaults().ExecutionMode = ENF_SkillExecutionMode::Instant;
 GetMutableActiveDefaults().ExecutionDuration = 0.f;
}
UNFGA_Drone::UNFGA_Drone()
{
 Mode = ENF_TacticalSkill::Drone;
 GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Search;
 GetMutableActiveDefaults().ExecutionDuration = 10.f;
 DroneClass = ANF_ReconDrone::StaticClass();
}
TSubclassOf<UGameplayEffect> UNFGA_TacticalSkillBase::ResolveEffect(const UObject* Context) const
{
 switch (Mode)
 {
 case ENF_TacticalSkill::Stealth: return UNF_GEManagerSubsystem::FindEffect(Context, &UNF_SkillGEDataAsset::StealthEffectClass);
 case ENF_TacticalSkill::DamageReduction: return UNF_GEManagerSubsystem::FindEffect(Context, &UNF_SkillGEDataAsset::DamageReductionEffectClass);
 case ENF_TacticalSkill::MeleeStun: return UNF_GEManagerSubsystem::FindEffect(Context, &UNF_SkillGEDataAsset::SkillStunnedEffectClass);
 default: return nullptr;
 }
}
bool UNFGA_TacticalSkillBase::HasValidSettings(const UObject* Context) const
{
 if (GetActiveSettings().ExecutionActorClass || GetActiveSettings().bRequiresConfirmedTargetData
  || !FMath::IsFinite(GetCastTime()) || GetCastTime() < 0
  || NetExecutionPolicy != EGameplayAbilityNetExecutionPolicy::ServerOnly) return false;
 if (Mode == ENF_TacticalSkill::MeleeStun)
 {
  if (GetSkillExecutionMode() != ENF_SkillExecutionMode::Instant || !FMath::IsFinite(MeleeRange) || MeleeRange <= 0
   || !FMath::IsFinite(MeleeHalfWidth) || MeleeHalfWidth <= 0 || !FMath::IsFinite(StunDuration) || StunDuration <= 0) return false;
 }
 else if (GetSkillExecutionMode() != ENF_SkillExecutionMode::Timed || !FMath::IsFinite(GetExecutionDuration()) || GetExecutionDuration() <= 0) return false;
 if (Mode == ENF_TacticalSkill::Drone)
  return DroneClass && !DroneOffset.ContainsNaN() && DroneClass->GetDefaultObject<ANF_ReconDrone>()->HasValidSettings();
 if (Mode == ENF_TacticalSkill::DamageReduction && (!FMath::IsFinite(ReductionRate) || ReductionRate < 0 || ReductionRate > 1)) return false;
 const auto Effect = ResolveEffect(Context);
 if (!Effect) return false;
 const auto* CDO = Effect->GetDefaultObject<UGameplayEffect>();
 const FGameplayTag Required = Mode == ENF_TacticalSkill::Stealth ? NFTacticalTags::Stealth.GetTag()
  : Mode == ENF_TacticalSkill::DamageReduction ? NFTacticalTags::DamageReduction.GetTag() : NFTag_BossCombat::State_Stunned.GetTag();
 return CDO->DurationPolicy == EGameplayEffectDurationType::HasDuration && CDO->GetGrantedTags().HasTagExact(Required);
}
bool UNFGA_TacticalSkillBase::CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* RelevantTags) const
{
 // Preserve the original gate order; diagnostics do not bypass or relax activation checks.
 const TCHAR* FailedStage = nullptr;
 if (!Info || !Info->AvatarActor.IsValid() || !Info->AbilitySystemComponent.IsValid()) { FailedStage = TEXT("ActorInfo/Avatar/ASC missing"); }
 else if (Mode == ENF_TacticalSkill::Drone && !Info->PlayerController.IsValid()) { FailedStage = TEXT("PlayerController missing"); }
 else if (!HasValidSettings(Info->AvatarActor.Get())) { FailedStage = TEXT("TacticalSettings invalid"); }
 else
 {
  FGameplayTagContainer LocalFailureTags;
  FGameplayTagContainer* FailureTags = RelevantTags ? RelevantTags : &LocalFailureTags;
  if (Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, FailureTags)) { return true; }
  FailedStage = TEXT("ParentConditions: DA/state/cooldown/cost/tags");
  if (Mode == ENF_TacticalSkill::Drone)
  {
   FGameplayTagContainer OwnedTags;
   Info->AbilitySystemComponent->GetOwnedGameplayTags(OwnedTags);
   const auto* Data = GetSkillData();
   UE_LOG(LogProject_NF, Warning, TEXT("[DroneActivation] Parent rejected DA=%s DAValid=%d FailureTags=[%s] OwnedTags=[%s]"),
    *GetPathNameSafe(Data), Data && Data->HasValidSettings(), *FailureTags->ToStringSimple(), *OwnedTags.ToStringSimple());
  }
 }
 if (Mode == ENF_TacticalSkill::Drone)
 {
  UE_LOG(LogProject_NF, Warning, TEXT("[DroneActivation] Rejected Stage=%s GA=%s Authority=%d Avatar=%s Controller=%s DroneClass=%s ExecutionActor=%s RequiresTarget=%d Mode=%d (Timed=%d) Duration=%.2f CastTime=%.2f NetPolicy=%d (ServerOnly=%d) Offset=%s"),
   FailedStage, *GetName(), Info && Info->IsNetAuthority(), *GetNameSafe(Info ? Info->AvatarActor.Get() : nullptr),
   *GetNameSafe(Info ? Info->PlayerController.Get() : nullptr), *GetPathNameSafe(DroneClass.Get()),
   *GetPathNameSafe(GetActiveSettings().ExecutionActorClass.Get()), GetActiveSettings().bRequiresConfirmedTargetData,
   static_cast<int32>(GetSkillExecutionMode()), static_cast<int32>(ENF_SkillExecutionMode::Timed), GetExecutionDuration(), GetCastTime(),
   static_cast<int32>(NetExecutionPolicy), static_cast<int32>(EGameplayAbilityNetExecutionPolicy::ServerOnly), *DroneOffset.ToString());
 }
 return false;
}
void UNFGA_TacticalSkillBase::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
 if (!Info || !Info->IsNetAuthority() || !HasValidSettings(Info->AvatarActor.Get()) || !CanContinueSkillExecution())
 { EndAbility(Handle, Info, Activation, true, true); return; }
 OriginalAvatar = Info->AvatarActor;
 StartChargeVisual();
 if (GetCastTime() > 0) GetWorld()->GetTimerManager().SetTimer(CastTimer, this, &ThisClass::ExecuteTactical, GetCastTime(), false);
 else ExecuteTactical();
}
void UNFGA_TacticalSkillBase::ExecuteTactical()
{
 if (!IsActive()) return;
 AActor* Avatar = OriginalAvatar.Get();
 auto* ASC = GetAbilitySystemComponentFromActorInfo();
 if (!IsValid(Avatar) || Avatar->IsActorBeingDestroyed() || Avatar != GetAvatarActorFromActorInfo() || !ASC
  || !CanContinueSkillExecution() || !HasValidSettings(Avatar))
 { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 if (Mode == ENF_TacticalSkill::Drone)
 {
  const FVector Location = Avatar->GetActorLocation() + Avatar->GetActorRotation().RotateVector(DroneOffset);
  const FTransform Transform(Avatar->GetActorRotation(), Location);
  auto* SpawnedDrone = GetWorld()->SpawnActorDeferred<ANF_ReconDrone>(DroneClass, Transform,
   CurrentActorInfo->PlayerController.Get(), Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
  // Store before BP BeginPlay so a synchronous cancellation can clean up the actor.
  Drone = SpawnedDrone;
  if (!IsValid(SpawnedDrone)) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
  SpawnedDrone->FinishSpawning(Transform);
  if (!IsActive()) { if (IsValid(SpawnedDrone)) SpawnedDrone->Destroy(); return; }
  if (!IsValid(Drone) || Drone->IsActorBeingDestroyed()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 }
 if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
 { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 if (!IsActive()) return;
 if (Mode == ENF_TacticalSkill::MeleeStun)
 {
  FNF_TargetQuerySettings Query;
  Query.Shape.Shape = ENF_AreaDamageShape::Box;
  Query.Shape.BoxHalfExtent = FVector(MeleeRange * .5f, MeleeHalfWidth, MeleeHalfWidth);
  Query.ObjectChannels = {ECC_Pawn}; Query.bRequireLineOfSight = false; Query.bSortByDistance = true;
  FVector Eyes; FRotator Aim; Avatar->GetActorEyesViewPoint(Eyes, Aim);
  const FTransform Transform(Aim, Eyes + Aim.Vector() * (MeleeRange * .5f));
  TArray<FNF_TargetQueryResult> Results;
  UNF_TargetQueryComponent::Query(GetWorld(), Avatar, Avatar, Transform, Query, FNF_AreaDamageTargetFilter(), Results);
  for (const auto& Result : Results)
  {
   if (auto* Target = Cast<ACharacter>(Result.Target); Target && NFIsTacticalEnemy(Avatar, Target))
   {
    FHitResult Obstacle; FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(NF_MeleeStun), false, Avatar);
    if (GetWorld()->LineTraceSingleByChannel(Obstacle, Eyes, Target->GetActorLocation(), ECC_Visibility, TraceParams)
     && Obstacle.GetActor() != Target) continue;
    if (ANF_MeleeStunState::Apply(Avatar, Target, ResolveEffect(Avatar), StunDuration)) break;
   }
  }
  EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false); return;
 }
 if (Mode == ENF_TacticalSkill::Drone)
 {
  if (!IsValid(Drone) || !Drone->InitializeDrone(Avatar, CurrentActorInfo->PlayerController.Get(), GetExecutionDuration()))
  { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 }
 else
 {
  auto Spec = ASC->MakeOutgoingSpec(ResolveEffect(Avatar), GetAbilityLevel(), MakeEffectContext(CurrentSpecHandle, CurrentActorInfo));
  if (!Spec.IsValid()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
  Spec.Data->SetSetByCallerMagnitude(NFTacticalTags::Duration, GetExecutionDuration());
  Spec.Data->SetDuration(GetExecutionDuration(), true);
  if (Mode == ENF_TacticalSkill::DamageReduction) Spec.Data->SetSetByCallerMagnitude(NFTacticalTags::ReductionAmount, ReductionRate);
  // Production damage/minimap read the avatar ASC, even when a test GA lives on another ASC.
  auto* Receiver = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Avatar);
  if (!Receiver) Receiver = ASC;
  AppliedASC = Receiver;
  const auto EffectHandle = ASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, Receiver);
  if (!IsActive()) { Receiver->RemoveActiveGameplayEffect(EffectHandle); return; }
  AppliedEffect = EffectHandle;
  if (!AppliedEffect.IsValid()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 }
 EndsAt = GetWorld()->GetTimeSeconds() + GetExecutionDuration();
 GetWorld()->GetTimerManager().SetTimer(LifetimeTimer, this, &ThisClass::CheckLifetime, .05f, true);
}
void UNFGA_TacticalSkillBase::CheckLifetime()
{
 if (!IsActive()) return;
 const bool bInvalid = !OriginalAvatar.IsValid() || OriginalAvatar->IsActorBeingDestroyed()
  || OriginalAvatar.Get() != GetAvatarActorFromActorInfo() || !CanContinueSkillExecution()
  || (Mode == ENF_TacticalSkill::Drone ? !IsValid(Drone) || Drone->IsActorBeingDestroyed()
   : !AppliedASC.IsValid() || !AppliedASC->GetActiveGameplayEffect(AppliedEffect));
 if (bInvalid || GetWorld()->GetTimeSeconds() >= EndsAt) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bInvalid);
}
void UNFGA_TacticalSkillBase::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled)
{
 if (!IsEndAbilityValid(Handle, Info)) return;
 if (ScopeLockCount > 0) { Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled); return; }
 if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(CastTimer); GetWorld()->GetTimerManager().ClearTimer(LifetimeTimer); }
 if (AppliedASC.IsValid() && AppliedEffect.IsValid()) AppliedASC->RemoveActiveGameplayEffect(AppliedEffect);
 AppliedEffect = FActiveGameplayEffectHandle(); AppliedASC.Reset();
 if (IsValid(Drone)) Drone->Destroy();
 Drone = nullptr; OriginalAvatar.Reset();
 Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled);
}
