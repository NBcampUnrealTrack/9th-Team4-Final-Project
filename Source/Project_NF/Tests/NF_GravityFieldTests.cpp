#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "GamePlay/Combat/Components/NF_DetonationComponent.h"
#include "GamePlay/Combat/Components/NF_GravityFieldComponent.h"
#include "GamePlay/Combat/Components/NF_ProjectileLaunchComponent.h"
#include "GamePlay/Combat/Components/NF_SpawnActorComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_GravityField.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "Player/State/NF_PlayerState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_GravityFieldTest, "NF.Skills.GravityField.ImpactPayloadTeamFilterAndCleanup",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_GravityFieldTest::RunTest(const FString& Parameters)
{
 TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
 const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
  .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
 auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
 GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
 FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 const auto MakeCharacter = [World, Params](FVector Location, int32 Team)
 {
  auto* Character = World->SpawnActor<ACharacter>(Location, FRotator::ZeroRotator, Params);
  auto* State = World->SpawnActor<ANF_PlayerState>(); State->SetNFTeamID(Team);
  Character->SetPlayerState(State); Character->GetCharacterMovement()->Activate(true);
  Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
  return Character;
 };
 auto* Caster = MakeCharacter(FVector(0, 0, 100), 1);
 auto* Enemy = MakeCharacter(FVector(300, 0, 100), 2);
 auto* Ally = MakeCharacter(FVector(150, 0, 100), 1);
 const auto CleanRemovedMotion = [](ACharacter* Target)
 {
  auto* Move = Target->GetCharacterMovement();
  // RemoveRootMotionSource marks for removal; actual cleanup normally runs in the next CMC movement tick.
  Move->CurrentRootMotion.PrepareRootMotion(.001f, *Target, *Move, true);
  Move->CurrentRootMotion.CleanUpInvalidRootMotion(.001f, *Target, *Move);
 };
 auto* Projectile = World->SpawnActor<ANF_SkillExecutionActor>();
 auto* Collision = NewObject<USphereComponent>(Projectile);
 Projectile->AddInstanceComponent(Collision); Projectile->SetRootComponent(Collision);
 Collision->InitSphereRadius(10.f); Collision->RegisterComponent(); Projectile->SetActorLocation(FVector(0, 0, 100));
 auto* Movement = NewObject<UProjectileMovementComponent>(Projectile);
 Projectile->AddInstanceComponent(Movement); Movement->RegisterComponent();
 auto* Launch = NewObject<UNF_ProjectileLaunchComponent>(Projectile);
 Projectile->AddInstanceComponent(Launch); Launch->RegisterComponent();
 auto* Detonation = NewObject<UNF_DetonationComponent>(Projectile);
 Projectile->AddInstanceComponent(Detonation); Detonation->RegisterComponent();
 auto* Spawner = NewObject<UNF_SpawnActorComponent>(Projectile);
 Projectile->AddInstanceComponent(Spawner); Spawner->RegisterComponent();
 TestTrue(TEXT("Replicated gravity field is a valid default payload"), Spawner->HasValidSettings());
 TestEqual(TEXT("Projectile preview can use the payload field radius"), Spawner->GetPayloadRadius(), 800.f);
 TestTrue(TEXT("Projectile plus detonation plus spawner is valid without damage components"), Projectile->ValidateComposition());
 auto* Duplicate = NewObject<UNF_SpawnActorComponent>(Projectile);
 Projectile->AddInstanceComponent(Duplicate); Duplicate->RegisterComponent();
 TestFalse(TEXT("Duplicate payload components are rejected"), Projectile->ValidateComposition());
 Duplicate->DestroyComponent();
 TestTrue(TEXT("Removing duplicate restores valid composition"), Projectile->ValidateComposition());
 TestNull(TEXT("Adding the component does not spawn before impact"), Spawner->GetSpawnedActor());
 Projectile->InitializeExecution(Caster, nullptr);
 Projectile->Frame.bActive = true;
 // Exercise the common detonation handler without needing to simulate a projectile flight.
 Projectile->HandleDetonated();
 auto* FieldActor = Cast<ANF_GravityField>(Spawner->GetSpawnedActor());
 if (!TestNotNull(TEXT("Impact spawns independent field actor"), FieldActor))
 {
  GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
 }
 FieldActor->DispatchBeginPlay();
 auto* Field = FieldActor->GravityField.Get();
 TestTrue(TEXT("Field starts after spawning"), Field->IsFieldActive());
 TestTrue(TEXT("Payload is owned by caster instead of projectile"), FieldActor->GetOwner() == Caster);
 Projectile->HandleDetonated();
 TestNull(TEXT("Payload cannot spawn twice"), Spawner->SpawnAtTransform(Caster, FTransform::Identity));
 Projectile->Destroy();
 TestFalse(TEXT("Stopping/destroying projectile does not destroy field"), FieldActor->IsActorBeingDestroyed());
 TestTrue(TEXT("Different NF player team is targeted without GenericTeamAgent"), Field->Frame.Targets.Contains(Enemy));
 TestFalse(TEXT("Same-team character is excluded"), Field->Frame.Targets.Contains(Ally));
 TestFalse(TEXT("Caster is excluded"), Field->Frame.Targets.Contains(Caster));
 const FName FirstMotion = Field->Frame.MotionName;
 TestTrue(TEXT("Enemy receives named radial motion"), Enemy->GetCharacterMovement()->GetRootMotionSource(FirstMotion).IsValid());
 TestFalse(TEXT("Ally receives no radial motion"), Ally->GetCharacterMovement()->GetRootMotionSource(FirstMotion).IsValid());
 Enemy->SetActorLocation(FVector(5000, 0, 100)); Field->RefreshTargets();
 CleanRemovedMotion(Enemy);
 TestFalse(TEXT("Leaving range removes this field's motion"), Enemy->GetCharacterMovement()->GetRootMotionSource(FirstMotion).IsValid());
 Enemy->SetActorLocation(FVector(300, 0, 100)); Field->RefreshTargets();
 TestTrue(TEXT("Reentering range reapplies remaining field duration"), Enemy->GetCharacterMovement()->GetRootMotionSource(FirstMotion).IsValid());
 Enemy->GetPlayerState<ANF_PlayerState>()->SetNFTeamID(1); Field->RefreshTargets();
 CleanRemovedMotion(Enemy);
 TestFalse(TEXT("Changing to allied team removes pull"), Enemy->GetCharacterMovement()->GetRootMotionSource(FirstMotion).IsValid());
 Enemy->GetPlayerState<ANF_PlayerState>()->SetNFTeamID(2); Field->RefreshTargets();

 Params.Owner = Caster;
 auto* SecondActor = World->SpawnActor<ANF_GravityField>(FVector(0, 0, 100), FRotator::ZeroRotator, Params);
 SecondActor->DispatchBeginPlay();
 auto* Second = SecondActor->GravityField.Get();
 const FName SecondMotion = Second->Frame.MotionName;
 TestTrue(TEXT("Concurrent fields have distinct motion ownership"), FirstMotion != SecondMotion);
 TestTrue(TEXT("Second field also pulls enemy"), Enemy->GetCharacterMovement()->GetRootMotionSource(SecondMotion).IsValid());
 Field->StopField();
 CleanRemovedMotion(Enemy);
 TestFalse(TEXT("Stopping first field removes only first motion"), Enemy->GetCharacterMovement()->GetRootMotionSource(FirstMotion).IsValid());
 TestTrue(TEXT("Other field remains after first field stops"), Enemy->GetCharacterMovement()->GetRootMotionSource(SecondMotion).IsValid());
 Caster->Destroy(); Second->RefreshTargets();
 TestTrue(TEXT("Established field survives caster removal using cached team identity"), Second->IsFieldActive() && Second->Frame.Targets.Contains(Enemy));
 Second->Frame.StartServerTime = World->GetTimeSeconds() - Second->Frame.Duration - .1;
 Second->RefreshTargets();
 CleanRemovedMotion(Enemy);
 TestFalse(TEXT("Duration expiry stops the field"), Second->IsFieldActive());
 TestFalse(TEXT("Expiry removes the remaining motion"), Enemy->GetCharacterMovement()->GetRootMotionSource(SecondMotion).IsValid());
 TestFalse(TEXT("A stopped field cannot restart with stale state"), Second->StartField(Ally));

 auto* Invalid = NewObject<UNF_GravityFieldComponent>(Ally);
 Invalid->Radius = -1.f;
 TestFalse(TEXT("Invalid radius is rejected"), Invalid->HasValidSettings());
 Invalid->Radius = 800.f; Invalid->Duration = 0.f;
 TestFalse(TEXT("Infinite/zero-duration gravity fields are rejected"), Invalid->HasValidSettings());
 auto* InvalidSpawner = NewObject<UNF_SpawnActorComponent>(Ally);
 InvalidSpawner->ActorClass = AActor::StaticClass();
 TestFalse(TEXT("Nonreplicated payload classes are rejected"), InvalidSpawner->HasValidSettings());
 GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
 return true;
}
#endif
