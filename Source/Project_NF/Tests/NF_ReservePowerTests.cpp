#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Monster/NF_Monster.h"
#include "GamePlay/Combat/Damage/NF_WeaponDamageLibrary.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_ReservePower.h"
#include "Player/Character/NF_Player.h"
#include "Player/Character/NF_PlayerLevelAttribute.h"
#include "Player/State/NF_PlayerState.h"
#include "GAS/Attributes/NF_OffenseAttributeSet.h"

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

	// 실제 플레이어 ASC를 무기 피해 경로로 조회해 양수 보너스의 누락을 잡는다.
	// 빈 확정 빌드는 전체 코스트가 남으며, 장착 비용 차감 자체는 위 계산 테스트가 검증한다.
	auto* Player = World->SpawnActor<ANF_Player>();
	auto* PlayerState = World->SpawnActor<ANF_PlayerState>();
	Player->SetPlayerState(PlayerState);
	auto* PlayerASC = PlayerState->GetAbilitySystemComponent();
	PlayerASC->InitAbilityActorInfo(PlayerState, Player);
	if (!PlayerASC->GetSet<UNF_PlayerLevelAttribute>())
	{
		PlayerASC->AddAttributeSetSubobject(NewObject<UNF_PlayerLevelAttribute>(PlayerState));
	}
	UNF_WeaponDamageLibrary::EnsureOffenseAttributes(PlayerASC);
	PlayerASC->SetNumericAttributeBase(UNF_PlayerLevelAttribute::GetCurrentCostAttribute(), 10.f);
	PlayerASC->SetNumericAttributeBase(UNF_OffenseAttributeSet::GetAttackDamageBonusAttribute(), 10.f);
	PlayerASC->SetNumericAttributeBase(UNF_OffenseAttributeSet::GetLastRoundDamageMultiplierAttribute(), 2.f);
	const auto PlayerHandle = PlayerASC->GiveAbility(FGameplayAbilitySpec(UNFGA_ReservePower::StaticClass(), 1));
	const auto* PlayerReserve = Cast<UNFGA_ReservePower>(PlayerASC->FindAbilitySpecFromHandle(PlayerHandle)->GetPrimaryInstance());
	if (TestNotNull(TEXT("Player ReservePower instance"), PlayerReserve))
	{
		TestEqual(TEXT("Ten remaining cost gives fifty percent"), PlayerReserve->GetDamageBonusPercent(), 50.f);
		TestEqual(TEXT("Normal shot includes reserve bonus after attack bonus"),
			UNF_WeaponDamageLibrary::CalculateShotDamage(Player, 100.f, false), 165.f);
		TestEqual(TEXT("Last round and reserve bonuses both apply once"),
			UNF_WeaponDamageLibrary::CalculateShotDamage(Player, 100.f, true), 330.f);
		PlayerASC->SetNumericAttributeBase(UNF_PlayerLevelAttribute::GetCurrentCostAttribute(), 20.f);
		TestEqual(TEXT("Changed budget affects next shot"), UNF_WeaponDamageLibrary::CalculateShotDamage(Player, 100.f, true), 440.f);
		PlayerASC->SetNumericAttributeBase(UNF_PlayerLevelAttribute::GetCurrentCostAttribute(), 0.f);
		TestEqual(TEXT("No remaining budget gives no reserve bonus"), UNF_WeaponDamageLibrary::CalculateShotDamage(Player, 100.f, true), 220.f);
		PlayerASC->SetNumericAttributeBase(UNF_PlayerLevelAttribute::GetCurrentCostAttribute(), 10.f);
		PlayerASC->ClearAbility(PlayerHandle);
		TestEqual(TEXT("Unequip removes only reserve multiplier"), UNF_WeaponDamageLibrary::CalculateShotDamage(Player, 100.f, true), 220.f);
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
