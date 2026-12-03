#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameplayEffect.h"
#include "GamePlay/Combat/Boss/NF_BossAttributeSet.h"
#include "GamePlay/Combat/Components/NF_BeamTargetingComponent.h"
#include "GamePlay/Combat/Damage/NF_DamageLibrary.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/State/NF_PlayerState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_BeamHitFeedbackTest, "NF.Skills.Beam.DamageConfirmedHitFeedback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_BeamHitFeedbackTest::RunTest(const FString& Parameters)
{
    const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
        .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
    if (!TestNotNull(TEXT("World"), World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
    auto* Controller = World->SpawnActor<ANF_PlayerController>();
    auto* Source = World->SpawnActor<APawn>();
    Controller->Possess(Source);
    auto* State = World->SpawnActor<ANF_PlayerState>();
    Source->SetPlayerState(State);
    State->NF_TeamID = 1;
    auto* SourceASC = State->GetAbilitySystemComponent();
    SourceASC->InitAbilityActorInfo(State, Source);
    auto* Execution = World->SpawnActor<AActor>();
    auto* Beam = NewObject<UNF_BeamTargetingComponent>(Execution);
    Execution->AddInstanceComponent(Beam); Beam->RegisterComponent();
    auto Context = SourceASC->MakeEffectContext();
    Context.AddSourceObject(Execution);
    auto* Effect = NewObject<UGameplayEffect>();
    Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
    FGameplayEffectSpec Spec(Effect, Context, 1.f);
    auto* NPC = World->SpawnActor<AActor>();
    Beam->HandleDamageResolved(Source, NPC, 10.f, 0.f, Spec);
    TestTrue(TEXT("NPC health damage sends feedback"), Beam->NextHitFeedbackTime > 0.);
    Beam->NextHitFeedbackTime = 0.;
    Beam->HandleDamageResolved(Source, NPC, 0.f, 0.f, Spec);
    TestEqual(TEXT("Zero actual damage does not send feedback"), Beam->NextHitFeedbackTime, 0.);
    auto* Ally = World->SpawnActor<APawn>();
    auto* AllyState = World->SpawnActor<ANF_PlayerState>();
    AllyState->NF_TeamID = 1; Ally->SetPlayerState(AllyState);
    Beam->HandleDamageResolved(Source, Ally, 10.f, 0.f, Spec);
    TestEqual(TEXT("Ally feedback is suppressed"), Beam->NextHitFeedbackTime, 0.);
    AllyState->NF_TeamID = 2;
    Beam->HandleDamageResolved(Source, Ally, 0.f, 10.f, Spec);
    TestTrue(TEXT("Enemy shield damage sends feedback"), Beam->NextHitFeedbackTime > 0.);
    Beam->NextHitFeedbackTime = 0.;
    auto OtherContext = SourceASC->MakeEffectContext();
    OtherContext.AddSourceObject(NPC);
    FGameplayEffectSpec OtherSpec(Effect, OtherContext, 1.f);
    Beam->HandleDamageResolved(Source, Ally, 10.f, 0.f, OtherSpec);
    TestEqual(TEXT("Another attack cannot trigger this beam"), Beam->NextHitFeedbackTime, 0.);
    auto* Boss = World->SpawnActor<AActor>();
    auto* BossASC = NewObject<UAbilitySystemComponent>(Boss);
    Boss->AddInstanceComponent(BossASC); BossASC->RegisterComponent(); BossASC->InitAbilityActorInfo(Boss, Boss);
    BossASC->AddAttributeSetSubobject(NewObject<UNF_BossAttributeSet>(Boss));
    BossASC->SetNumericAttributeBase(UNF_BossAttributeSet::GetMaxHealthAttribute(), 100.f);
    BossASC->SetNumericAttributeBase(UNF_BossAttributeSet::GetHealthAttribute(), 100.f);
    FGameplayModifierInfo Damage;
    Damage.Attribute = UNF_BossAttributeSet::GetIncomingDamageAttribute();
    Damage.ModifierOp = EGameplayModOp::Additive;
    Damage.ModifierMagnitude = FScalableFloat(25.f);
    Effect->Modifiers.Add(Damage);
    FGameplayEffectSpec BossSpec(Effect, Context, 1.f);
    float ReportedLoss = 0.f;
    const auto ReportHandle = UNF_DamageLibrary::OnDamageResolved().AddLambda(
        [&](AActor* Attacker, AActor* Victim, float HealthDamage, float ShieldDamage, const FGameplayEffectSpec& AppliedSpec)
        {
            if (Victim == Boss) { ReportedLoss = HealthDamage; }
            Beam->HandleDamageResolved(Attacker, Victim, HealthDamage, ShieldDamage, AppliedSpec);
        });
    ON_SCOPE_EXIT { UNF_DamageLibrary::OnDamageResolved().Remove(ReportHandle); };
    UNF_DamageLibrary::ApplyEffectAndReportDamage(BossASC, BossSpec);
    TestEqual(TEXT("Boss actual health loss is reported"), ReportedLoss, 25.f);
    TestTrue(TEXT("Boss damage reaches beam feedback"), Beam->NextHitFeedbackTime > 0.);
    return true;
}
#endif
