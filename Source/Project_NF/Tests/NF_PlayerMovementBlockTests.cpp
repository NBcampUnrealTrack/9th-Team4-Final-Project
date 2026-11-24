#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Component/MotionMatchingComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "Player/Character/NF_Player.h"
#include "Player/Component/NF_CharacterMovementComponent.h"
#include "Player/State/NF_PlayerState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_PlayerMovementBlockTest, "NF.Player.Movement.SkillTagInputBlockAndRelease",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_PlayerMovementBlockTest::RunTest(const FString& Parameters)
{
 const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
  .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
 auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
 GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
 auto* Player = World->SpawnActor<ANF_Player>();
 auto* State = World->SpawnActor<ANF_PlayerState>();
 auto* Controller = World->SpawnActor<APlayerController>();
 Player->SetPlayerState(State); Player->SetController(Controller); Controller->SetPawn(Player);
 auto* ASC = Player->GetAbilitySystemComponent();
 ASC->InitAbilityActorInfo(State, Player);
 auto* Movement = Cast<UNF_CharacterMovementComponent>(Player->GetCharacterMovement());
 if (!TestNotNull(TEXT("Player uses project movement component"), Movement))
 {
  GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
 }
 Movement->Activate(true); Movement->SetMovementMode(MOVE_Falling);
 const FVector Input(1, .5, 0);
 const FVector OriginalConstrained = Movement->ConstrainInputAcceleration(Input);
 const float OriginalAcceleration = Movement->GetMaxAcceleration();
 Player->AddMovementInput(FVector::ForwardVector, 1.f);
 const FVector QueuedInput = Player->GetPendingMovementInputVector();
 TestFalse(TEXT("Unblocked input is queued"), QueuedInput.IsNearlyZero());
 const auto Tag = NFTag_Skill::State_Skill_BlockMovement.GetTag();
 ASC->AddLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::CountToOwner);
 Movement->Velocity = FVector(0, 0, -120);
 TestTrue(TEXT("Pawn rejects move input while skill tag is present"), Player->IsMoveInputIgnored());
 TestTrue(TEXT("Previously queued input cannot become acceleration"), Movement->ConstrainInputAcceleration(QueuedInput).IsZero());
 TestTrue(TEXT("Network movement acceleration is blocked"), Movement->ConstrainInputAcceleration(Input * 1000.f).IsZero());
 TestEqual(TEXT("Forced acceleration has no available maximum"), Movement->GetMaxAcceleration(), 0.f);
 Player->ConsumeMovementInputVector();
 Player->AddMovementInput(FVector::RightVector, 1.f);
 TestTrue(TEXT("New input is not queued"), Player->GetPendingMovementInputVector().IsZero());
 TestFalse(TEXT("Normal jump is blocked during preparation"), Movement->CanAttemptJump());
 if (auto* Motion = Player->FindComponentByClass<UMotionMatchingComponent>())
 {
  TestFalse(TEXT("Jump input cannot start traversal while blocked"), Motion->TryTraversalFromInput());
 }
 TestTrue(TEXT("Input block preserves falling mode and vertical momentum"), Movement->MovementMode == MOVE_Falling && Movement->Velocity.Z == -120.f);
 Player->LaunchCharacter(FVector(600, 0, 900), true, true);
 TestTrue(TEXT("Gameplay launch still works independently of input block"), Movement->HandlePendingLaunch());
 TestTrue(TEXT("Launch momentum is preserved"), Movement->Velocity.Equals(FVector(600, 0, 900)));
 ASC->AddLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::CountToOwner);
 ASC->RemoveLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::CountToOwner);
 TestTrue(TEXT("Another owner's remaining tag keeps input blocked"), Player->IsMoveInputIgnored());
 ASC->RemoveLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::CountToOwner);
 TestFalse(TEXT("Removing the final tag immediately restores input"), Player->IsMoveInputIgnored());
 TestTrue(TEXT("Acceleration constraint returns to its original behavior"), Movement->ConstrainInputAcceleration(Input).Equals(OriginalConstrained));
 TestEqual(TEXT("Acceleration maximum returns to its original value"), Movement->GetMaxAcceleration(), OriginalAcceleration);
 Player->AddMovementInput(FVector::ForwardVector, 1.f);
 TestFalse(TEXT("Movement key can contribute again"), Player->GetPendingMovementInputVector().IsNearlyZero());
 Controller->SetIgnoreMoveInput(true);
 ASC->AddLooseGameplayTag(Tag); ASC->RemoveLooseGameplayTag(Tag);
 TestTrue(TEXT("Skill tag cleanup does not clear another controller input lock"), Player->IsMoveInputIgnored());
 Controller->SetIgnoreMoveInput(false);
 GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
 return true;
}
#endif
