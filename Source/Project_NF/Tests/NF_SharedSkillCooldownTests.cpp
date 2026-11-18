#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GamePlay/Combat/Skill/Active/NFGA_ActiveSkillBase.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillDataAsset.h"
#include "GAS/Effects/NFGE_SkillCooldown.h"
#include "GAS/Tags/NFTag_Cooldown.h"

// 공용 GE 하나의 동시 적용, 스킬별 태그/시간 분리와 실제 UI 조회 경로를 검사한다.
// Manager의 런타임 로드 및 네트워크 복제는 별도 PIE 검증이 필요하다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_SharedSkillCooldownTest, "NF.Skills.Cooldown.SharedEffectIndependentSkills",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNF_SharedSkillCooldownTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Avatar = World->SpawnActor<ACharacter>();
	auto* ASC = NewObject<UAbilitySystemComponent>(Avatar);
	Avatar->AddInstanceComponent(ASC); ASC->RegisterComponent(); ASC->InitAbilityActorInfo(Avatar, Avatar);
	const auto MakeData = [](float Duration, FGameplayTag Tag)
	{
		auto* Data = NewObject<UNF_ActiveSkillDataAsset>();
		Data->AbilityClass = UNFGA_ActiveSkillBase::StaticClass();
		Data->bUseSharedCooldown = true; Data->CooldownDuration = Duration; Data->CooldownTag = Tag;
		return Data;
	};
	auto* Grenade = MakeData(5.f, NFTag_Cooldown::Cooldown_Skill_Grenade);
	auto* Laser = MakeData(10.f, NFTag_Cooldown::Cooldown_Skill_Laser);
	const auto GrenadeHandle = ASC->GiveAbility(FGameplayAbilitySpec(Grenade->AbilityClass, 1, -1, Grenade));
	const auto LaserHandle = ASC->GiveAbility(FGameplayAbilitySpec(Laser->AbilityClass, 1, -1, Laser));
	auto* GrenadeAbility = Cast<UNFGA_SkillBase>(ASC->FindAbilitySpecFromHandle(GrenadeHandle)->GetPrimaryInstance());
	auto* LaserAbility = Cast<UNFGA_SkillBase>(ASC->FindAbilitySpecFromHandle(LaserHandle)->GetPrimaryInstance());
	if (!TestNotNull(TEXT("Grenade instance"), GrenadeAbility) || !TestNotNull(TEXT("Laser instance"), LaserAbility))
	{
		GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
	}
	const auto Apply = [ASC](const UNF_SkillDataAsset* Data)
	{
		auto Spec = ASC->MakeOutgoingSpec(UNFGE_SkillCooldown::StaticClass(), 1.f, ASC->MakeEffectContext());
		Spec.Data->SetSetByCallerMagnitude(NFTag_Cooldown::Data_Cooldown_Duration, Data->CooldownDuration);
		Spec.Data->DynamicGrantedTags.AddTag(Data->CooldownTag);
		return ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	};
	const auto First = Apply(Grenade);
	TestTrue(TEXT("Grenade cooldown applied"), First.IsValid());
	TestTrue(TEXT("Grenade cooldown owns only its own skill tag"), ASC->HasMatchingGameplayTag(Grenade->CooldownTag));
	TestFalse(TEXT("Grenade does not block Laser's tag"), ASC->HasMatchingGameplayTag(Laser->CooldownTag));
	const auto Second = Apply(Laser);
	TestTrue(TEXT("Same GE produces independent effect handles"), Second.IsValid() && First != Second);
	float Remaining = 0.f, Duration = 0.f;
	GrenadeAbility->GetCooldownTimeRemainingAndDuration(GrenadeHandle, ASC->AbilityActorInfo.Get(), Remaining, Duration);
	TestTrue(TEXT("Grenade UI reads its 5-second duration"), FMath::IsNearlyEqual(Duration, 5.f) && Remaining > 4.9f);
	LaserAbility->GetCooldownTimeRemainingAndDuration(LaserHandle, ASC->AbilityActorInfo.Get(), Remaining, Duration);
	TestTrue(TEXT("Laser UI reads its 10-second duration"), FMath::IsNearlyEqual(Duration, 10.f) && Remaining > 9.9f);
	World->Tick(LEVELTICK_TimeOnly, 5.1f);
	TestFalse(TEXT("Grenade expires independently"), ASC->HasMatchingGameplayTag(Grenade->CooldownTag));
	TestTrue(TEXT("Laser remains on cooldown"), ASC->HasMatchingGameplayTag(Laser->CooldownTag));
	TestTrue(TEXT("Individual cooldown remains visible to existing reduction query"), ASC->HasMatchingGameplayTag(NFTag_Cooldown::Cooldown_Skill));
	Grenade->CooldownTag = NFTag_Cooldown::Cooldown_Skill;
	TestFalse(TEXT("Shared parent tag is not accepted as a skill identity"), Grenade->HasValidCooldownSettings());
	Grenade->CooldownDuration = 0.f;
	Grenade->CooldownTag = FGameplayTag();
	TestTrue(TEXT("Zero duration permits no cooldown"), Grenade->HasValidCooldownSettings());
	Laser->bUseSharedCooldown = false;
	TestNull(TEXT("Unmigrated ability keeps old unset cooldown behavior"), LaserAbility->GetCooldownTags());
	ASC->RemoveActiveGameplayEffect(Second);
	GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
