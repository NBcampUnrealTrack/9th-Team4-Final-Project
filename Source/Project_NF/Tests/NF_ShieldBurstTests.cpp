#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_ShieldBurst.h"
#include "GAS/Attributes/NF_KeyHolderAttributeSet.h"
#include "GAS/Effects/NF_CommonDamageEffects.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GAS/Tags/NFTag_Skill.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_ShieldBurstTest, "NF.Skills.ShieldBurst.DamageBreakCooldownAndCleanup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_ShieldBurstTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	auto* Owner = World->SpawnActor<AActor>();
	auto* ASC = NewObject<UAbilitySystemComponent>(Owner);
	Owner->AddInstanceComponent(ASC);
	ASC->RegisterComponent();
	ASC->InitAbilityActorInfo(Owner, Owner);
	ASC->AddAttributeSetSubobject(NewObject<UNF_PlayerStatusAttribute>(Owner));
	ASC->AddAttributeSetSubobject(NewObject<UNF_KeyHolderAttributeSet>(Owner));
	const auto Shield = UNF_PlayerStatusAttribute::GetShieldAttribute();
	const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_ShieldBurst::StaticClass(), 1));
	auto* Spec = ASC->FindAbilitySpecFromHandle(Handle);
	auto* Skill = Spec ? Cast<UNFGA_ShieldBurst>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("Granted passive"), Skill)) { return false; }
	// An effect can be observed without assigning a cosmetic GameplayCue asset in this test.
	const auto Modify = [ASC](FGameplayAttribute Attribute, float Amount)
	{
		auto* Effect = NewObject<UGameplayEffect>();
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		auto& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = Attribute;
		Modifier.ModifierOp = EGameplayModOp::AddBase;
		Modifier.ModifierMagnitude = FScalableFloat(Amount);
		FGameplayEffectSpec Damage(Effect, ASC->MakeEffectContext(), 1.f);
		ASC->ApplyGameplayEffectSpecToSelf(Damage);
	};
	ASC->SetNumericAttributeBase(Shield, 20.f);
	ASC->SetNumericAttributeBase(Shield, 0.f);
	TestEqual(TEXT("Direct setters do not trigger"), Skill->NextExplosionTime, 0.0);
	ASC->SetNumericAttributeBase(Shield, 20.f);
	Modify(Shield, -20.f);
	TestEqual(TEXT("Shield consumption GE is not damage"), Skill->NextExplosionTime, 0.0);
	ASC->SetNumericAttributeBase(Shield, 20.f);
	Modify(UNF_PlayerStatusAttribute::GetInComingDamageAttribute(), 10.f);
	TestEqual(TEXT("Partial shield damage does not trigger"), Skill->NextExplosionTime, 0.0);
	Modify(UNF_PlayerStatusAttribute::GetInComingDamageAttribute(), 10.f);
	TestTrue(TEXT("Incoming damage breaking shield triggers"), Skill->NextExplosionTime > World->GetTimeSeconds());
	const double FirstCooldown = Skill->NextExplosionTime;
	ASC->SetNumericAttributeBase(Shield, 10.f);
	Modify(UNF_PlayerStatusAttribute::GetInComingDamageAttribute(), 10.f);
	TestEqual(TEXT("Rebreak during cooldown does not retrigger"), Skill->NextExplosionTime, FirstCooldown);

	Skill->NextExplosionTime = 0.0;
	ASC->SetNumericAttributeBase(Shield, 20.f);
	auto Common = ASC->MakeOutgoingSpec(UNFGE_CommonDamage::StaticClass(), 1.f, ASC->MakeEffectContext());
	Common.Data->SetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, 100.f);
	ASC->ApplyGameplayEffectSpecToSelf(*Common.Data.Get());
	TestTrue(TEXT("Common damage GE breaking shield also triggers"), Skill->NextExplosionTime > World->GetTimeSeconds());
	Skill->NextExplosionTime = 0.0;
	ASC->SetNumericAttributeBase(Shield, 20.f);
	Common.Data->AddDynamicAssetTag(NFTag_Skill::Damage_ShieldBurst);
	ASC->ApplyGameplayEffectSpecToSelf(*Common.Data.Get());
	TestEqual(TEXT("Burst damage does not chain explosions"), Skill->NextExplosionTime, 0.0);
	ASC->ClearAbility(Handle);
	TestFalse(TEXT("Removing passive unbinds shield observer"), Skill->ShieldASC.IsValid());
	return true;
}

#endif
