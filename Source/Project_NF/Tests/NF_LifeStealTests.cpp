#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GamePlay/Combat/Damage/NF_DamageLibrary.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_LifeSteal.h"
#include "GAS/Attributes/NF_KeyHolderAttributeSet.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "Player/State/NF_PlayerState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_LifeStealTest, "NF.Skills.LifeSteal.ActualDamageAndHealthOnlyHealing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_LifeStealTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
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
		auto* Pawn = World->SpawnActor<APawn>();
		auto* State = World->SpawnActor<ANF_PlayerState>();
		State->NF_TeamID = Team;
		Pawn->SetPlayerState(State);
		auto* ASC = State->GetAbilitySystemComponent();
		ASC->InitAbilityActorInfo(State, Pawn);
		if (!ASC->GetSet<UNF_PlayerStatusAttribute>()) { ASC->AddAttributeSetSubobject(NewObject<UNF_PlayerStatusAttribute>(State)); }
		if (!ASC->GetSet<UNF_KeyHolderAttributeSet>()) { ASC->AddAttributeSetSubobject(NewObject<UNF_KeyHolderAttributeSet>(State)); }
		ASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetMaxHealthAttribute(), 100.f);
		ASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetMaxShieldAttribute(), 100.f);
		ASC->SetNumericAttributeBase(Health, 100.f);
		ASC->SetNumericAttributeBase(Shield, 0.f);
		return ASC;
	};
	auto* Source = MakePlayer(1);
	auto* Enemy = MakePlayer(2);
	auto* Ally = MakePlayer(1);
	// GA는 테스트 ASC, 실제 HP는 PlayerState ASC에 있는 구성도 검증한다.
	auto* Avatar = Source->GetAvatarActor_Direct();
	auto* TestASC = NewObject<UAbilitySystemComponent>(Avatar);
	Avatar->AddInstanceComponent(TestASC);
	TestASC->RegisterComponent();
	TestASC->InitAbilityActorInfo(Avatar, Avatar);
	const auto Ability = TestASC->GiveAbility(FGameplayAbilitySpec(UNFGA_LifeSteal::StaticClass(), 1));
	auto* Spec = TestASC->FindAbilitySpecFromHandle(Ability);
	auto* Skill = Spec ? Cast<UNFGA_LifeSteal>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("Life steal passive granted"), Skill)) { return false; }
	Skill->bEnableDebugLogs = false;
	const auto Hit = [Source](UAbilitySystemComponent* Target, float Damage, bool bReflected = false)
	{
		auto* Effect = NewObject<UGameplayEffect>();
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		auto& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UNF_PlayerStatusAttribute::GetInComingDamageAttribute();
		Modifier.ModifierOp = EGameplayModOp::AddBase;
		Modifier.ModifierMagnitude = FScalableFloat(Damage);
		FGameplayEffectSpec DamageSpec(Effect, Source->MakeEffectContext(), 1.f);
		if (bReflected) { DamageSpec.AddDynamicAssetTag(NFTag_Skill::Damage_Reflected); }
		UNF_DamageLibrary::ApplyEffectAndReportDamage(Target, DamageSpec);
	};
	Source->SetNumericAttributeBase(Health, 50.f);
	Source->SetNumericAttributeBase(Shield, 40.f);
	Enemy->SetNumericAttributeBase(Shield, 30.f);
	Hit(Enemy, 20.f);
	TestTrue(TEXT("Shield-only damage heals HP"), FMath::IsNearlyEqual(Source->GetNumericAttribute(Health), 54.f));
	TestEqual(TEXT("Life steal never heals shield"), Source->GetNumericAttribute(Shield), 40.f);
	Hit(Enemy, 30.f);
	TestTrue(TEXT("HP and shield losses are added once"), FMath::IsNearlyEqual(Source->GetNumericAttribute(Health), 60.f));
	Enemy->SetNumericAttributeBase(Health, 10.f);
	Hit(Enemy, 150.f);
	TestTrue(TEXT("Overkill heals only from actual ten HP lost"), FMath::IsNearlyEqual(Source->GetNumericAttribute(Health), 62.f));
	Source->SetNumericAttributeBase(Health, 99.f);
	Enemy->SetNumericAttributeBase(Health, 100.f);
	Hit(Enemy, 50.f);
	TestEqual(TEXT("Healing cannot exceed maximum HP"), Source->GetNumericAttribute(Health), 100.f);
	Source->SetNumericAttributeBase(Health, 50.f);
	Hit(Ally, 10.f);
	Hit(Enemy, 10.f, true);
	TestEqual(TEXT("Allied and reflected damage do not heal"), Source->GetNumericAttribute(Health), 50.f);
	TestASC->ClearAbility(Ability);
	Hit(Enemy, 10.f);
	TestEqual(TEXT("Removing passive stops healing"), Source->GetNumericAttribute(Health), 50.f);
	TestEqual(TEXT("Shield remains unchanged throughout"), Source->GetNumericAttribute(Shield), 40.f);
	return true;
}

#endif
