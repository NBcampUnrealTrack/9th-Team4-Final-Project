#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameplayEffect.h"
#include "GAS/Attributes/NF_MonsterAttributeSet.h"
#include "GAS/Attributes/NF_OffenseAttributeSet.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Monster/NF_Monster.h"
#include "Player/Character/NF_PlayerLevelAttribute.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "Player/State/NF_PlayerState.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_EliteKillMaxLevelBuffTest, "NF.Monster.Reward.ExclusiveMaxLevelBuff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_EliteKillMaxLevelBuffTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Init = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Init);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };

	ANF_PlayerState* PlayerState = World->SpawnActor<ANF_PlayerState>();
	APawn* Pawn = World->SpawnActor<APawn>();
	Pawn->SetPlayerState(PlayerState);
	UAbilitySystemComponent* PlayerASC = PlayerState->GetAbilitySystemComponent();
	PlayerASC->InitAbilityActorInfo(PlayerState, Pawn);
	PlayerASC->AddAttributeSetSubobject(CastChecked<UNF_PlayerLevelAttribute>(
		PlayerState->GetDefaultSubobjectByName(TEXT("PlayerLevelAttribute"))));
	PlayerASC->AddAttributeSetSubobject(CastChecked<UNF_PlayerStatusAttribute>(
		PlayerState->GetDefaultSubobjectByName(TEXT("PlayerStatusAttribute"))));
	PlayerASC->SetNumericAttributeBase(UNF_PlayerLevelAttribute::GetMaxLevelAttribute(), 10.0f);
	PlayerASC->SetNumericAttributeBase(UNF_PlayerLevelAttribute::GetCurrentLevelAttribute(), 10.0f);

	UClass* BuffClass = LoadClass<UGameplayEffect>(nullptr, TEXT(
		"/Game/ProjectNF/Dev/Monster/GAS/GE/GE_NF_EliteKillMaxLevelBuff.GE_NF_EliteKillMaxLevelBuff_C"));
	if (!TestNotNull(TEXT("Buff asset class"), BuffClass)) { return false; }
	FGameplayEffectQuery BuffQuery;
	BuffQuery.EffectDefinition = BuffClass;

	UGameplayEffect* LethalDamage = NewObject<UGameplayEffect>();
	FGameplayModifierInfo& Modifier = LethalDamage->Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UNF_MonsterAttributeSet::GetIncomingDamageAttribute();
	Modifier.ModifierOp = EGameplayModOp::AddBase;
	Modifier.ModifierMagnitude = FScalableFloat(100000.0f);

	const FBoolProperty* EliteProperty = FindFProperty<FBoolProperty>(ANF_Monster::StaticClass(), TEXT("bIsEliteMonster"));
	const FEnumProperty* ProfileProperty = FindFProperty<FEnumProperty>(ANF_Monster::StaticClass(), TEXT("AttributeProfile"));
	if (!TestNotNull(TEXT("Elite property"), EliteProperty) || !TestNotNull(TEXT("Profile property"), ProfileProperty))
	{
		return false;
	}

	const auto DefeatElite = [this, World, PlayerASC, LethalDamage, EliteProperty, ProfileProperty](ENF_MonsterAttributeProfile Profile)
	{
		ANF_Monster* Monster = World->SpawnActor<ANF_Monster>();
		EliteProperty->SetPropertyValue_InContainer(Monster, true);
		ProfileProperty->GetUnderlyingProperty()->SetIntPropertyValue(
			ProfileProperty->ContainerPtrToValuePtr<void>(Monster), static_cast<uint64>(Profile));
		UAbilitySystemComponent* MonsterASC = Monster->GetAbilitySystemComponent();
		MonsterASC->AddAttributeSetSubobject(CastChecked<UNF_MonsterAttributeSet>(
			Monster->GetDefaultSubobjectByName(TEXT("MonsterAttributeSet"))));
		Monster->DispatchBeginPlay();
		const FGameplayEffectSpec DamageSpec(LethalDamage, PlayerASC->MakeEffectContext(), 1.0f);
		MonsterASC->ApplyGameplayEffectSpecToSelf(DamageSpec);
		TestTrue(TEXT("Monster was killed"), Monster->IsDead());
		Monster->Destroy();
	};

	const FGameplayAttribute Attack = UNF_OffenseAttributeSet::GetAttackDamageBonusAttribute();
	const FGameplayAttribute Defence = UNF_PlayerStatusAttribute::GetAdditionalDefenceAttribute();
	const float BaseDefence = PlayerASC->GetNumericAttribute(Defence);
	DefeatElite(ENF_MonsterAttributeProfile::Beast);
	TestEqual(TEXT("Beast gives attack"), PlayerASC->GetNumericAttribute(Attack), 3.0f);
	TestEqual(TEXT("Beast does not give defence"), PlayerASC->GetNumericAttribute(Defence), BaseDefence);

	World->Tick(LEVELTICK_All, 0.25f);
	const TArray<float> BeforeRefresh = PlayerASC->GetActiveEffectsTimeRemaining(BuffQuery);
	if (!TestEqual(TEXT("One buff is active"), BeforeRefresh.Num(), 1)) { return false; }
	TestTrue(TEXT("Buff time elapsed"), BeforeRefresh[0] < 60.0f);

	DefeatElite(ENF_MonsterAttributeProfile::Beast);
	TestEqual(TEXT("Repeated Beast does not stack"), PlayerASC->GetNumericAttribute(Attack), 3.0f);
	const TArray<float> AfterRefresh = PlayerASC->GetActiveEffectsTimeRemaining(BuffQuery);
	if (!TestEqual(TEXT("Repeated kill keeps one buff active"), AfterRefresh.Num(), 1)) { return false; }
	TestEqual(TEXT("Repeated kill refreshes to 60 seconds"), AfterRefresh[0], 60.0f);

	DefeatElite(ENF_MonsterAttributeProfile::Lobster);
	TestEqual(TEXT("Lobster replaces attack"), PlayerASC->GetNumericAttribute(Attack), 0.0f);
	TestEqual(TEXT("Lobster gives defence"), PlayerASC->GetNumericAttribute(Defence), BaseDefence + 10.0f);
	DefeatElite(ENF_MonsterAttributeProfile::Beast);
	TestEqual(TEXT("Beast replaces defence"), PlayerASC->GetNumericAttribute(Defence), BaseDefence);
	TestEqual(TEXT("Beast restores attack bonus"), PlayerASC->GetNumericAttribute(Attack), 3.0f);
	TestEqual(TEXT("Switching rewards keeps one buff active"), PlayerASC->GetActiveEffects(BuffQuery).Num(), 1);
	return true;
}

#endif
