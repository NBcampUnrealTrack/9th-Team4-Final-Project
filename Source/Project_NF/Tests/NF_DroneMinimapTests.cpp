#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/State/NF_PlayerState.h"
#include "GamePlay/Combat/Skill/Execution/NF_ReconDrone.h"
#include "UI/Minimap/NF_MinimapRevealRegistry.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_DroneMinimapTest, "NF.Skills.Drone.TeamMinimapSharingAndCleanup",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_DroneMinimapTest::RunTest(const FString& Parameters)
{
 const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
  .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
 UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
 GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
 struct FPlayer
 {
  ANF_PlayerController* Controller;
  ANF_PlayerState* State;
  ACharacter* Pawn;
  UNF_MinimapRevealRegistry* Registry;
 };
 const auto MakePlayer = [World](int32 Team)
 {
  FPlayer Player;
  Player.Controller = World->SpawnActor<ANF_PlayerController>();
  Player.State = World->SpawnActor<ANF_PlayerState>(); Player.State->SetNFTeamID(Team);
  FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  Player.Pawn = World->SpawnActor<ACharacter>(Spawn);
  Player.Pawn->SetPlayerState(Player.State); Player.Pawn->SetController(Player.Controller);
  Player.Controller->SetPawn(Player.Pawn);
  Player.Registry = Player.Controller->GetMinimapRevealRegistry();
  return Player;
 };
 const auto Source = MakePlayer(1), Ally = MakePlayer(1), Enemy = MakePlayer(2);
 auto* Drone = World->SpawnActor<ANF_ReconDrone>();
 Drone->SourceAvatar = Source.Pawn; Drone->EndsAt = World->GetTimeSeconds() + 10.0;
 Drone->MinimapRevealSourceId = FGuid::NewGuid();
 const TArray<TObjectPtr<ACharacter>> Targets { Enemy.Pawn };
 const auto Count = [](UNF_MinimapRevealRegistry* Registry)
 {
  TArray<FNF_MinimapRevealMarker> Markers; Registry->BuildServerSnapshot(Markers); return Markers.Num();
 };
 Drone->UpdateMinimapTargets(Targets);
 TestEqual(TEXT("Owner receives drone reveal"), Count(Source.Registry), 1);
 TestEqual(TEXT("Same-team controller receives drone reveal"), Count(Ally.Registry), 1);
 TestEqual(TEXT("Enemy controller receives no drone reveal"), Count(Enemy.Registry), 0);
 Drone->UpdateMinimapTargets({});
 TestEqual(TEXT("Leaving drone detection removes the owner marker"), Count(Source.Registry), 0);
 TestEqual(TEXT("Leaving drone detection removes teammate marker"), Count(Ally.Registry), 0);
 Drone->UpdateMinimapTargets(Targets);
 Ally.State->SetNFTeamID(2);
 Drone->UpdateMinimapTargets(Targets);
 TestEqual(TEXT("Former teammate loses drone's reveal"), Count(Ally.Registry), 0);
 Ally.State->SetNFTeamID(1);
 Drone->UpdateMinimapTargets(Targets);
 TestEqual(TEXT("Returning teammate receives current reveal"), Count(Ally.Registry), 1);
 const FGuid OtherSource = FGuid::NewGuid();
 Source.Registry->RegisterReveal(OtherSource, Enemy.Pawn, ENF_MinimapRevealKind::Clairvoyance, 5.f);
 Drone->ClearMinimapTargets();
 TestEqual(TEXT("Drone cleanup preserves another source"), Count(Source.Registry), 1);
 TestEqual(TEXT("Drone cleanup removes its teammate marker"), Count(Ally.Registry), 0);
 Source.Registry->RemoveRevealSource(OtherSource);
 Drone->UpdateMinimapTargets(Targets);
 Drone->EndsAt = World->GetTimeSeconds(); Drone->UpdateMinimapTargets(Targets);
 TestEqual(TEXT("Expired drone clears shared reveal"), Count(Source.Registry), 0);
 TestEqual(TEXT("Expired drone clears teammate reveal"), Count(Ally.Registry), 0);
 GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
 return true;
}
#endif
