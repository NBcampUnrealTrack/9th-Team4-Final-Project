#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "CoreGlobals.h"
#include "GameFramework/Pawn.h"
#include "Player/State/NF_PlayerState.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "GAS/Attributes/NF_KeyHolderAttributeSet.h"
#include "GAS/Effects/NFGE_Bleed.h"
#include "GAS/Tags/NFTag_Player.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_BleedingRounds.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_BleedingRoundsTest, "NF.Skills.BleedingRounds.SourceStacksAndPeriodicDamage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_BleedingRoundsTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	const auto MakePlayer = [World](int32 Team)
	{
		auto* Pawn = World->SpawnActor<APawn>();
		auto* State = World->SpawnActor<ANF_PlayerState>();
		State->NF_TeamID = Team;
		Pawn->SetPlayerState(State);
		auto* ASC = State->GetAbilitySystemComponent();
		ASC->InitAbilityActorInfo(State, Pawn);
		if (!ASC->GetSet<UNF_PlayerStatusAttribute>())
		{
			ASC->AddAttributeSetSubobject(NewObject<UNF_PlayerStatusAttribute>(State));
		}
		if (!ASC->GetSet<UNF_KeyHolderAttributeSet>())
		{
			ASC->AddAttributeSetSubobject(NewObject<UNF_KeyHolderAttributeSet>(State));
		}
		ASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetMaxHealthAttribute(), 1000.f);
		ASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetHealthAttribute(), 1000.f);
		ASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetShieldAttribute(), 0.f);
		return ASC;
	};
	auto* SourceA = MakePlayer(1);
	auto* SourceB = MakePlayer(1);
	auto* Enemy = MakePlayer(2);
	const auto AbilityA = SourceA->GiveAbility(FGameplayAbilitySpec(UNFGA_BleedingRounds::StaticClass(), 1));
	const auto AbilityB = SourceB->GiveAbility(FGameplayAbilitySpec(UNFGA_BleedingRounds::StaticClass(), 1));
	auto* SpecA = SourceA->FindAbilitySpecFromHandle(AbilityA);
	auto* GA = SpecA ? Cast<UNFGA_BleedingRounds>(SpecA->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("Passive instance"), GA))
	{
		GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
	}
	GA->MaxStacks = 3;
	TestFalse(TEXT("Self cannot bleed"), GA->TryApplyBleed(SourceA->GetAvatarActor_Direct()));
	TestFalse(TEXT("Ally cannot bleed"), GA->TryApplyBleed(SourceB->GetAvatarActor_Direct()));

	const auto FindBleed = [Enemy](UAbilitySystemComponent* Source)
	{
		for (const auto Handle : Enemy->GetActiveEffects(FGameplayEffectQuery()))
		{
			const auto* Active = Enemy->GetActiveGameplayEffect(Handle);
			if (Active && Active->Spec.Def->IsA<UNFGE_Bleed>()
				&& Active->Spec.GetContext().GetOriginalInstigatorAbilitySystemComponent() == Source) { return Handle; }
		}
		return FActiveGameplayEffectHandle();
	};
	const auto Hit = [Enemy](UAbilitySystemComponent* Source)
	{
		auto* Effect = NewObject<UGameplayEffect>(GetTransientPackage());
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		auto& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UNF_PlayerStatusAttribute::GetInComingDamageAttribute();
		Modifier.ModifierOp = EGameplayModOp::AddBase;
		Modifier.ModifierMagnitude = FScalableFloat(1.f);
		FGameplayEffectSpec Spec(Effect, Source->MakeEffectContext(), 1.f);
		Source->ApplyGameplayEffectSpecToTarget(Spec, Enemy);
	};
	const auto Health = UNF_PlayerStatusAttribute::GetHealthAttribute();
	Hit(SourceA);
	const auto BleedA = FindBleed(SourceA);
	TestTrue(TEXT("Damage notification applies bleed automatically"), BleedA.IsValid());
	TestEqual(TEXT("No immediate bleed tick"), Enemy->GetNumericAttribute(Health), 999.f);
	Hit(SourceA); Hit(SourceA); Hit(SourceA);
	TestEqual(TEXT("GA cap limits real ASC stack count"), Enemy->GetCurrentStackCount(BleedA), 3);
	const float BeforeTick = Enemy->GetNumericAttribute(Health);
	// GAS의 실제 주기 타이머를 진행한다. 내부 protected 실행 함수는 직접 호출하지 않는다.
	++GFrameCounter;
	World->GetTimerManager().Tick(.01f);
	++GFrameCounter;
	World->GetTimerManager().Tick(1.01f);
	TestEqual(TEXT("Three stacks deal 2 times 3, not 2 times 9"), Enemy->GetNumericAttribute(Health), BeforeTick - 6.f);
	TestEqual(TEXT("Bleed ticks cannot add bleed stacks"), Enemy->GetCurrentStackCount(BleedA), 3);

	Enemy->ModifyActiveEffectStartTime(BleedA, -2.f);
	float BeforeRefresh = 0.f, Duration = 0.f;
	Enemy->GetGameplayEffectStartTimeAndDuration(BleedA, BeforeRefresh, Duration);
	Hit(SourceA);
	float AfterRefresh = 0.f;
	Enemy->GetGameplayEffectStartTimeAndDuration(BleedA, AfterRefresh, Duration);
	TestTrue(TEXT("Hit at max stacks refreshes duration"), AfterRefresh > BeforeRefresh);
	TestEqual(TEXT("Duration comes from GA"), Duration, 5.f);

	Hit(SourceB);
	const auto BleedB = FindBleed(SourceB);
	TestTrue(TEXT("Second source owns a distinct GE"), BleedB.IsValid() && BleedB != BleedA);
	TestEqual(TEXT("Second source begins at one stack"), Enemy->GetCurrentStackCount(BleedB), 1);
	SourceA->ClearAbility(AbilityA);
	Hit(SourceA);
	TestEqual(TEXT("Unequip stops adding stacks and keeps existing DOT"), Enemy->GetCurrentStackCount(BleedA), 3);

	// 실제 로그와 같은 초기화 순서: 테스트 GA 부여 뒤 PlayerState ASC가 준비된다.
	auto* LateMainASC = MakePlayer(1);
	auto* LatePawn = LateMainASC->GetAvatarActor_Direct();
	auto* LateState = LateMainASC->GetOwnerActor();
	LateMainASC->ClearActorInfo();
	auto* LateTestASC = NewObject<UAbilitySystemComponent>(LatePawn);
	LatePawn->AddInstanceComponent(LateTestASC);
	LateTestASC->RegisterComponent();
	LateTestASC->InitAbilityActorInfo(LatePawn, LatePawn);
	const auto LateAbility = LateTestASC->GiveAbility(FGameplayAbilitySpec(UNFGA_BleedingRounds::StaticClass(), 1));
	auto* LateSpec = LateTestASC->FindAbilitySpecFromHandle(LateAbility);
	auto* LateGA = LateSpec ? Cast<UNFGA_BleedingRounds>(LateSpec->GetPrimaryInstance()) : nullptr;
	if (TestNotNull(TEXT("Late-initialized passive instance"), LateGA))
	{
		TestEqual(TEXT("Only ready test ASC is initially bound"), LateGA->ObservedASCs.Num(), 1);
		LateMainASC->InitAbilityActorInfo(LateState, LatePawn);
		LateGA->RefreshHitBindings();
		TestEqual(TEXT("Refresh adds production ASC after initialization"), LateGA->ObservedASCs.Num(), 2);
		LateGA->RefreshHitBindings();
		TestEqual(TEXT("Refresh does not duplicate delegates"), LateGA->ObservedASCs.Num(), 2);
		Hit(LateMainASC);
		TestEqual(TEXT("Production hit triggers test-ASC passive exactly once"),
			Enemy->GetCurrentStackCount(FindBleed(LateTestASC)), 1);
		LateTestASC->ClearAbility(LateAbility);
		TestEqual(TEXT("Unequip removes all observed bindings"), LateGA->ObservedASCs.Num(), 0);
	}
	Enemy->AddLooseGameplayTag(NFTag_Player::Player_State_Death);
	TestFalse(TEXT("Death removes source A bleed"), FindBleed(SourceA).IsValid());
	TestFalse(TEXT("Death removes source B bleed"), FindBleed(SourceB).IsValid());
	SourceB->ClearAbility(AbilityB);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
