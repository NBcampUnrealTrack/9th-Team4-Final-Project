#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Monster/NF_Monster.h"
#include "GamePlay/Combat/Damage/NF_WeaponDamageLibrary.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_ReservePower.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_ReservePowerTest, "NF.Skills.ReservePower.ConfirmedCostAndDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_ReservePowerTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	auto* Shooter = World->SpawnActor<ANF_Monster>();
	auto* ASC = Shooter->GetAbilitySystemComponent();
	ASC->InitAbilityActorInfo(Shooter, Shooter);
	const TArray<int32> Costs = {3, 2};
	TestEqual(TEXT("Equipped costs are deducted in GA"), UNFGA_ReservePower::CalculateRemainingCost(10, Costs), 5);
	TestEqual(TEXT("Budget changes alter remaining cost"), UNFGA_ReservePower::CalculateRemainingCost(8, Costs), 3);
	TestEqual(TEXT("Over budget grants no bonus"), UNFGA_ReservePower::CalculateRemainingCost(4, Costs), 0);
	TestEqual(TEXT("Uninitialized budget grants no bonus"), UNFGA_ReservePower::CalculateRemainingCost(0, Costs), 0);
	const TArray<int32> UnknownCost = {3, -1};
	TestEqual(TEXT("Unknown item cost is not free"), UNFGA_ReservePower::CalculateRemainingCost(10, UnknownCost), 0);
	const TArray<int32> LargeCosts = {MAX_int32, MAX_int32};
	TestEqual(TEXT("Cost sum cannot overflow into a bonus"), UNFGA_ReservePower::CalculateRemainingCost(10, LargeCosts), 0);
	const TArray<int32> NoItems;
	TestEqual(TEXT("Empty confirmed build keeps full budget"), UNFGA_ReservePower::CalculateRemainingCost(10, NoItems), 10);
	TestEqual(TEXT("No passive keeps base damage"), UNF_WeaponDamageLibrary::CalculateShotDamage(Shooter, 100.f, false), 100.f);

	const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_ReservePower::StaticClass(), 1));
	auto* Spec = ASC->FindAbilitySpecFromHandle(Handle);
	auto* Passive = Spec ? Cast<UNFGA_ReservePower>(Spec->GetPrimaryInstance()) : nullptr;
	if (TestNotNull(TEXT("Granted passive instance"), Passive))
	{
		TestEqual(TEXT("Avatar without build has no remaining cost"), Passive->GetRemainingCost(), 0);
		TestEqual(TEXT("Missing build grants no damage bonus"), Passive->GetDamageBonusPercent(), 0.f);
		TestEqual(TEXT("Missing build preserves weapon damage"), UNF_WeaponDamageLibrary::CalculateShotDamage(Shooter, 100.f, false), 100.f);
		ASC->ClearAbility(Handle);
		TestEqual(TEXT("Unequip preserves base damage"), UNF_WeaponDamageLibrary::CalculateShotDamage(Shooter, 100.f, false), 100.f);
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
