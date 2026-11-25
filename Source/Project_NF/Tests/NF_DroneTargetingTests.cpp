#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GAS/Foundation/NF_AbilitySystemComponent.h"
#include "GamePlay/Combat/Skill/Active/Utility/NFGA_Drone.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_DroneTargetingTest, "NF.Skills.Drone.ConfirmedGroundTargetValidation",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_DroneTargetingTest::RunTest(const FString& Parameters)
{
 const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
  .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
 auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
 GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
 const auto Box = [World](FVector Location, FVector Extent)
 {
  auto* Actor = World->SpawnActor<AActor>();
  auto* Shape = NewObject<UBoxComponent>(Actor);
  Actor->AddInstanceComponent(Shape); Actor->SetRootComponent(Shape);
  Shape->SetBoxExtent(Extent); Shape->SetCollisionObjectType(ECC_WorldStatic);
  Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly); Shape->SetCollisionResponseToAllChannels(ECR_Block);
  Shape->RegisterComponent(); Actor->SetActorLocation(Location);
  return Actor;
 };
 Box(FVector(0, 0, -20), FVector(10000, 10000, 20));
 auto* Character = World->SpawnActor<ACharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
 auto* Controller = World->SpawnActor<APlayerController>();
 Controller->Possess(Character); Controller->SetControlRotation(FRotator(-20, 0, 0));
 auto* ASC = NewObject<UNF_AbilitySystemComponent>(Character);
 Character->AddInstanceComponent(ASC); ASC->RegisterComponent(); ASC->InitAbilityActorInfo(Character, Character);
 const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_Drone::StaticClass(), 1, 7));
 auto* Skill = Cast<UNFGA_Drone>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
 if (!TestNotNull(TEXT("Drone GA granted"), Skill))
 {
  GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
 }
 FGameplayAbilityTargetDataHandle Built;
 TestTrue(TEXT("Drone builds ground data without an ExecutionActor"), Skill->BuildConfirmedTargetData_Implementation(Built));
 const auto* Ground = FNF_SkillTargetData::Get(Built);
 TestTrue(TEXT("Built data is a ground point away from the caster"), Ground
  && Ground->Kind == ENF_SkillTargetKind::GroundPoint && FVector(Ground->Location).X > 100.f);
 const FVector Destination(1000, 0, 0);
 const auto Target = UNFGA_SkillBase::MakeSkillTargetData(ENF_SkillTargetKind::GroundPoint, Destination, FVector::ForwardVector);
 TestTrue(TEXT("Visible ground is accepted"), Skill->ValidateConfirmedTargetData_Implementation(Target));
 TestFalse(TEXT("Missing target never falls back to caster position"), Skill->ValidateConfirmedTargetData_Implementation({}));
 TestFalse(TEXT("Direction-only target is rejected"), Skill->ValidateConfirmedTargetData_Implementation(
  UNFGA_SkillBase::MakeSkillTargetData(ENF_SkillTargetKind::Direction, Destination, FVector::ForwardVector)));
 TestFalse(TEXT("Out-of-range ground is rejected"), Skill->ValidateConfirmedTargetData_Implementation(
  UNFGA_SkillBase::MakeSkillTargetData(ENF_SkillTargetKind::GroundPoint, FVector(6000, 0, 0), FVector::ForwardVector)));
 TestFalse(TEXT("Floating target without a supporting surface is rejected"), Skill->ValidateConfirmedTargetData_Implementation(
  UNFGA_SkillBase::MakeSkillTargetData(ENF_SkillTargetKind::GroundPoint, FVector(1000, 0, 500), FVector::ForwardVector)));
 Box(FVector(500, 0, 250), FVector(20, 300, 250));
 TestFalse(TEXT("Ground behind a wall is rejected"), Skill->ValidateConfirmedTargetData_Implementation(Target));
 GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
 return true;
}
#endif
