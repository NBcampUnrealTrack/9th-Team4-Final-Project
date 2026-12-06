#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_RegacyIndomi.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "GAS/Tags/NFTag_Player.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_RegacyIndomiTest, "NF.Skills.RegacyIndomi.PostDeathRecovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_RegacyIndomiTest::RunTest(const FString& Parameters)
{
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	auto* Actor = World->SpawnActor<AActor>();
	auto* ASC = NewObject<UAbilitySystemComponent>(Actor);
	Actor->AddInstanceComponent(ASC); ASC->RegisterComponent(); ASC->InitAbilityActorInfo(Actor, Actor);
	ASC->AddAttributeSetSubobject(NewObject<UNF_PlayerStatusAttribute>(Actor));
	const auto Health = UNF_PlayerStatusAttribute::GetHealthAttribute();
	const auto MaxHealth = UNF_PlayerStatusAttribute::GetMaxHealthAttribute();
	ASC->SetNumericAttributeBase(MaxHealth, 500.f);
	ASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetShieldAttribute(), 0.f);
	ASC->SetNumericAttributeBase(Health, 100.f);
	const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_RegacyIndomi::StaticClass(), 1));
	auto* Spec = ASC->FindAbilitySpecFromHandle(Handle);
	auto* GA = Spec ? Cast<UNFGA_RegacyIndomi>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("Separate legacy passive instance"), GA)) { return false; }
	GA->BindRecovery();
	TestEqual(TEXT("Legacy version never intercepts incoming GE application"), ASC->GameplayEffectApplicationQueries.Num(), 0);
	const auto Hit = [&](float Damage)
	{
		auto* Effect = NewObject<UGameplayEffect>(); Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		auto& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Health; Modifier.ModifierOp = EGameplayModOp::Additive;
		Modifier.ModifierMagnitude = FScalableFloat(-Damage);
		FGameplayEffectSpec DamageSpec(Effect, ASC->MakeEffectContext(), 1.f);
		return ASC->ApplyGameplayEffectSpecToSelf(DamageSpec).WasSuccessfullyApplied();
	};
	const auto PumpRecovery = [&]() { ++GFrameCounter; World->GetTimerManager().Tick(0.01f); };
	TestTrue(TEXT("Nonlethal damage applies"), Hit(10.f));
	TestFalse(TEXT("Nonlethal hit does not queue recovery"), GA->bRecoveryQueued);
	TestTrue(TEXT("Lethal damage is applied rather than blocked"), Hit(200.f));
	TestEqual(TEXT("Health reaches zero before recovery"), ASC->GetNumericAttribute(Health), 0.f);
	TestTrue(TEXT("Recovery is deferred"), GA->bRecoveryQueued);
	ASC->AddLooseGameplayTag(NFTag_LifeState::State_Life_Dead);
	ASC->AddLooseGameplayTag(NFTag_LifeState::State_Life_Downed);
	ASC->AddLooseGameplayTag(NFTag_Player::Player_State_Death, 3);
	ASC->AddLooseGameplayTag(NFTag_Player::Player_State_DownedDeath);
	PumpRecovery();
	TestEqual(TEXT("Recovery sets health to 200, not health plus 200"), ASC->GetNumericAttribute(Health), 200.f);
	TestFalse(TEXT("Dead tag cleared"), ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead));
	TestFalse(TEXT("Downed tag cleared"), ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed));
	TestFalse(TEXT("All loose legacy death counts cleared"), ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death));
	TestFalse(TEXT("Downed death tag cleared"), ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_DownedDeath));
	TestTrue(TEXT("Following lethal hit still applies"), Hit(300.f));
	TestFalse(TEXT("Cooldown prevents another recovery"), GA->bRecoveryQueued);
	PumpRecovery();
	TestEqual(TEXT("Cooldown leaves health at zero"), ASC->GetNumericAttribute(Health), 0.f);
	GA->NextTriggerTime = 0.;
	ASC->SetNumericAttributeBase(MaxHealth, 100.f);
	ASC->SetNumericAttributeBase(Health, 100.f);
	Hit(200.f); PumpRecovery();
	TestEqual(TEXT("Recovery respects max-health clamping without modifying max health"), ASC->GetNumericAttribute(Health), 100.f);
	GA->NextTriggerTime = 0.;
	Hit(200.f);
	ASC->ClearAbility(Handle);
	PumpRecovery();
	TestEqual(TEXT("Unequipping cancels queued recovery"), ASC->GetNumericAttribute(Health), 0.f);
	return true;
}
#endif
