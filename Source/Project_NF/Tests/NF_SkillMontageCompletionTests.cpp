#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Curves/CurveFloat.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GamePlay/Combat/Skill/Active/Movement/NFGA_Movement.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_SkillMontageCompletionTest, "NF.Skills.Animation.ExecuteAfterMontageCompletion",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_SkillMontageCompletionTest::RunTest(const FString& Parameters)
{
 TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
 const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
  .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
 auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
 GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
 auto* Character = World->SpawnActor<ACharacter>();
 auto* ASC = NewObject<UAbilitySystemComponent>(Character);
 Character->AddInstanceComponent(ASC); ASC->RegisterComponent(); ASC->InitAbilityActorInfo(Character, Character);
 const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_Movement::StaticClass(), 1));
 auto* Skill = Cast<UNFGA_ActiveSkillBase>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
 auto* Length = FindFProperty<FFloatProperty>(UAnimSequenceBase::StaticClass(), TEXT("SequenceLength"));
 if (!TestNotNull(TEXT("Skill granted"), Skill) || !TestNotNull(TEXT("Montage duration property"), Length))
 {
  GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
 }
 auto* Montage = NewObject<UAnimMontage>();
 Length->SetPropertyValue_InContainer(Montage, 1.f);
 auto& Settings = Skill->GetMutableActiveDefaults();
 Settings.CastMontage = Montage;
 Settings.bExecuteAfterCastMontage = true;
 TestTrue(TEXT("Nonlooping montage can defer execution"), Settings.HasValidMontageCompletionSettings());
 Settings.bLoopCastMontage = true;
 TestFalse(TEXT("Looping montage cannot wait forever"), ASC->TryActivateAbility(Handle));
 Settings.bLoopCastMontage = false;
 Settings.CastMontage = nullptr;
 TestFalse(TEXT("Missing montage rejects wait mode"), Settings.HasValidMontageCompletionSettings());
 Settings.CastMontage = Montage;

 TestTrue(TEXT("Ability activates while effect waits"), ASC->TryActivateAbility(Handle));
 TestTrue(TEXT("Pending effect is retained"), Skill->bWaitingForCastMontage && Skill->PendingMontageExecution.IsBound());
 World->Tick(LEVELTICK_TimeOnly, .35f);
 TestTrue(TEXT("Dash execution duration has not started while montage waits"), Skill->IsActive());
 auto* Visual = Skill->ActiveCastMontageVisual.Get();
 if (TestNotNull(TEXT("Montage relay exists before commit"), Visual))
 {
  // Exercise the same callback used by UAnimInstance, without requiring a rendered character skeleton.
  Visual->HandleMontageEnded(Montage, false);
  TestTrue(TEXT("Natural completion resumes effect exactly once"), Skill->bCastMontageCompleted && !Skill->bWaitingForCastMontage);
  TestFalse(TEXT("Pending callback is consumed"), Skill->PendingMontageExecution.IsBound());
  World->Tick(LEVELTICK_TimeOnly, .35f);
  TestFalse(TEXT("Dash duration begins only after montage completion"), Skill->IsActive());
 }
 ASC->CancelAbilityHandle(Handle);
 TestTrue(TEXT("Next activation waits again"), ASC->TryActivateAbility(Handle));
 Visual = Skill->ActiveCastMontageVisual.Get();
 if (TestNotNull(TEXT("New relay"), Visual))
 {
  Visual->HandleMontageEnded(Montage, true);
  TestFalse(TEXT("Interrupted montage cancels ability"), Skill->IsActive());
  TestFalse(TEXT("Interruption releases pending effect"), Skill->PendingMontageExecution.IsBound());
 }
 Settings.CastTime = .5f;
 TestTrue(TEXT("Configured cast delay starts"), ASC->TryActivateAbility(Handle));
 TestFalse(TEXT("Cast delay precedes montage wait"), Skill->bWaitingForCastMontage);
 World->Tick(LEVELTICK_TimeOnly, .6f);
 TestTrue(TEXT("Montage wait begins after cast delay"), Skill->bWaitingForCastMontage);
 ASC->CancelAbilityHandle(Handle);
 TestNull(TEXT("Cancel destroys tracked montage relay"), Skill->ActiveCastMontageVisual.Get());
 TestFalse(TEXT("Cancel clears pending execution"), Skill->PendingMontageExecution.IsBound());

 auto* Clock = World->SpawnActor<ANF_SkillCastVisual>();
 Clock->Montage = Montage; Clock->PlayRate = 2.f; Montage->RateScale = .5f;
 TestFalse(TEXT("Dedicated clock respects asset RateScale"), Clock->AdvanceCompletionClock(.75));
 TestTrue(TEXT("Fixed rate clock reaches montage end"), Clock->AdvanceCompletionClock(1.01));
 Clock->CompletionElapsed = 0; Clock->CompletionTravel = 0; Montage->RateScale = 1.f;
 auto* Curve = NewObject<UCurveFloat>(Clock);
 Curve->FloatCurve.AddKey(0.f, 1.f); Curve->FloatCurve.AddKey(1.f, 3.f);
 Clock->PlayRateCurve = Curve;
 TestFalse(TEXT("Variable rate curve is integrated before completion"), Clock->AdvanceCompletionClock(.4));
 TestTrue(TEXT("Variable rate curve completes earlier as speed increases"), Clock->AdvanceCompletionClock(.7));
 Clock->PlayRateCurve = nullptr; Clock->StartPosition = .5f; Clock->PlayRate = 1.f;
 Clock->CompletionElapsed = 0; Clock->CompletionTravel = 0;
 TestFalse(TEXT("Selected start position leaves half a second"), Clock->AdvanceCompletionClock(.4));
 TestTrue(TEXT("Start position shortens remaining playback"), Clock->AdvanceCompletionClock(.51));
 // Notify mode must release once at the authored frame, then retain the GA through recovery.
 Settings.CastTime = 0.f;
 Settings.bExecuteAfterCastMontage = false;
 Settings.bExecuteOnCastMontageNotify = true;
 TestFalse(TEXT("Notify mode rejects a missing marker"), Settings.HasValidMontageCompletionSettings());
 FAnimNotifyEvent Marker;
 Marker.NotifyName = TEXT("SkillExecute");
 Marker.Link(Montage, .7f);
 Montage->Notifies.Add(Marker);
 TestTrue(TEXT("Single named montage notify is valid"), Settings.HasValidMontageCompletionSettings());
 Montage->Notifies.Add(Marker);
 TestFalse(TEXT("Duplicate execution markers are rejected"), Settings.HasValidMontageCompletionSettings());
 Montage->Notifies.RemoveAt(1);
 Settings.bExecuteAfterCastMontage = true;
 TestFalse(TEXT("Completion and notify modes cannot both be enabled"), Settings.HasValidMontageCompletionSettings());
 Settings.bExecuteAfterCastMontage = false;
 int32 Throws = 0;
 TestTrue(TEXT("Notify mode activates"), ASC->TryActivateAbility(Handle));
 Skill->PendingMontageExecution = FSimpleDelegate::CreateLambda([&]()
 {
  ++Throws;
  Skill->EndAbility(Handle, Skill->GetCurrentActorInfo(), Skill->GetCurrentActivationInfo(), true, false);
 });
 Visual = Skill->ActiveCastMontageVisual.Get();
 if (TestNotNull(TEXT("Notify relay"), Visual))
 {
  Visual->DispatchExecutionNotify(.69);
  TestEqual(TEXT("No throw before notify"), Throws, 0);
  Visual->DispatchExecutionNotify(.71);
  TestEqual(TEXT("Notify executes one throw"), Throws, 1);
  TestTrue(TEXT("Normal end waits for recovery montage"), Skill->IsActive() && Skill->bEndAfterCastRecovery);
  Visual->DispatchExecutionNotify(.9);
  TestEqual(TEXT("Notify cannot execute twice"), Throws, 1);
  Visual->HandleMontageEnded(Montage, false);
  TestFalse(TEXT("Montage completion ends recovered GA"), Skill->IsActive());
 }
 TestTrue(TEXT("Notify mode can reactivate"), ASC->TryActivateAbility(Handle));
 Visual = Skill->ActiveCastMontageVisual.Get();
 Skill->PendingMontageExecution = FSimpleDelegate::CreateLambda([&]() { ++Throws; });
 if (TestNotNull(TEXT("Cancel-before-throw relay"), Visual))
 {
  Visual->HandleMontageEnded(Montage, true);
  Visual->DispatchExecutionNotify(.9);
  TestEqual(TEXT("Cancel before notify never throws"), Throws, 1);
  TestFalse(TEXT("Cancel immediately ends GA"), Skill->IsActive());
 }
 Clock->StartPosition = 0.f;
 Clock->CompletionElapsed = 0.; Clock->CompletionTravel = 0.;
 int32 ClockThrows = 0;
 Clock->TrackExecutionNotify(.7f, FSimpleDelegate::CreateLambda([&]() { ++ClockThrows; }));
 Clock->AdvanceCompletionClock(.69);
 TestEqual(TEXT("Server clock waits for authored notify"), ClockThrows, 0);
 Clock->AdvanceCompletionClock(.71);
 Clock->AdvanceCompletionClock(.9);
 TestEqual(TEXT("Server clock executes notify exactly once"), ClockThrows, 1);
 GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
 return true;
}
#endif
