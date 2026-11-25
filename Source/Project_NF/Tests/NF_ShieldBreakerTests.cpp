#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "GAS/Attributes/NF_KeyHolderAttributeSet.h"
#include "GAS/Effects/NF_CommonDamageEffects.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "GAS/Effects/NFGE_ShieldBreakerDamage.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_ShieldBreaker.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_ShieldBreakerTest, "NF.Skills.ShieldBreaker.ShieldOnlyAndHitTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_ShieldBreakerTest::RunTest(const FString& Parameters)
{
	const auto Split = UNFGA_ShieldBreaker::SplitDamage(100.f, 50.f, 1.5f);
	TestEqual(TEXT("Shield loss is capped by actual shield"), Split.ShieldDamage, 50.f);
	TestTrue(TEXT("Bonus damage never spills into health"), FMath::IsNearlyEqual(Split.HealthDamage, 66.66667f));
	TestEqual(TEXT("No shield keeps original health damage"), UNFGA_ShieldBreaker::SplitDamage(100.f, 0.f, 1.5f).HealthDamage, 100.f);
	TestEqual(TEXT("Large shield prevents health loss"), UNFGA_ShieldBreaker::SplitDamage(100.f, 200.f, 1.5f).HealthDamage, 0.f);
	TestEqual(TEXT("No bonus preserves old split"), UNFGA_ShieldBreaker::SplitDamage(100.f, 50.f, 1.f).HealthDamage, 50.f);
	TestEqual(TEXT("Zero damage does not consume shield"), UNFGA_ShieldBreaker::SplitDamage(0.f, 50.f, 2.f).ShieldDamage, 0.f);

	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	const auto MakeASC = [World]()
	{
		auto* Actor = World->SpawnActor<AActor>();
		auto* ASC = NewObject<UAbilitySystemComponent>(Actor);
		Actor->AddInstanceComponent(ASC);
		ASC->RegisterComponent();
		ASC->InitAbilityActorInfo(Actor, Actor);
		ASC->AddAttributeSetSubobject(NewObject<UNF_PlayerStatusAttribute>(Actor));
		ASC->AddAttributeSetSubobject(NewObject<UNF_KeyHolderAttributeSet>(Actor));
		return ASC;
	};
	auto* Source = MakeASC();
	auto* Target = MakeASC();
	const auto Health = UNF_PlayerStatusAttribute::GetHealthAttribute();
	const auto Shield = UNF_PlayerStatusAttribute::GetShieldAttribute();
	Target->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetMaxHealthAttribute(), 1000.f);
	Target->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetMaxShieldAttribute(), 1000.f);
	const auto ResetTarget = [Target, Health, Shield](float ShieldValue)
	{
		Target->SetNumericAttributeBase(Health, 1000.f);
		Target->SetNumericAttributeBase(Shield, ShieldValue);
	};

	auto* IncomingEffect = NewObject<UGameplayEffect>(GetTransientPackage());
	IncomingEffect->DurationPolicy = EGameplayEffectDurationType::Instant;
	auto& Modifier = IncomingEffect->Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UNF_PlayerStatusAttribute::GetInComingDamageAttribute();
	Modifier.ModifierOp = EGameplayModOp::AddBase;
	Modifier.ModifierMagnitude = FScalableFloat(100.f);
	FGameplayEffectSpec Incoming(IncomingEffect, Source->MakeEffectContext(), 1.f);
	const auto Ability = Source->GiveAbility(FGameplayAbilitySpec(UNFGA_ShieldBreaker::StaticClass(), 1));
	TestEqual(TEXT("One granted passive counted once"), UNFGA_ShieldBreaker::GetDamageMultiplier(Source), 1.5f);
	ResetTarget(50.f);
	Source->ApplyGameplayEffectSpecToTarget(Incoming, Target);
	TestEqual(TEXT("Incoming damage destroys shield"), Target->GetNumericAttribute(Shield), 0.f);
	TestTrue(TEXT("Existing IncomingDamage remains unchanged"), FMath::IsNearlyEqual(Target->GetNumericAttribute(Health), 950.f, .001f));

	ResetTarget(200.f);
	Source->ApplyGameplayEffectSpecToTarget(Incoming, Target);
	TestEqual(TEXT("Existing IncomingDamage does not gain a bonus"), Target->GetNumericAttribute(Shield), 100.f);
	TestEqual(TEXT("Shield-only hit leaves health intact"), Target->GetNumericAttribute(Health), 1000.f);

	ResetTarget(50.f);
	auto Common = Source->MakeOutgoingSpec(UNFGE_ShieldBreakerDamage::StaticClass(), 1.f, Source->MakeEffectContext());
	Common.Data->SetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, 100.f);
	Source->ApplyGameplayEffectSpecToTarget(*Common.Data.Get(), Target);
	TestEqual(TEXT("Dedicated GE destroys shield"), Target->GetNumericAttribute(Shield), 0.f);
	TestTrue(TEXT("Dedicated GE boosts only shield damage"), FMath::IsNearlyEqual(Target->GetNumericAttribute(Health), 933.3333f, .001f));

	ResetTarget(200.f);
	Source->ApplyGameplayEffectSpecToTarget(*Common.Data.Get(), Target);
	TestEqual(TEXT("Dedicated GE consumes 150 shield"), Target->GetNumericAttribute(Shield), 50.f);
	TestEqual(TEXT("Dedicated shield-only hit does not touch health"), Target->GetNumericAttribute(Health), 1000.f);
	ResetTarget(0.f);
	Source->ApplyGameplayEffectSpecToTarget(*Common.Data.Get(), Target);
	TestEqual(TEXT("Dedicated GE has no health bonus without shield"), Target->GetNumericAttribute(Health), 900.f);

	ResetTarget(50.f);
	auto OriginalCommon = Source->MakeOutgoingSpec(UNFGE_CommonDamage::StaticClass(), 1.f, Source->MakeEffectContext());
	OriginalCommon.Data->SetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, 100.f);
	Source->ApplyGameplayEffectSpecToTarget(*OriginalCommon.Data.Get(), Target);
	TestEqual(TEXT("Original CommonDamage remains unchanged"), Target->GetNumericAttribute(Health), 950.f);

	Source->ClearAbility(Ability);
	ResetTarget(50.f);
	Source->ApplyGameplayEffectSpecToTarget(*Common.Data.Get(), Target);
	TestEqual(TEXT("Removing passive changes already-created dedicated spec at hit time"), Target->GetNumericAttribute(Health), 950.f);
	TestEqual(TEXT("Missing attacker grants no multiplier"), UNFGA_ShieldBreaker::GetDamageMultiplier(nullptr), 1.f);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
