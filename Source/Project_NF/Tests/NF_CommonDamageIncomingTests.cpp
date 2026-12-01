#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GAS/Effects/NF_CommonDamageEffects.h"
#include "GAS/Effects/NFGE_TacticalSkills.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GAS/Attributes/NF_KeyHolderAttributeSet.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "Player/Data/NF_PlayerDataAsset.h"
#include "Player/State/NF_PlayerState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_CommonDamageIncomingTest, "NF.Combat.CommonDamage.IncomingAndFriendlyFire",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_CommonDamageIncomingTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	const auto Health = UNF_PlayerStatusAttribute::GetHealthAttribute();
	const auto Shield = UNF_PlayerStatusAttribute::GetShieldAttribute();
	const auto MakePlayer = [World, Health, Shield](int32 Team)
	{
		auto* State = World->SpawnActor<ANF_PlayerState>();
		auto* Pawn = World->SpawnActor<APawn>();
		Pawn->SetPlayerState(State);
		State->NF_TeamID = Team;
		State->NF_PlayerDataAsset = NewObject<UNF_PlayerDataAsset>(State);
		State->NF_PlayerDataAsset->Efficiency = 100.f;
		auto* ASC = State->GetAbilitySystemComponent();
		ASC->InitAbilityActorInfo(State, Pawn);
		if (!ASC->GetSet<UNF_PlayerStatusAttribute>()) { ASC->AddAttributeSetSubobject(NewObject<UNF_PlayerStatusAttribute>(State)); }
		if (!ASC->GetSet<UNF_KeyHolderAttributeSet>()) { ASC->AddAttributeSetSubobject(NewObject<UNF_KeyHolderAttributeSet>(State)); }
		ASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetMaxHealthAttribute(), 100.f);
		ASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetMaxShieldAttribute(), 100.f);
		ASC->SetNumericAttributeBase(Health, 100.f);
		ASC->SetNumericAttributeBase(Shield, 20.f);
		ASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetDefenceAttribute(), 0.f);
		ASC->SetNumericAttributeBase(UNF_KeyHolderAttributeSet::GetDamageReductionRateAttribute(), 0.f);
		return ASC;
	};
	auto* Source = MakePlayer(1);
	auto* Ally = MakePlayer(1);
	auto* Enemy = MakePlayer(2);
	const auto ApplyDamage = [Source](UAbilitySystemComponent* Target)
	{
		auto Spec = Source->MakeOutgoingSpec(UNFGE_CommonDamage::StaticClass(), 1.f, Source->MakeEffectContext());
		Spec.Data->SetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, 30.f);
		Source->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target);
	};
	ApplyDamage(Ally);
	TestEqual(TEXT("Ally health is unchanged"), Ally->GetNumericAttribute(Health), 100.f);
	TestEqual(TEXT("Ally shield is unchanged"), Ally->GetNumericAttribute(Shield), 20.f);
	TestEqual(TEXT("Blocked friendly damage does not remain in meta attribute"), Ally->GetNumericAttribute(UNF_PlayerStatusAttribute::GetInComingDamageAttribute()), 0.f);
	ApplyDamage(Enemy);
	TestEqual(TEXT("Enemy shield absorbs damage first"), Enemy->GetNumericAttribute(Shield), 0.f);
	TestEqual(TEXT("Enemy receives remaining damage through AttributeSet"), Enemy->GetNumericAttribute(Health), 90.f);
	Enemy->SetNumericAttributeBase(Health, 100.f);
	Enemy->SetNumericAttributeBase(Shield, 0.f);
	auto Protection = Enemy->MakeOutgoingSpec(UNFGE_DamageReduction::StaticClass(), 1.f, Enemy->MakeEffectContext());
	Protection.Data->SetSetByCallerMagnitude(NFTacticalTags::Duration, 10.f);
	Protection.Data->SetSetByCallerMagnitude(NFTacticalTags::ReductionAmount, .5f);
	Enemy->ApplyGameplayEffectSpecToSelf(*Protection.Data.Get());
	ApplyDamage(Enemy);
	TestEqual(TEXT("Skill damage reduction is applied once"), Enemy->GetNumericAttribute(Health), 85.f);
	Enemy->SetNumericAttributeBase(Health, 100.f);
	Enemy->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetDefenceAttribute(), 100.f);
	ApplyDamage(Enemy);
	TestTrue(TEXT("Defense is calculated once by player AttributeSet"), FMath::IsNearlyEqual(Enemy->GetNumericAttribute(Health), 92.5f));
	return true;
}
#endif
