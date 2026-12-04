#if WITH_DEV_AUTOMATION_TESTS
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameplayEffect.h"
#include "GAS/Attributes/NF_MonsterAttributeSet.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Monster/NF_Monster.h"
#include "Monster/NF_MonsterLightningStrike.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_MonsterLightningRoarOverlapTest,
	"NF.Monster.LightningRoar.OverlappingStrikes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_MonsterLightningRoarOverlapTest::RunTest(const FString& Parameters)
{
	int32 FirstPlayerHits = 0;
	int32 SecondPlayerHits = 0;
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false)
		.CreatePhysicsScene(true).CreateNavigation(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
		ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};

	auto* Monster = World->SpawnActor<ANF_Monster>();
	UAbilitySystemComponent* MonsterASC = Monster->GetAbilitySystemComponent();
	MonsterASC->InitAbilityActorInfo(Monster, Monster);
	MonsterASC->AddAttributeSetSubobject(CastChecked<UNF_MonsterAttributeSet>(
		Monster->GetDefaultSubobjectByName(TEXT("MonsterAttributeSet"))));
	MonsterASC->SetNumericAttributeBase(UNF_MonsterAttributeSet::GetAttackPowerAttribute(), 10.0f);

	const auto SpawnPlayer = [World](const FVector& Location, int32& AppliedEffects)
	{
		ACharacter* Player = World->SpawnActor<ACharacter>(Location, FRotator::ZeroRotator);
		World->SpawnActor<APlayerController>()->Possess(Player);
		Player->SetPlayerState(World->SpawnActor<APlayerState>());
		auto* ASC = NewObject<UAbilitySystemComponent>(Player);
		Player->AddInstanceComponent(ASC);
		ASC->RegisterComponent();
		ASC->InitAbilityActorInfo(Player, Player);
		int32* Count = &AppliedEffects;
		ASC->OnGameplayEffectAppliedDelegateToSelf.AddLambda(
			[Count](UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle)
			{
				++*Count;
			});
	};
	SpawnPlayer(FVector(200.0, 0.0, 0.0), FirstPlayerHits);
	SpawnPlayer(FVector(200.0, 150.0, 0.0), SecondPlayerHits);

	using FDamageTargets = ANF_MonsterLightningStrike::FDamageTargets;
	const auto SpawnStrike = [World, Monster](const TSharedRef<FDamageTargets>& DamagedTargets)
	{
		const FTransform Transform(FVector(200.0, 75.0, 0.0));
		auto* Strike = World->SpawnActorDeferred<ANF_MonsterLightningStrike>(
			ANF_MonsterLightningStrike::StaticClass(), Transform, Monster, Monster,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Strike->InitializeStrike(0.05f, 300.0f, 1.0f, UGameplayEffect::StaticClass(), DamagedTargets);
		Strike->FinishSpawning(Transform);
		Strike->DispatchBeginPlay();
	};
	const auto TickStrikes = [World]()
	{
		++GFrameCounter;
		World->GetTimerManager().Tick(0.01f);
		++GFrameCounter;
		World->GetTimerManager().Tick(0.1f);
	};

	const TSharedRef<FDamageTargets> FirstRoar = MakeShared<FDamageTargets>();
	SpawnStrike(FirstRoar);
	SpawnStrike(FirstRoar);
	TickStrikes();
	TestEqual(TEXT("The first player is hit once by overlapping strikes"), FirstPlayerHits, 1);
	TestEqual(TEXT("The same roar can hit a second player once"), SecondPlayerHits, 1);

	SpawnStrike(MakeShared<FDamageTargets>());
	TickStrikes();
	TestEqual(TEXT("A separate roar can hit the first player again"), FirstPlayerHits, 2);
	TestEqual(TEXT("A separate roar can hit the second player again"), SecondPlayerHits, 2);
	return true;
}
#endif
