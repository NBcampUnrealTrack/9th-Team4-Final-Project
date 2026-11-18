#include "GamePlay/Combat/Skill/Execution/NF_MeleeStunState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GAS/Effects/NFGE_TacticalSkills.h"
#include "GAS/Tags/NFTag_Player.h"
#include "GAS/Tags/NFTag_Monster.h"
#include "Monster/NF_Monster.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "Net/UnrealNetwork.h"

ANF_MeleeStunState::ANF_MeleeStunState()
{
 bReplicates = true; bAlwaysRelevant = true;
 PrimaryActorTick.bCanEverTick = true;
}
bool ANF_MeleeStunState::Apply(AActor* Source, ACharacter* Target, TSubclassOf<UGameplayEffect> Effect, float Duration)
{
 if (!IsValid(Source) || !Source->HasAuthority() || !IsValid(Target) || !Effect || !FMath::IsFinite(Duration) || Duration <= 0) return false;
 auto* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Source);
 auto* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
 if (!SourceASC || !ASC || !Target->GetCharacterMovement()) return false;
 auto Spec = SourceASC->MakeOutgoingSpec(Effect, 1.f, SourceASC->MakeEffectContext());
 if (!Spec.IsValid()) return false;
 Spec.Data->SetSetByCallerMagnitude(NFTacticalTags::Duration, Duration);
 Spec.Data->SetDuration(Duration, true);
 if (Cast<ANF_Monster>(Target)) Spec.Data->DynamicGrantedTags.AddTag(NFTag_Monster::State_Monster_Stunned);
 const auto Handle = SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, ASC);
 if (!Handle.IsValid()) return false;
 if (!IsValid(Target) || Target->IsActorBeingDestroyed()) { ASC->RemoveActiveGameplayEffect(Handle); return false; }
 ANF_MeleeStunState* State = nullptr;
 for (TActorIterator<ANF_MeleeStunState> It(Source->GetWorld()); It; ++It)
  if (!It->IsActorBeingDestroyed() && It->Victim == Target) { State = *It; break; }
 if (!State) State = Source->GetWorld()->SpawnActor<ANF_MeleeStunState>();
 if (!State) { ASC->RemoveActiveGameplayEffect(Handle); return false; }
 State->Victim = Target; State->TargetASC = ASC; State->Effects.Add(Handle);
 State->EndsAt = FMath::Max(State->EndsAt, Source->GetWorld()->GetTimeSeconds() + Duration);
 State->OnRep_Victim(); State->ForceNetUpdate();
 // Stop running attacks without unequipping persistent passive skills.
 TArray<FGameplayAbilitySpecHandle> Cancel;
 for (const auto& Ability : ASC->GetActivatableAbilities())
  if (Ability.IsActive() && !Cast<UNFGA_PassiveSkillBase>(Ability.Ability)) Cancel.Add(Ability.Handle);
 for (const auto Ability : Cancel) ASC->CancelAbilityHandle(Ability);
 return true;
}
void ANF_MeleeStunState::OnRep_Victim()
{
 if (!IsValid(Victim)) return;
 auto* Movement = Victim->GetCharacterMovement();
 if (Movement && !bMovementLocked)
 {
  PreviousMode = Movement->MovementMode; PreviousCustomMode = Movement->CustomMovementMode;
  bMovementLocked = true; Movement->StopMovementImmediately(); Movement->DisableMovement();
 }
 AController* Controller = Victim->GetController();
 if (LockedController.IsValid() && LockedController.Get() != Controller)
 {
  LockedController->SetIgnoreMoveInput(false); LockedController->SetIgnoreLookInput(false); LockedController.Reset();
 }
 if (Controller && !LockedController.IsValid() && (HasAuthority() || Controller->IsLocalController()))
 {
  LockedController = Controller; Controller->SetIgnoreMoveInput(true); Controller->SetIgnoreLookInput(true);
 }
}
void ANF_MeleeStunState::Tick(float DeltaSeconds)
{
 Super::Tick(DeltaSeconds);
 if (HasAuthority())
 {
  bool bHasEffect = false;
  if (TargetASC.IsValid()) for (const auto Handle : Effects) bHasEffect |= TargetASC->GetActiveGameplayEffect(Handle) != nullptr;
  if (!IsValid(Victim) || !bHasEffect || GetWorld()->GetTimeSeconds() >= EndsAt) { Destroy(); return; }
 }
 OnRep_Victim();
 if (IsValid(Victim) && Victim->GetCharacterMovement()) Victim->GetCharacterMovement()->StopMovementImmediately();
}
void ANF_MeleeStunState::EndPlay(EEndPlayReason::Type Reason)
{
 if (HasAuthority() && TargetASC.IsValid()) for (auto Handle : Effects) TargetASC->RemoveActiveGameplayEffect(Handle);
 if (LockedController.IsValid())
 {
  LockedController->SetIgnoreMoveInput(false); LockedController->SetIgnoreLookInput(false);
 }
 if (bMovementLocked && IsValid(Victim) && !(TargetASC.IsValid() && TargetASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death)))
  if (auto* Movement = Victim->GetCharacterMovement(); Movement && Movement->MovementMode == MOVE_None)
   Movement->SetMovementMode(static_cast<EMovementMode>(PreviousMode), PreviousCustomMode);
 Super::EndPlay(Reason);
}
void ANF_MeleeStunState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
 Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(ANF_MeleeStunState, Victim);
}
