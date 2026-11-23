#include "GamePlay/Combat/Skill/Active/Utility/NFGA_Drone.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Project_NF.h"
#include "GameFramework/PlayerController.h"
#include "GamePlay/Combat/Skill/Execution/NF_ReconDrone.h"
#include "GamePlay/Combat/Components/NF_GroundTargetingComponent.h"
#include "GAS/Foundation/NF_SkillTargetData.h"

UNFGA_Drone::UNFGA_Drone()
{
 GetMutableActiveDefaults().ExecutionMode = ENF_SkillExecutionMode::Timed;
 GetMutableActiveDefaults().ExecutionDuration = 10.f;
 GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Search;
 GetMutableActiveDefaults().bActivateOnInputRelease = true;
 GetMutableActiveDefaults().bRequiresConfirmedTargetData = true;
 DroneClass = ANF_ReconDrone::StaticClass();
}

bool UNFGA_Drone::GetSkillPreviewData_Implementation(AActor* SourceAvatar, FNF_SkillPreviewData& OutData) const
{
 OutData = FNF_SkillPreviewData();
 if (!IsValid(SourceAvatar) || !DroneClass || !FMath::IsFinite(MaxTargetDistance) || MaxTargetDistance < 100.f
  || !FMath::IsFinite(GroundSearchDepth) || GroundSearchDepth < 100.f) return false;
 OutData.TargetRange = MaxTargetDistance;
 OutData.GroundSearchDepth = GroundSearchDepth;
 OutData.DisplayRadius = DroneClass->GetDefaultObject<ANF_ReconDrone>()->GetDetectionRadius();
 return FMath::IsFinite(OutData.DisplayRadius) && OutData.DisplayRadius > 0.f;
}

bool UNFGA_Drone::BuildConfirmedTargetData_Implementation(FGameplayAbilityTargetDataHandle& OutTargetData) const
{
 OutTargetData.Clear();
 FNF_SkillPreviewData Preview;
 FHitResult Hit;
 FVector Direction;
 AActor* Avatar = GetAvatarActorFromActorInfo();
 if (!GetSkillPreviewData(Avatar, Preview)
  || !UNF_GroundTargetingComponent::CalculateGroundTarget(Avatar, MaxTargetDistance, GroundSearchDepth, Hit, Direction)) return false;
 OutTargetData = MakeSkillTargetData(ENF_SkillTargetKind::GroundPoint, Hit.ImpactPoint, Direction);
 return true;
}

bool UNFGA_Drone::ValidateConfirmedTargetData_Implementation(const FGameplayAbilityTargetDataHandle& TargetData) const
{
 const auto* Target = FNF_SkillTargetData::Get(TargetData);
 FNF_SkillPreviewData Preview;
 AActor* Avatar = GetAvatarActorFromActorInfo();
 return Target && Target->Kind == ENF_SkillTargetKind::GroundPoint
  && Super::ValidateConfirmedTargetData_Implementation(TargetData)
  && GetSkillPreviewData_Implementation(Avatar, Preview)
  && UNF_GroundTargetingComponent::ValidateGroundTarget(Avatar, Target->Location, MaxTargetDistance, GroundSearchDepth);
}
bool UNFGA_Drone::HasValidSettings(const UObject* Context) const
{
 if (GetActiveSettings().ExecutionActorClass
  || !FMath::IsFinite(GetCastTime()) || GetCastTime() < 0
  || NetExecutionPolicy != EGameplayAbilityNetExecutionPolicy::ServerOnly) return false;
 if (GetSkillExecutionMode() != ENF_SkillExecutionMode::Timed || !FMath::IsFinite(GetExecutionDuration()) || GetExecutionDuration() <= 0) return false;
 return DroneClass && !DroneOffset.ContainsNaN() && DroneClass->GetDefaultObject<ANF_ReconDrone>()->HasValidSettings();
}
bool UNFGA_Drone::CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* RelevantTags) const
{
 // Preserve the original gate order; diagnostics do not bypass or relax activation checks.
 const TCHAR* FailedStage = nullptr;
 if (!Info || !Info->AvatarActor.IsValid() || !Info->AbilitySystemComponent.IsValid()) { FailedStage = TEXT("ActorInfo/Avatar/ASC missing"); }
 else if (!Info->PlayerController.IsValid()) { FailedStage = TEXT("PlayerController missing"); }
 else if (!HasValidSettings(Info->AvatarActor.Get())) { FailedStage = TEXT("DroneSettings invalid"); }
 else
 {
  FGameplayTagContainer LocalFailureTags;
  FGameplayTagContainer* FailureTags = RelevantTags ? RelevantTags : &LocalFailureTags;
  if (Super::CanActivateAbility(Handle, Info, SourceTags, TargetTags, FailureTags)) { return true; }
  FailedStage = TEXT("ParentConditions: DA/state/cooldown/cost/tags");

  FGameplayTagContainer OwnedTags;
  Info->AbilitySystemComponent->GetOwnedGameplayTags(OwnedTags);
  const auto* Data = GetSkillData();
  UE_LOG(LogProject_NF, Warning, TEXT("[DroneActivation] Parent rejected DA=%s DAValid=%d FailureTags=[%s] OwnedTags=[%s]"),
   *GetPathNameSafe(Data), Data && Data->HasValidSettings(), *FailureTags->ToStringSimple(), *OwnedTags.ToStringSimple());
 }

 UE_LOG(LogProject_NF, Warning, TEXT("[DroneActivation] Rejected Stage=%s GA=%s Authority=%d Avatar=%s Controller=%s DroneClass=%s ExecutionActor=%s RequiresTarget=%d Mode=%d (Timed=%d) Duration=%.2f CastTime=%.2f NetPolicy=%d (ServerOnly=%d) Offset=%s"),
   FailedStage, *GetName(), Info && Info->IsNetAuthority(), *GetNameSafe(Info ? Info->AvatarActor.Get() : nullptr),
   *GetNameSafe(Info ? Info->PlayerController.Get() : nullptr), *GetPathNameSafe(DroneClass.Get()),
   *GetPathNameSafe(GetActiveSettings().ExecutionActorClass.Get()), GetActiveSettings().bRequiresConfirmedTargetData,
   static_cast<int32>(GetSkillExecutionMode()), static_cast<int32>(ENF_SkillExecutionMode::Timed), GetExecutionDuration(), GetCastTime(),
   static_cast<int32>(NetExecutionPolicy), static_cast<int32>(EGameplayAbilityNetExecutionPolicy::ServerOnly), *DroneOffset.ToString());
 return false;
}
void UNFGA_Drone::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 FGameplayAbilityActivationInfo Activation, const FGameplayEventData* Event)
{
 if (!Info || !Info->IsNetAuthority() || !HasValidSettings(Info->AvatarActor.Get()) || !CanContinueSkillExecution())
 { EndAbility(Handle, Info, Activation, true, true); return; }
 OriginalAvatar = Info->AvatarActor;
 if (!ValidateConfirmedTargetData(GetConfirmedTargetData()))
 {
  UE_LOG(LogProject_NF, Warning, TEXT("[DroneActivation] Confirmed ground target missing or invalid."));
  EndAbility(Handle, Info, Activation, true, true); return;
 }
 StartChargeVisual();
 if (GetCastTime() > 0) GetWorld()->GetTimerManager().SetTimer(CastTimer, this, &ThisClass::ExecuteSkill, GetCastTime(), false);
 else ExecuteSkill();
}
void UNFGA_Drone::ExecuteSkill()
{
	if (DeferExecutionForCastMontage(FSimpleDelegate::CreateUObject(this, &ThisClass::ExecuteSkill))) { return; }
 if (!IsActive()) return;
 AActor* Avatar = OriginalAvatar.Get();
 auto* ASC = GetAbilitySystemComponentFromActorInfo();
 if (!IsValid(Avatar) || Avatar->IsActorBeingDestroyed() || Avatar != GetAvatarActorFromActorInfo() || !ASC
  || !CanContinueSkillExecution() || !HasValidSettings(Avatar))
 { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }

 const auto* Target = FNF_SkillTargetData::Get(GetConfirmedTargetData());
 if (!Target || Target->Kind != ENF_SkillTargetKind::GroundPoint || !ValidateConfirmedTargetData(GetConfirmedTargetData()))
 {
  UE_LOG(LogProject_NF, Warning, TEXT("[DroneActivation] Deployment target invalid after cast."));
  EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return;
 }
 const FRotator Rotation(0.f, FVector(Target->AimDirection).Rotation().Yaw, 0.f);
 const FVector Location = FVector(Target->Location) + Rotation.RotateVector(DroneOffset);
 const FTransform Transform(Rotation, Location);
 auto* SpawnedDrone = GetWorld()->SpawnActorDeferred<ANF_ReconDrone>(DroneClass, Transform,
  CurrentActorInfo->PlayerController.Get(), Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
 // Store before BP BeginPlay so a synchronous cancellation can clean up the actor.
 Drone = SpawnedDrone;
 if (!IsValid(SpawnedDrone)) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 SpawnedDrone->FinishSpawning(Transform);
 if (!IsActive()) { if (IsValid(SpawnedDrone)) SpawnedDrone->Destroy(); return; }
 if (!IsValid(Drone) || Drone->IsActorBeingDestroyed()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
 { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }
 if (!IsActive()) return;

 if (!IsValid(Drone) || !Drone->InitializeDrone(Avatar, CurrentActorInfo->PlayerController.Get(), GetExecutionDuration()))
 { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return; }

 EndsAt = GetWorld()->GetTimeSeconds() + GetExecutionDuration();
 GetWorld()->GetTimerManager().SetTimer(LifetimeTimer, this, &ThisClass::CheckLifetime, .05f, true);

}
void UNFGA_Drone::CheckLifetime()
{
 if (!IsActive()) return;
 const bool bInvalid = !OriginalAvatar.IsValid() || OriginalAvatar->IsActorBeingDestroyed()
  || OriginalAvatar.Get() != GetAvatarActorFromActorInfo() || !CanContinueSkillExecution()
  || (!IsValid(Drone) || Drone->IsActorBeingDestroyed());
 if (bInvalid || GetWorld()->GetTimeSeconds() >= EndsAt) EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, bInvalid);
}
void UNFGA_Drone::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* Info,
 FGameplayAbilityActivationInfo Activation, bool bReplicate, bool bCancelled)
{
 if (!IsEndAbilityValid(Handle, Info)) return;
 if (ScopeLockCount > 0) { Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled); return; }
 if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(CastTimer); GetWorld()->GetTimerManager().ClearTimer(LifetimeTimer); }
 if (IsValid(Drone)) Drone->Destroy();
 Drone = nullptr; OriginalAvatar.Reset();
 Super::EndAbility(Handle, Info, Activation, bReplicate, bCancelled);
}
