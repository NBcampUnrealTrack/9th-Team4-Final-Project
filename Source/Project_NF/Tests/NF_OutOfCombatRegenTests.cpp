#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameplayEffect.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "GAS/Attributes/NF_KeyHolderAttributeSet.h"
#include "GAS/Tags/NFTag_Player.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GamePlay/Combat/Skill/Passive/Utility/NFGA_OutOfCombatRegen.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_OutOfCombatRegenTest, "NF.Skills.OutOfCombatRegen.CombatResetAndFixedHealing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_OutOfCombatRegenTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Actor = World->SpawnActor<AActor>();
	auto* ASC = NewObject<UAbilitySystemComponent>(Actor);
	Actor->AddInstanceComponent(ASC); ASC->RegisterComponent(); ASC->InitAbilityActorInfo(Actor, Actor);
	ASC->AddAttributeSetSubobject(NewObject<UNF_PlayerStatusAttribute>(Actor));
	ASC->AddAttributeSetSubobject(NewObject<UNF_KeyHolderAttributeSet>(Actor));
	auto* Weapons = NewObject<UNF_WeaponComponent>(Actor);
	Actor->AddInstanceComponent(Weapons); Weapons->RegisterComponent();
	const auto Health = UNF_PlayerStatusAttribute::GetHealthAttribute();
	const auto Shield = UNF_PlayerStatusAttribute::GetShieldAttribute();
	ASC->SetNumericAttributeBase(Shield, 0.f);
	ASC->SetNumericAttributeBase(Health, 50.f);
	const auto Ability = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_OutOfCombatRegen::StaticClass(), 1));
	auto* Spec = ASC->FindAbilitySpecFromHandle(Ability);
	auto* GA = Spec ? Cast<UNFGA_OutOfCombatRegen>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("Regen instance"), GA))
	{
		GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
	}
	GA->OutOfCombatTime = .5f;
	GA->HealInterval = .3f;
	GA->HealAmount = 7.f;
	GA->NotifyCombatActivity();
	const auto Advance = [World, GA](float Seconds)
	{
		World->Tick(LEVELTICK_TimeOnly, Seconds);
		GA->UpdateRegen();
	};
	Advance(.4f);
	TestEqual(TEXT("Cannot heal before idle delay"), ASC->GetNumericAttribute(Health), 50.f);
	Advance(.11f);
	TestEqual(TEXT("First heal follows idle delay"), ASC->GetNumericAttribute(Health), 57.f);
	Advance(.1f);
	TestEqual(TEXT("Cannot heal again before interval"), ASC->GetNumericAttribute(Health), 57.f);
	FNF_BuffStatusEntry Status;
	TestTrue(TEXT("Regen remains visible between healing ticks"), GA->GetBuffStatus(Status));
	Weapons->OnShotFired.Broadcast(Actor, nullptr, false);
	Advance(.4f);
	TestEqual(TEXT("Missed shot still restarts idle delay"), ASC->GetNumericAttribute(Health), 57.f);
	Advance(.11f);
	TestEqual(TEXT("Heal resumes after no attacks"), ASC->GetNumericAttribute(Health), 64.f);

	ASC->SetNumericAttributeBase(Shield, 20.f);
	auto* Damage = NewObject<UGameplayEffect>(GetTransientPackage());
	Damage->DurationPolicy = EGameplayEffectDurationType::Instant;
	auto& Modifier = Damage->Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UNF_PlayerStatusAttribute::GetInComingDamageAttribute();
	Modifier.ModifierOp = EGameplayModOp::AddBase;
	Modifier.ModifierMagnitude = FScalableFloat(5.f);
	FGameplayEffectSpec DamageSpec(Damage, ASC->MakeEffectContext(), 1.f);
	ASC->ApplyGameplayEffectSpecToSelf(DamageSpec);
	TestEqual(TEXT("Shield absorbs the hit"), ASC->GetNumericAttribute(Shield), 15.f);
	Advance(.4f);
	TestEqual(TEXT("Shield-only damage restarts idle delay"), ASC->GetNumericAttribute(Health), 64.f);
	Advance(.11f);
	TestEqual(TEXT("Healing does not reset its own combat timer"), ASC->GetNumericAttribute(Health), 71.f);
	Advance(.31f);
	TestEqual(TEXT("Repeated fixed heals use configured interval"), ASC->GetNumericAttribute(Health), 78.f);

	ASC->AddLooseGameplayTag(NFTag_Player::Player_State_Attack);
	Advance(.6f);
	TestEqual(TEXT("Held attack blocks regen"), ASC->GetNumericAttribute(Health), 78.f);
	ASC->RemoveLooseGameplayTag(NFTag_Player::Player_State_Attack);
	Advance(.4f);
	TestEqual(TEXT("Attack end still waits idle delay"), ASC->GetNumericAttribute(Health), 78.f);
	Advance(.11f);
	TestEqual(TEXT("Regen restarts after attack ends"), ASC->GetNumericAttribute(Health), 85.f);

	ASC->SetNumericAttributeBase(Health, 98.f);
	GA->LastCombatTime = World->GetTimeSeconds() - 1.0;
	GA->NextHealTime = World->GetTimeSeconds();
	GA->UpdateRegen();
	TestEqual(TEXT("Fixed heal never exceeds maximum health"), ASC->GetNumericAttribute(Health), 100.f);
	TestFalse(TEXT("Full health hides regen buff"), GA->GetBuffStatus(Status));
	ASC->AddLooseGameplayTag(NFTag_LifeState::State_Life_Downed);
	ASC->SetNumericAttributeBase(Shield, 0.f);
	ASC->SetNumericAttributeBase(Health, 40.f);
	Advance(1.f);
	TestEqual(TEXT("Downed player cannot heal"), ASC->GetNumericAttribute(Health), 40.f);
	ASC->RemoveLooseGameplayTag(NFTag_LifeState::State_Life_Downed);
	ASC->ClearAbility(Ability);
	Advance(1.f);
	TestEqual(TEXT("Unequip stops regeneration"), ASC->GetNumericAttribute(Health), 40.f);
	TestEqual(TEXT("Unequip removes observed bindings"), GA->ObservedASCs.Num(), 0);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
