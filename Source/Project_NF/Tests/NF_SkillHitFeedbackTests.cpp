#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameplayEffect.h"
#include "GamePlay/Combat/Boss/NF_BossAttributeSet.h"
#include "GamePlay/Combat/Components/NF_SkillHitFeedbackComponent.h"
#include "GamePlay/Combat/Damage/NF_DamageLibrary.h"
#include "GamePlay/Combat/Projectiles/NF_AirStrikeBomb.h"
#include "GamePlay/Combat/Projectiles/NF_Grenade.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/State/NF_PlayerState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_SkillHitFeedbackTest, "NF.Skills.HitFeedback.DamageAndOwnership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_SkillHitFeedbackTest::RunTest(const FString& Parameters)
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
	auto* Execution = World->SpawnActor<ANF_SkillExecutionActor>();
	auto* Grenade = World->SpawnActor<ANF_Grenade>();
	auto* Bomb = World->SpawnActor<ANF_AirStrikeBomb>();
	auto* Feedback = Execution->FindComponentByClass<UNF_SkillHitFeedbackComponent>();
	auto* BombFeedback = Bomb->FindComponentByClass<UNF_SkillHitFeedbackComponent>();
	if (!TestNotNull(TEXT("Execution has feedback by default"), Feedback)
		|| !TestNotNull(TEXT("Bomb has feedback by default"), BombFeedback)
		|| !TestNotNull(TEXT("Grenade has feedback by default"), Grenade->FindComponentByClass<UNF_SkillHitFeedbackComponent>())) { return false; }
	auto Context = SourceASC->MakeEffectContext();
	Context.AddSourceObject(Source);
	auto* Effect = NewObject<UGameplayEffect>();
	Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayEffectSpecHandle Original(new FGameplayEffectSpec(Effect, Context, 1.f));
	const auto Owned = UNF_SkillHitFeedbackComponent::MakeOwnedDamageSpec(Execution, Original);
	const auto BombSpec = UNF_SkillHitFeedbackComponent::MakeOwnedDamageSpec(Bomb, Original);
	TestTrue(TEXT("Original context is unchanged"), Original.Data->GetContext().GetSourceObject() == Source);
	TestTrue(TEXT("Each projectile keeps its own context"), Owned.Data->GetContext().GetSourceObject() == Execution
		&& BombSpec.Data->GetContext().GetSourceObject() == Bomb);
	TestTrue(TEXT("Attacker ASC is preserved"), BombSpec.Data->GetContext().GetOriginalInstigatorAbilitySystemComponent() == SourceASC);
	auto* Victim = World->SpawnActor<APawn>();
	auto* VictimState = World->SpawnActor<ANF_PlayerState>();
	Victim->SetPlayerState(VictimState);
	VictimState->NF_TeamID = 1;
	TestFalse(TEXT("Allies do not notify"), Feedback->TryNotifyHit(Source, Victim, 10.f, 0.f, *Owned.Data));
	TestFalse(TEXT("Self damage does not notify"), Feedback->TryNotifyHit(Source, Source, 10.f, 0.f, *Owned.Data));
	VictimState->NF_TeamID = 2;
	TestFalse(TEXT("No actual loss does not notify"), Feedback->TryNotifyHit(Source, Victim, 0.f, 0.f, *Owned.Data));
	TestFalse(TEXT("Another source object does not notify"), Feedback->TryNotifyHit(Source, Victim, 10.f, 0.f, *BombSpec.Data));
	Feedback->bEnableHitFeedback = false;
	TestFalse(TEXT("Feedback can be disabled"), Feedback->TryNotifyHit(Source, Victim, 10.f, 0.f, *Owned.Data));
	Feedback->bEnableHitFeedback = true;
	TestTrue(TEXT("Enemy shield loss notifies"), Feedback->TryNotifyHit(Source, Victim, 0.f, 10.f, *Owned.Data));
	TestFalse(TEXT("Simultaneous bombs share the attacker interval"), BombFeedback->TryNotifyHit(Source, Victim, 10.f, 0.f, *BombSpec.Data));

	// 별도 공격자로 실제 피해 보고 경로를 검증한다. 적중 알림 제한에 영향받지 않는다.
	auto* OtherController = World->SpawnActor<ANF_PlayerController>();
	auto* OtherSource = World->SpawnActor<APawn>();
	OtherController->Possess(OtherSource);
	auto* OtherState = World->SpawnActor<ANF_PlayerState>();
	OtherSource->SetPlayerState(OtherState);
	OtherState->NF_TeamID = 1;
	auto* OtherASC = OtherState->GetAbilitySystemComponent();
	OtherASC->InitAbilityActorInfo(OtherState, OtherSource);
	auto BossContext = OtherASC->MakeEffectContext();
	BossContext.AddSourceObject(Execution);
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
	FGameplayEffectSpec BossSpec(Effect, BossContext, 1.f);
	bool bBossNotified = false;
	float ReportedLoss = 0.f;
	const auto Delegate = UNF_DamageLibrary::OnDamageResolved().AddLambda(
		[&](AActor* Attacker, AActor* Target, float Health, float Shield, const FGameplayEffectSpec& Spec)
		{
			if (Target == Boss)
			{
				ReportedLoss = Health;
				bBossNotified = Feedback->TryNotifyHit(Attacker, Target, Health, Shield, Spec);
			}
		});
	ON_SCOPE_EXIT { UNF_DamageLibrary::OnDamageResolved().Remove(Delegate); };
	UNF_DamageLibrary::ApplyEffectAndReportDamage(BossASC, BossSpec);
	TestEqual(TEXT("Actual boss health damage is reported"), ReportedLoss, 25.f);
	TestTrue(TEXT("Boss health damage notifies an independent attacker"), bBossNotified);
	return true;
}
#endif
