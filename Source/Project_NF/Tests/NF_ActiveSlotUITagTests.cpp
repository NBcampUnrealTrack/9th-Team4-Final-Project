#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GamePlay/Combat/Skill/Active/Movement/NFGA_Acceleration.h"
#include "GamePlay/Combat/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "GAS/Tags/NFTag_Skill.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_ActiveSlotUITagTest, "NF.Skills.UI.ActiveSlotTags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_ActiveSlotUITagTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	auto* Avatar = World->SpawnActor<ACharacter>();
	auto* ASC = NewObject<UAbilitySystemComponent>(Avatar);
	Avatar->AddInstanceComponent(ASC); ASC->RegisterComponent(); ASC->InitAbilityActorInfo(Avatar, Avatar);
	auto* Definition = NewObject<UNF_ActiveSkillDataAsset>(ASC);
	Definition->AbilityClass = UNFGA_Acceleration::StaticClass();
	Definition->ExecutionMode = ENF_SkillExecutionMode::Timed;
	Definition->CastTime = 1.f;
	Definition->ExecutionDuration = 5.f;
	Definition->bUseSharedCooldown = false;
	const FGameplayTag Tags[] = { NFTag_Skill::State_Skill_ActiveSlot_0,
		NFTag_Skill::State_Skill_ActiveSlot_1, NFTag_Skill::State_Skill_ActiveSlot_2 };
	for (int32 Slot = 0; Slot < 3; ++Slot)
	{
		const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(Definition->AbilityClass, 1, Slot, Definition));
		auto* Spec = ASC->FindAbilitySpecFromHandle(Handle);
		auto* Skill = Spec ? Cast<UNFGA_SkillBase>(Spec->GetPrimaryInstance()) : nullptr;
		if (!TestNotNull(TEXT("Granted active instance"), Skill)) { return false; }
		TestTrue(TEXT("Active skill begins casting"), ASC->TryActivateAbility(Handle));
		TestEqual(TEXT("Slot UI tag is present during cast"), ASC->GetTagCount(Tags[Slot]), 1);
		for (int32 Other = 0; Other < 3; ++Other)
		{
			if (Other != Slot) { TestEqual(TEXT("Other slots remain inactive"), ASC->GetTagCount(Tags[Other]), 0); }
		}
		// 실행 중 InputID가 바뀌어도 시작할 때 추가한 슬롯 태그를 제거한다.
		Spec->InputID = (Slot + 1) % 3;
		Skill->K2_EndAbility();
		TestEqual(TEXT("Normal end removes original slot tag"), ASC->GetTagCount(Tags[Slot]), 0);
		ASC->AddLooseGameplayTag(Tags[Slot], 1, EGameplayTagReplicationState::CountToOwner);
		Skill->EndAbility(Handle, ASC->AbilityActorInfo.Get(), Skill->GetCurrentActivationInfo(), true, false);
		TestEqual(TEXT("Duplicate end does not remove another contribution"), ASC->GetTagCount(Tags[Slot]), 1);
		ASC->RemoveLooseGameplayTag(Tags[Slot], 1, EGameplayTagReplicationState::CountToOwner);
		ASC->FindAbilitySpecFromHandle(Handle)->InputID = Slot;
		TestTrue(TEXT("Reactivation is allowed"), ASC->TryActivateAbility(Handle));
		ASC->CancelAbilityHandle(Handle);
		TestEqual(TEXT("Cancel removes slot tag"), ASC->GetTagCount(Tags[Slot]), 0);
		TestTrue(TEXT("Activate before removal"), ASC->TryActivateAbility(Handle));
		ASC->ClearAbility(Handle);
		TestEqual(TEXT("Removing an active skill leaves no slot tag"), ASC->GetTagCount(Tags[Slot]), 0);
	}
	const auto Invalid = ASC->GiveAbility(FGameplayAbilitySpec(Definition->AbilityClass, 1, 3, Definition));
	TestTrue(TEXT("Non-HUD input can activate"), ASC->TryActivateAbility(Invalid));
	for (const auto& Tag : Tags) { TestEqual(TEXT("Unsupported input creates no slot UI tag"), ASC->GetTagCount(Tag), 0); }
	ASC->CancelAbilityHandle(Invalid);
	auto* PassiveDefinition = NewObject<UNF_PassiveSkillDataAsset>(ASC);
	PassiveDefinition->AbilityClass = UNFGA_PassiveSkillBase::StaticClass();
	const auto Passive = ASC->GiveAbility(FGameplayAbilitySpec(PassiveDefinition->AbilityClass, 1, 0, PassiveDefinition));
	auto* PassiveSkill = Cast<UNFGA_SkillBase>(ASC->FindAbilitySpecFromHandle(Passive)->GetPrimaryInstance());
	if (TestNotNull(TEXT("Passive instance"), PassiveSkill))
	{
		PassiveSkill->PreActivate(Passive, ASC->AbilityActorInfo.Get(), FGameplayAbilityActivationInfo(), nullptr);
		TestEqual(TEXT("Passive never adds active-slot tag"), ASC->GetTagCount(Tags[0]), 0);
		PassiveSkill->K2_EndAbility();
	}
	return true;
}
#endif
