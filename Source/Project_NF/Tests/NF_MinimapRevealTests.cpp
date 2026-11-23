#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "GAS/Tags/NFTag_Player.h"
#include "GAS/Effects/NFGE_TacticalSkills.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"
#include "Player/State/NF_PlayerState.h"
#include "UI/Minimap/NF_MinimapRevealRegistry.h"
#include "UI/Minimap/Data/NF_MinimapRevealDataAsset.h"

// @owner: 이정준 (구현: Codex) | 2026-10-15
// 목적: 공개 출처 합산·우선순위·범위 이탈·만료·대상 소멸을 서버 월드에서 검증.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_MinimapRevealTest, "NF.UI.Minimap.RevealRegistry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNF_MinimapRevealTest::RunTest(const FString& Parameters)
{
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	APlayerController* Controller = World->SpawnActor<APlayerController>();
	AActor* Target = World->SpawnActor<AActor>();
	AActor* Other = World->SpawnActor<AActor>();
	auto* Registry = NewObject<UNF_MinimapRevealRegistry>(Controller); Registry->Initialize(Controller);
	const FGuid Scan = FGuid::NewGuid(), SecondScan = FGuid::NewGuid(), Key = FGuid::NewGuid();
	TArray<FNF_MinimapRevealMarker> Snapshot;
	TestFalse(TEXT("Invalid source rejected"), Registry->RegisterReveal(FGuid(), Target, ENF_MinimapRevealKind::Clairvoyance));
	TestTrue(TEXT("First scan registered"), Registry->RegisterReveal(Scan, Target, ENF_MinimapRevealKind::Clairvoyance, 5));
	Registry->RegisterReveal(SecondScan, Target, ENF_MinimapRevealKind::Clairvoyance, 5);
	Registry->RegisterReveal(Key, Target, ENF_MinimapRevealKind::EscapeKey);
	Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Three sources merge into one icon"), Snapshot.Num(), 1);
	if (!Snapshot.IsEmpty()) { TestTrue(TEXT("Key display wins"), Snapshot[0].Kind == ENF_MinimapRevealKind::EscapeKey); }
	Registry->RemoveRevealSource(Scan); Registry->RemoveRevealSource(SecondScan);
	Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Scan ending preserves key"), Snapshot.Num(), 1);
	Registry->RegisterReveal(Scan, Target, ENF_MinimapRevealKind::Clairvoyance, 5);
	Registry->RemoveReveal(Key, Target); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Scan remains after key removal"), Snapshot.Num(), 1);
	if (!Snapshot.IsEmpty()) { TestTrue(TEXT("Key removal falls back to scan"), Snapshot[0].Kind == ENF_MinimapRevealKind::Clairvoyance); }
	TArray<AActor*> Targets { Other };
	const FName PreviousId = Snapshot.IsEmpty() ? NAME_None : Snapshot[0].TargetId;
	Registry->UpdateRevealSource(Scan, Targets, ENF_MinimapRevealKind::Clairvoyance, 0.05f);
	Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Range reconciliation replaces exited target"), Snapshot.Num(), 1);
	if (!Snapshot.IsEmpty()) { TestTrue(TEXT("Target identity changed"), Snapshot[0].TargetId != PreviousId); }
	World->Tick(LEVELTICK_TimeOnly, 0.1f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Expired source disappears"), Snapshot.Num(), 0);
	Registry->RegisterReveal(Key, Target, ENF_MinimapRevealKind::EscapeKey); Target->Destroy(); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Destroyed target disappears"), Snapshot.Num(), 0);
	Registry->RegisterReveal(Key, Other, ENF_MinimapRevealKind::EscapeKey); Registry->Clear(); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Cleanup empties registry"), Snapshot.Num(), 0);

	auto* GameState = World->SpawnActor<AGameStateBase>(); World->SetGameState(GameState);
	const auto MakePawn = [World, GameState](int32 Team)
	{
		auto* State = World->SpawnActor<ANF_PlayerState>(); State->SetNFTeamID(Team);
		GameState->AddPlayerState(State);
		auto* Pawn = World->SpawnActor<APawn>();
		auto* Root = NewObject<USceneComponent>(Pawn);
		Pawn->AddInstanceComponent(Root); Pawn->SetRootComponent(Root); Root->RegisterComponent();
		Pawn->SetPlayerState(State);
		return Pawn;
	};
	auto* Viewer = MakePawn(1);
	auto* AllyPawn = MakePawn(1);
	auto* EnemyPawn = MakePawn(2);
	Controller->SetPawn(Viewer);
	EnemyPawn->SetActorLocation(FVector(2000, 0, 10000));
	Registry->UpdateNearbyEnemies(2000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Range boundary includes enemy, excludes viewer/ally, ignores height"), Snapshot.Num(), 1);
	if (!Snapshot.IsEmpty()) { TestTrue(TEXT("Distance reveal uses independent kind"), Snapshot[0].Kind == ENF_MinimapRevealKind::NearbyEnemy); }
	Registry->RegisterReveal(Key, EnemyPawn, ENF_MinimapRevealKind::EscapeKey);
	EnemyPawn->SetActorLocation(FVector(2001, 0, 0));
	Registry->UpdateNearbyEnemies(2000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Leaving range retains key disclosure"), Snapshot.Num(), 1);
	if (!Snapshot.IsEmpty()) { TestTrue(TEXT("Key reason survives"), Snapshot[0].Kind == ENF_MinimapRevealKind::EscapeKey); }
	Registry->RemoveRevealSource(Key); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Outside enemy hidden without another reason"), Snapshot.Num(), 0);
	EnemyPawn->SetActorLocation(FVector(1000, 0, 0));
	Registry->UpdateNearbyEnemies(2000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Re-entering range reveals enemy"), Snapshot.Num(), 1);

	Viewer->SetActorLocation(FVector(-10000, 0, 0));
	Registry->UpdateNearbyEnemies(2000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Distant viewer receives enemy detected by nearby teammate"), Snapshot.Num(), 1);
	AllyPawn->SetActorLocation(FVector(-10000, 0, 0));
	Registry->UpdateNearbyEnemies(2000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Enemy leaving every teammate range is hidden"), Snapshot.Num(), 0);
	AllyPawn->SetActorLocation(FVector::ZeroVector);
	auto* AllyState = AllyPawn->GetPlayerState<ANF_PlayerState>();
	AllyState->SetNFTeamID(2);
	Registry->UpdateNearbyEnemies(2000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Other team cannot contribute vision"), Snapshot.Num(), 0);
	AllyState->SetNFTeamID(1);
	auto* AllyASC = AllyState->GetAbilitySystemComponent();
	AllyASC->AddLooseGameplayTag(NFTag_Player::Player_State_Death);
	Registry->UpdateNearbyEnemies(2000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Dead teammate cannot contribute vision"), Snapshot.Num(), 0);
	AllyASC->RemoveLooseGameplayTag(NFTag_Player::Player_State_Death);
	Registry->UpdateNearbyEnemies(2000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Living teammate restores shared detection"), Snapshot.Num(), 1);
	auto* EnemyASC = NewObject<UAbilitySystemComponent>(EnemyPawn);
	EnemyPawn->AddInstanceComponent(EnemyASC); EnemyASC->RegisterComponent(); EnemyASC->InitAbilityActorInfo(EnemyPawn, EnemyPawn);
	EnemyASC->AddLooseGameplayTag(NFTacticalTags::Stealth);
	Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Stealth blocks shared detection too"), Snapshot.Num(), 0);
	EnemyASC->RemoveLooseGameplayTag(NFTacticalTags::Stealth);
	Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Stealth ending restores shared detection"), Snapshot.Num(), 1);
	Viewer->SetActorLocation(FVector::ZeroVector);
	EnemyPawn->GetPlayerState<ANF_PlayerState>()->SetNFTeamID(1);
	Registry->UpdateNearbyEnemies(2000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Team change removes distance reveal"), Snapshot.Num(), 0);
	EnemyPawn->GetPlayerState<ANF_PlayerState>()->SetNFTeamID(2);
	Registry->UpdateNearbyEnemies(2000.f);
	Registry->UpdateNearbyEnemies(0.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Zero range disables distance reveal"), Snapshot.Num(), 0);
	Registry->UpdateNearbyEnemies(2000.f);
	Controller->SetPawn(nullptr);
	Registry->UpdateNearbyEnemies(2000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Losing pawn removes distance disclosure"), Snapshot.Num(), 0);

	// Camera disclosure is independent of proximity and is shared with teammates.
	Controller->SetPawn(Viewer); Viewer->SetController(Controller); Controller->SetViewTarget(Viewer);
	Viewer->SetActorLocation(FVector::ZeroVector); Controller->SetControlRotation(FRotator::ZeroRotator);
	AllyPawn->SetActorLocation(FVector(-10000, 0, 0));
	EnemyPawn->SetActorLocation(FVector(5000, 0, 0));
	Registry->UpdateNearbyEnemies(2000.f);
	Registry->UpdateCameraEnemies(true); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Visible enemy outside proximity range is disclosed"), Snapshot.Num(), 1);
	Controller->SetControlRotation(FRotator(0, 180, 0));
	Registry->UpdateCameraEnemies(true); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Enemy behind camera loses camera disclosure"), Snapshot.Num(), 0);
	Controller->SetControlRotation(FRotator::ZeroRotator);
	EnemyPawn->SetActorLocation(FVector(5000, 10000, 0));
	Registry->UpdateCameraEnemies(true); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Enemy outside horizontal camera FOV is not disclosed"), Snapshot.Num(), 0);
	EnemyPawn->SetActorLocation(FVector(5000, 0, 10000));
	Registry->UpdateCameraEnemies(true); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Enemy outside vertical camera FOV is not disclosed"), Snapshot.Num(), 0);
	EnemyPawn->SetActorLocation(FVector(5000, 0, 0));
	auto* Wall = World->SpawnActor<AActor>();
	auto* WallBox = NewObject<UBoxComponent>(Wall);
	Wall->AddInstanceComponent(WallBox); Wall->SetRootComponent(WallBox);
	WallBox->SetBoxExtent(FVector(50, 500, 500));
	WallBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	WallBox->SetCollisionResponseToAllChannels(ECR_Ignore); WallBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	WallBox->RegisterComponent(); Wall->SetActorLocation(FVector(2500, 0, 50));
	Registry->UpdateCameraEnemies(true); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Wall blocks camera disclosure"), Snapshot.Num(), 0);
	Wall->Destroy();
	Controller->SetControlRotation(FRotator(0, 180, 0));
	auto* AllyController = World->SpawnActor<APlayerController>();
	AllyController->SetPawn(AllyPawn); AllyPawn->SetController(AllyController); AllyController->SetViewTarget(AllyPawn);
	AllyController->SetControlRotation(FRotator::ZeroRotator); AllyPawn->SetActorLocation(FVector::ZeroVector);
	Registry->UpdateCameraEnemies(true); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Teammate camera discloses enemy even when viewer faces away"), Snapshot.Num(), 1);
	AllyState->GetAbilitySystemComponent()->AddLooseGameplayTag(NFTag_Player::Player_State_Death);
	Registry->UpdateCameraEnemies(true); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Dead teammate camera cannot disclose enemies"), Snapshot.Num(), 0);
	AllyState->GetAbilitySystemComponent()->RemoveLooseGameplayTag(NFTag_Player::Player_State_Death);
	Registry->UpdateCameraEnemies(true, 1000.f); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Optional camera distance cap is enforced"), Snapshot.Num(), 0);
	Registry->UpdateCameraEnemies(true);
	EnemyASC->AddLooseGameplayTag(NFTacticalTags::Stealth);
	Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Stealth still blocks teammate camera disclosure"), Snapshot.Num(), 0);
	EnemyASC->RemoveLooseGameplayTag(NFTacticalTags::Stealth);
	Registry->RegisterReveal(Key, EnemyPawn, ENF_MinimapRevealKind::EscapeKey);
	Registry->UpdateCameraEnemies(false); Registry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Disabling camera reveal preserves independent key disclosure"), Snapshot.Num(), 1);

	// Production entry point reads all detection settings from one DA, not controller fields.
	auto* Settings = NewObject<UNF_MinimapRevealDataAsset>();
	Settings->bRevealNearbyEnemies = true;
	Settings->NearbyEnemyRevealDistance = 6000.f;
	Settings->bRevealEnemiesInCameraView = false;
	auto* ConfiguredRegistry = NewObject<UNF_MinimapRevealRegistry>(Controller);
	ConfiguredRegistry->Initialize(Controller, Settings);
	ConfiguredRegistry->UpdateDetection(); ConfiguredRegistry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("DA proximity distance is used by the configured update"), Snapshot.Num(), 1);
	Settings->bRevealNearbyEnemies = false;
	ConfiguredRegistry->UpdateDetection(); ConfiguredRegistry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("DA disables both disclosure sources"), Snapshot.Num(), 0);
	Settings->bRevealEnemiesInCameraView = true;
	Settings->CameraEnemyRevealMaxDistance = 0.f;
	ConfiguredRegistry->UpdateDetection(); ConfiguredRegistry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("DA enables team camera detection independently"), Snapshot.Num(), 1);
	Settings->CameraEnemyRevealMaxDistance = 1000.f;
	ConfiguredRegistry->UpdateDetection(); ConfiguredRegistry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("DA camera distance cap is used"), Snapshot.Num(), 0);
	Settings->bRevealNearbyEnemies = true;
	Settings->NearbyEnemyRevealDistance = 6000.f;
	ConfiguredRegistry->UpdateDetection(); ConfiguredRegistry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("Nearby detection survives a camera distance rejection"), Snapshot.Num(), 1);
	ConfiguredRegistry->RegisterReveal(Key, EnemyPawn, ENF_MinimapRevealKind::EscapeKey);
	Settings->bRevealNearbyEnemies = false; Settings->bRevealEnemiesInCameraView = false;
	ConfiguredRegistry->UpdateDetection(); ConfiguredRegistry->BuildServerSnapshot(Snapshot);
	TestEqual(TEXT("DA detection toggles do not remove key disclosure"), Snapshot.Num(), 1);
	GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
