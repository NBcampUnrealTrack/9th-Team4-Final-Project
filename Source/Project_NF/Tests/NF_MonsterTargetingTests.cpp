#if WITH_DEV_AUTOMATION_TESTS
#include "AbilitySystemComponent.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Composites/BTComposite_Selector.h"
#include "BehaviorTree/Tasks/BTTask_Wait.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Monster/AI/NF_MonsterAIController.h"
#include "Monster/NF_Monster.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_MonsterDownedTargetTest,
	"NF.Monster.Targeting.Downed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_MonsterDownedTargetTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false)
		.CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(true)
		.ShouldSimulatePhysics(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
		ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};

	UBehaviorTree* Tree = NewObject<UBehaviorTree>();
	Tree->BlackboardAsset = LoadObject<UBlackboardData>(nullptr,
		TEXT("/Game/ProjectNF/Dev/Monster/AI/Blackboards/BB_NF_Monster.BB_NF_Monster"));
	if (!TestNotNull(TEXT("Monster blackboard asset is present"), Tree->BlackboardAsset.Get())) { return false; }
	Tree->RootNode = NewObject<UBTComposite_Selector>(Tree);
	Tree->RootNode->Children.AddDefaulted_GetRef().ChildTask = NewObject<UBTTask_Wait>(Tree);

	auto* Monster = World->SpawnActor<ANF_Monster>();
	auto* Controller = World->SpawnActor<ANF_MonsterAIController>();
	FindFProperty<FObjectPropertyBase>(ANF_MonsterAIController::StaticClass(), TEXT("MonsterBehaviorTree"))
		->SetObjectPropertyValue_InContainer(Controller, Tree);
	Controller->Possess(Monster);
	UBlackboardComponent* Blackboard = Controller->GetBlackboardComponent();
	if (!TestNotNull(TEXT("The monster is using its blackboard"), Blackboard)) { return false; }

	const auto SpawnPlayer = [World](const FVector& Location)
	{
		ACharacter* Player = World->SpawnActor<ACharacter>(Location, FRotator::ZeroRotator);
		World->SpawnActor<APlayerController>()->Possess(Player);
		Player->SetPlayerState(World->SpawnActor<APlayerState>());
		auto* ASC = NewObject<UAbilitySystemComponent>(Player);
		Player->AddInstanceComponent(ASC);
		ASC->RegisterComponent();
		ASC->InitAbilityActorInfo(Player, Player);
		return Player;
	};
	auto* FirstPlayer = SpawnPlayer(FVector(200.0, 0.0, 0.0));
	auto* SecondPlayer = SpawnPlayer(FVector(400.0, 0.0, 0.0));
	auto* FirstASC = FirstPlayer->FindComponentByClass<UAbilitySystemComponent>();
	auto* SecondASC = SecondPlayer->FindComponentByClass<UAbilitySystemComponent>();
	const auto UpdateMonster = [World]()
	{
		++GFrameCounter;
		World->GetTimerManager().Tick(0.01f);
		++GFrameCounter;
		World->GetTimerManager().Tick(0.26f);
	};

	Controller->ApplyDamageAggro(FirstPlayer);
	TestTrue(TEXT("Living attacker becomes the target"), Controller->GetCurrentTargetActor() == FirstPlayer);
	FirstASC->AddLooseGameplayTag(NFTag_LifeState::State_Life_Downed);
	TestNull(TEXT("Attack queries reject a downed target immediately"), Controller->GetCurrentTargetActor());
	UpdateMonster();
	TestNull(TEXT("The blackboard target is cleared"), Blackboard->GetValueAsObject(TEXT("TargetActor")));
	TestFalse(TEXT("Downed player's damage aggro is removed"), Controller->HasPersistentDamageAggro());
	TestFalse(TEXT("Line of sight is cleared"), Blackboard->GetValueAsBool(TEXT("HasLineOfSight")));
	Controller->ApplyDamageAggro(FirstPlayer);
	TestNull(TEXT("Damage from a downed player does not reacquire aggro"), Controller->GetCurrentTargetActor());

	FirstASC->RemoveLooseGameplayTag(NFTag_LifeState::State_Life_Downed);
	Controller->ApplyDamageAggro(FirstPlayer);
	Controller->ApplyDamageAggro(SecondPlayer);
	TestTrue(TEXT("First eligible attacker keeps aggro"), Controller->GetCurrentTargetActor() == FirstPlayer);
	FirstASC->AddLooseGameplayTag(NFTag_LifeState::State_Life_Downed);
	UpdateMonster();
	TestTrue(TEXT("Another living attacker keeps their aggro"), Controller->GetCurrentTargetActor() == SecondPlayer);
	SecondASC->AddLooseGameplayTag(NFTag_LifeState::State_Life_Dead);
	UpdateMonster();
	TestNull(TEXT("Dead players also lose the blackboard target"), Blackboard->GetValueAsObject(TEXT("TargetActor")));
	return true;
}
#endif
