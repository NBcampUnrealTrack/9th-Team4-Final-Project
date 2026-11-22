#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/Component/NF_PingComponent.h"
#include "Player/State/NF_PlayerState.h"
#include "UI/Minimap/NF_MinimapRevealRegistry.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_TeamPingTest, "NF.UI.Minimap.TeamPingRoutingAndLifetime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_TeamPingTest::RunTest(const FString& Parameters)
{
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	struct FPlayer
	{
		ANF_PlayerController* Controller;
		ANF_PlayerState* State;
		APawn* Pawn;
		UNF_PingComponent* Ping;
	};
	const auto MakePlayer = [World](int32 Team)
	{
		FPlayer Player;
		Player.Controller = World->SpawnActor<ANF_PlayerController>();
		Player.State = World->SpawnActor<ANF_PlayerState>(); Player.State->SetNFTeamID(Team);
		Player.Pawn = World->SpawnActor<APawn>();
		auto* Root = NewObject<USceneComponent>(Player.Pawn);
		Player.Pawn->AddInstanceComponent(Root); Player.Pawn->SetRootComponent(Root); Root->RegisterComponent();
		Player.Pawn->SetReplicates(true);
		Player.Pawn->SetPlayerState(Player.State); Player.Pawn->SetController(Player.Controller);
		Player.Controller->SetPawn(Player.Pawn); Player.Controller->SetViewTarget(Player.Pawn);
		Player.Ping = NewObject<UNF_PingComponent>(Player.Pawn);
		Player.Pawn->AddInstanceComponent(Player.Ping); Player.Ping->RegisterComponent(); Player.Ping->Activate();
		return Player;
	};
	const auto Sender = MakePlayer(1), Ally = MakePlayer(1), Enemy = MakePlayer(2);
	const auto SenderRegistry = Sender.Controller->GetMinimapRevealRegistry();
	const auto AllyRegistry = Ally.Controller->GetMinimapRevealRegistry();
	const auto EnemyRegistry = Enemy.Controller->GetMinimapRevealRegistry();
	const FVector First(500, 0, 0);
	Sender.Ping->ServerRequestTeamPing_Implementation(First);
	TestEqual(TEXT("Sender sees own server-confirmed ping"), SenderRegistry->GetVisibleTeamPings().Num(), 1);
	TestEqual(TEXT("Same-team receiver sees ping"), AllyRegistry->GetVisibleTeamPings().Num(), 1);
	TestEqual(TEXT("Enemy receives no ping"), EnemyRegistry->GetVisibleTeamPings().Num(), 0);
	EnemyRegistry->ReceiveTeamPing(Sender.State, 1, First, 5.f);
	TestEqual(TEXT("Receiver rejects wrong-team payload"), EnemyRegistry->GetVisibleTeamPings().Num(), 0);
	World->Tick(LEVELTICK_TimeOnly, .25f);
	Sender.Ping->ServerRequestTeamPing_Implementation(FVector(750, 0, 0));
	const auto Updated = AllyRegistry->GetVisibleTeamPings();
	TestEqual(TEXT("Latest ping replaces only this sender's marker"), Updated.Num(), 1);
	if (!Updated.IsEmpty()) TestTrue(TEXT("New position is displayed"), Updated[0].WorldLocation.Equals(FVector(750, 0, 0), 1.f));
	Ally.Ping->ServerRequestTeamPing_Implementation(FVector(1000, 0, 0));
	TestEqual(TEXT("Different teammates have independent ping markers"), SenderRegistry->GetVisibleTeamPings().Num(), 2);
	Ally.State->SetNFTeamID(2);
	TestEqual(TEXT("Changing teams removes previous team's pings"), AllyRegistry->GetVisibleTeamPings().Num(), 0);
	Ally.State->SetNFTeamID(1);
	World->Tick(LEVELTICK_TimeOnly, 6.f);
	TestEqual(TEXT("Ping expires on receivers"), SenderRegistry->GetVisibleTeamPings().Num(), 0);
	Sender.State->SetNFTeamID(INDEX_NONE);
	Sender.Ping->ServerRequestTeamPing_Implementation(First);
	TestEqual(TEXT("Unassigned sender cannot publish a team ping"), AllyRegistry->GetVisibleTeamPings().Num(), 0);
	GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
