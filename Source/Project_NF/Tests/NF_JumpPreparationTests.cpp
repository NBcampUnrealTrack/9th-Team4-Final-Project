#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GamePlay/Combat/Skill/Active/Movement/NFGA_Movement.h"
#include "GAS/Tags/NFTag_Skill.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_JumpPreparationTest, "NF.Skills.Movement.JumpPreparationAndMomentum",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_JumpPreparationTest::RunTest(const FString& Parameters)
{
 const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
  .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
 auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
 GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
 auto* Character = World->SpawnActor<ACharacter>();
 auto* Movement = Character->GetCharacterMovement();
 Movement->Activate(true); Movement->SetMovementMode(MOVE_Falling);
 auto* ASC = NewObject<UAbilitySystemComponent>(Character);
 Character->AddInstanceComponent(ASC); ASC->RegisterComponent(); ASC->InitAbilityActorInfo(Character, Character);
 const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_Movement::StaticClass(), 1));
 auto* Skill = Cast<UNFGA_Movement>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
 if (!TestNotNull(TEXT("Jump skill granted"), Skill))
 {
  GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
 }
 Skill->MovementMethod = ENF_MovementMethod::Launch;
 Skill->DirectionSource = ENF_MovementDirection::World;
 Skill->DirectionAxis = FVector::UpVector;
 Skill->bHorizontalOnly = false;
 Skill->MovementSpeed = 1000.f;
 Skill->GetMutableActiveDefaults().CastTime = .5f;
 const auto Tag = NFTag_Skill::State_Skill_BlockMovement.GetTag();
 ASC->AddLooseGameplayTag(Tag); // An independent owner's request must survive this skill ending.
 Movement->Velocity = FVector(600, -200, 125);
 TestTrue(TEXT("Running jump starts preparing"), ASC->TryActivateAbility(Handle));
 TestTrue(TEXT("Stores launch-time horizontal momentum"), Skill->SavedLaunchHorizontalVelocity.Equals(FVector(600, -200, 0)));
 TestTrue(TEXT("Stops horizontal motion but preserves falling/jump Z"), Movement->Velocity.Equals(FVector(0, 0, 125)));
 TestEqual(TEXT("Preparation owns one block tag count"), ASC->GetTagCount(Tag), 2);
 TestFalse(TEXT("No jump before cast completion"), Movement->HandlePendingLaunch());
 // Player input handling is intentionally unchanged; emulate new movement during the wait.
 Movement->Velocity = FVector(250, 350, -100);
 Skill->StartMovement();
 TestFalse(TEXT("Launch ends GA"), Skill->IsActive());
 TestEqual(TEXT("Launch releases only its own block request"), ASC->GetTagCount(Tag), 1);
 TestTrue(TEXT("Prepared jump is queued"), Movement->HandlePendingLaunch());
 TestTrue(TEXT("Restores original XY without adding new movement twice"), Movement->Velocity.Equals(FVector(600, -200, 1000)));

 Movement->Velocity = FVector(400, 200, 50);
 TestTrue(TEXT("Another preparation can start"), ASC->TryActivateAbility(Handle));
 ASC->CancelAbilityHandle(Handle);
 TestEqual(TEXT("Cancel preserves independent block tag"), ASC->GetTagCount(Tag), 1);
 TestFalse(TEXT("Cancel cannot leave a queued jump"), Movement->HandlePendingLaunch());
 TestTrue(TEXT("Cancel discards saved momentum"), Skill->SavedLaunchHorizontalVelocity.IsZero());
 TestTrue(TEXT("Cancel does not restore old horizontal velocity"), Movement->Velocity.Equals(FVector(0, 0, 50)));

 Movement->Velocity = FVector::ZeroVector;
 TestTrue(TEXT("Stationary jump prepares"), ASC->TryActivateAbility(Handle));
 Skill->StartMovement(); Movement->HandlePendingLaunch();
 TestTrue(TEXT("Stationary jump remains vertical without stale saved speed"), Movement->Velocity.Equals(FVector(0, 0, 1000)));

 Skill->bPrepareLaunch = false;
 Movement->Velocity = FVector(50, 60, 70);
 TestTrue(TEXT("Legacy launch can opt out"), ASC->TryActivateAbility(Handle));
 TestTrue(TEXT("Opt-out does not stop motion"), Movement->Velocity.Equals(FVector(50, 60, 70)));
 TestEqual(TEXT("Opt-out adds no block tag"), ASC->GetTagCount(Tag), 1);
 ASC->CancelAbilityHandle(Handle);
 Skill->bPrepareLaunch = true;
 TestTrue(TEXT("Preparation before removing the skill"), ASC->TryActivateAbility(Handle));
 ASC->ClearAbility(Handle);
 TestEqual(TEXT("Removing the skill releases its tag ownership"), ASC->GetTagCount(Tag), 1);
 ASC->RemoveLooseGameplayTag(Tag);
 GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
 return true;
}
#endif
