#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GamePlay/Combat/Skill/Active/Movement/NFGA_Movement.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillVisualActor.h"
#include "GAS/Tags/NFTag_Player.h"
#include "UObject/UnrealType.h"
#include "NiagaraSystem.h"

// @Owner: 이정준 (구현: Codex) | 2026-10-28
// Commit gating and lifetime only. Actual animation slots/poses and network playback require PIE.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_SkillCastMontageTest, "NF.Skills.Animation.ImmediateCast",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNF_SkillCastMontageTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Character = World->SpawnActor<ACharacter>();
	auto* ASC = NewObject<UAbilitySystemComponent>(Character);
	Character->AddInstanceComponent(ASC);
	ASC->RegisterComponent();
	ASC->InitAbilityActorInfo(Character, Character);
	const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_Movement::StaticClass(), 1));
	auto* Skill = Cast<UNFGA_ActiveSkillBase>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
	if (!TestNotNull(TEXT("Skill granted"), Skill))
	{
		GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
	}
	const auto CountVisuals = [World]()
	{
		int32 Count = 0;
		for (TActorIterator<ANF_SkillCastVisual> It(World); It; ++It) { ++Count; }
		return Count;
	};
	TestTrue(TEXT("Unset montage keeps existing activation working"), ASC->TryActivateAbility(Handle));
	TestEqual(TEXT("Unset montage spawns nothing"), CountVisuals(), 0);
	ASC->CancelAbilityHandle(Handle);
	auto* Montage = NewObject<UAnimMontage>();
	// Synthetic duration suffices for relay creation, without loading a real character animation.
	auto* Length = FindFProperty<FFloatProperty>(UAnimSequenceBase::StaticClass(), TEXT("SequenceLength"));
	if (!TestNotNull(TEXT("Test montage duration property"), Length))
	{
		GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
	}
	Length->SetPropertyValue_InContainer(Montage, 1.f);
	Skill->GetMutableActiveDefaults().CastMontage = Montage;
	ASC->AddLooseGameplayTag(NFTag_Player::Player_State_Death);
	TestFalse(TEXT("Blocked skill does not commit"), ASC->TryActivateAbility(Handle));
	TestEqual(TEXT("Blocked skill has no cast visual"), CountVisuals(), 0);
	ASC->RemoveLooseGameplayTag(NFTag_Player::Player_State_Death);
	TestTrue(TEXT("Configured skill activates"), ASC->TryActivateAbility(Handle));
	TestEqual(TEXT("Committed skill creates one replicated relay"), CountVisuals(), 1);
	World->Tick(LEVELTICK_TimeOnly, 0.35f);
	TestFalse(TEXT("Dash ends at its own 0.3 second duration, not the 1 second montage"), Skill->IsActive());
	TestTrue(TEXT("Same skill can cast again"), ASC->TryActivateAbility(Handle));
	TestEqual(TEXT("Next activation gets its own visual"), CountVisuals(), 2);
	ASC->CancelAbilityHandle(Handle);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

// 렌더링 대신 서버의 연출 생성/취소/시전 완료 수명을 확인한다. 클라이언트 표시는 PIE로 확인한다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_SkillChargeVisualTest, "NF.Skills.Animation.ChargeLifetime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNF_SkillChargeVisualTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Character = World->SpawnActor<ACharacter>();
	auto* ASC = NewObject<UAbilitySystemComponent>(Character);
	Character->AddInstanceComponent(ASC);
	ASC->RegisterComponent();
	ASC->InitAbilityActorInfo(Character, Character);
	const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_Movement::StaticClass(), 1));
	auto* Skill = Cast<UNFGA_ActiveSkillBase>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
	if (!TestNotNull(TEXT("Skill granted"), Skill))
	{
		GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
	}
	Skill->GetMutableActiveDefaults().CastTime = 1.f;
	TestTrue(TEXT("Skill without charge asset still activates"), ASC->TryActivateAbility(Handle));
	TestNull(TEXT("Unset charge asset creates no actor"), Skill->ActiveChargeVisual.Get());
	ASC->CancelAbilityHandle(Handle);
	Skill->GetMutableActiveDefaults().ChargeVisual.ActorVisualSettings.VisualActorClass = ANF_SkillVisualActor::StaticClass();
	TestTrue(TEXT("Charge visual BP path activates without Niagara"), ASC->TryActivateAbility(Handle));
	auto* ChargeActor = Skill->ActiveChargeVisualActor.Get();
	TestNotNull(TEXT("Charge visual actor created"), ChargeActor);
	if (ChargeActor)
	{
		TestTrue(TEXT("Actor exposes charge phase"), ChargeActor->IsChargeVisual());
		TestEqual(TEXT("Charge duration follows cast time"), ChargeActor->GetVisualDuration(), 1.f);
	}
	ASC->CancelAbilityHandle(Handle);
	TestNull(TEXT("Cancel clears material charge actor"), Skill->ActiveChargeVisualActor.Get());
	if (ChargeActor) { TestTrue(TEXT("Canceled actor enters cleanup"), ChargeActor->GetLifeSpan() > 0.f); }
	Skill->GetMutableActiveDefaults().ChargeVisual.ActorVisualSettings.VisualActorClass = nullptr;
	Skill->GetMutableActiveDefaults().ChargeVisual.NiagaraSystem = NewObject<UNiagaraSystem>();
	TestTrue(TEXT("Configured charge activates"), ASC->TryActivateAbility(Handle));
	TWeakObjectPtr<ANF_SkillCastVisual> CanceledVisual = Skill->ActiveChargeVisual.Get();
	TestTrue(TEXT("Charge actor exists during cast delay"), CanceledVisual.IsValid());
	ASC->CancelAbilityHandle(Handle);
	TestFalse(TEXT("Cancel destroys the charge actor"), CanceledVisual.IsValid());
	TestNull(TEXT("Cancel clears the ability reference"), Skill->ActiveChargeVisual.Get());
	TestTrue(TEXT("Can cast again after cancellation"), ASC->TryActivateAbility(Handle));
	TWeakObjectPtr<ANF_SkillCastVisual> CompletedVisual = Skill->ActiveChargeVisual.Get();
	World->Tick(LEVELTICK_TimeOnly, 1.1f);
	TestFalse(TEXT("Cast completion destroys the charge actor"), CompletedVisual.IsValid());
	TestNull(TEXT("Charge does not remain during execution"), Skill->ActiveChargeVisual.Get());
	ASC->CancelAbilityHandle(Handle);
	Skill->GetMutableActiveDefaults().CastTime = 0.f;
	TestTrue(TEXT("Zero-time skill still activates"), ASC->TryActivateAbility(Handle));
	TestNull(TEXT("Zero cast time creates no charge actor"), Skill->ActiveChargeVisual.Get());
	ASC->CancelAbilityHandle(Handle);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
