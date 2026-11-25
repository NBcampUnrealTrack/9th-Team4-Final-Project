#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Player/State/NF_PlayerState.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "GAS/Attributes/NF_KeyHolderAttributeSet.h"
#include "GAS/Effects/NFGE_Bleed.h"
#include "GAS/Effects/NFGE_WeaponPassives.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_Berserker.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_Indomitable.h"
#include "UI/Buff/NF_BuffStatusComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_BuffStatusTest, "NF.UI.BuffStatus.SharedSnapshotAndCleanup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_BuffStatusTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	const auto MakePlayer = [World](int32 Team)
	{
		auto* Pawn = World->SpawnActor<APawn>();
		auto* State = World->SpawnActor<ANF_PlayerState>();
		State->NF_TeamID = Team;
		Pawn->SetPlayerState(State);
		auto* ASC = State->GetAbilitySystemComponent();
		ASC->InitAbilityActorInfo(State, Pawn);
		if (!ASC->GetSet<UNF_PlayerStatusAttribute>()) { ASC->AddAttributeSetSubobject(NewObject<UNF_PlayerStatusAttribute>(State)); }
		if (!ASC->GetSet<UNF_KeyHolderAttributeSet>()) { ASC->AddAttributeSetSubobject(NewObject<UNF_KeyHolderAttributeSet>(State)); }
		return ASC;
	};
	auto* SourceA = MakePlayer(1);
	auto* SourceB = MakePlayer(1);
	auto* Target = MakePlayer(2);
	auto* TargetUI = UNF_BuffStatusComponent::EnsureForActor(Target->GetAvatarActor_Direct());
	TestTrue(TEXT("Ensure reuses the same component"), TargetUI == UNF_BuffStatusComponent::EnsureForActor(Target->GetAvatarActor_Direct()));
	const auto ApplyBleed = [Target](UAbilitySystemComponent* Source)
	{
		auto Spec = Source->MakeOutgoingSpec(UNFGE_Bleed::StaticClass(), 1.f, Source->MakeEffectContext());
		Spec.Data->SetSetByCallerMagnitude(NFTag_Skill::Data_Bleed_DamagePerStack, 2.f);
		Spec.Data->SetSetByCallerMagnitude(NFTag_Skill::Data_Bleed_MaxStacks, 5.f);
		return Source->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), Target);
	};
	const auto BleedA = ApplyBleed(SourceA);
	ApplyBleed(SourceA);
	const auto BleedB = ApplyBleed(SourceB);
	TargetUI->RefreshStatuses();
	FNF_BuffStatusEntry Status;
	TestTrue(TEXT("Bleed uses common query"), TargetUI->GetBuffStatus(NFTag_Skill::UI_Status_Bleed, Status));
	TestEqual(TEXT("Multiple sources merge into one icon"), TargetUI->GetBuffStatuses().Num(), 1);
	TestEqual(TEXT("Bleed stacks sum across sources"), Status.StackCount, 3);
	TestTrue(TEXT("Bleed is a timed debuff"), Status.bIsDebuff && !Status.bInfinite && TargetUI->GetRemainingTime(Status) > 0.f);
	const auto Before = TargetUI->Statuses;
	TargetUI->RefreshStatuses();
	TestTrue(TEXT("Unchanged collection stays identical"), Before == TargetUI->Statuses);
	Target->RemoveActiveGameplayEffect(BleedA);
	TargetUI->RefreshStatuses();
	TargetUI->GetBuffStatus(NFTag_Skill::UI_Status_Bleed, Status);
	TestEqual(TEXT("Removing one source keeps other stacks"), Status.StackCount, 1);
	Target->RemoveActiveGameplayEffect(BleedB);
	TargetUI->RefreshStatuses();
	TestFalse(TEXT("Last bleed removal removes UI entry"), TargetUI->GetBuffStatus(NFTag_Skill::UI_Status_Bleed, Status));

	const auto BerserkerHandle = SourceA->GiveAbility(FGameplayAbilitySpec(UNFGA_Berserker::StaticClass(), 1));
	auto* Spec = SourceA->FindAbilitySpecFromHandle(BerserkerHandle);
	auto* Berserker = Spec ? Cast<UNFGA_Berserker>(Spec->GetPrimaryInstance()) : nullptr;
	auto* SourceUI = UNF_BuffStatusComponent::FindBuffStatusComponent(SourceA->GetAvatarActor_Direct());
	if (TestNotNull(TEXT("Passive automatically creates status component"), SourceUI)
		&& TestNotNull(TEXT("Berserker instance"), Berserker))
	{
		// 실제 공격력 GE를 가진 GA 상태를 공통 수집기가 읽는지 검사한다.
		auto Bonus = SourceA->MakeOutgoingSpec(UNFGE_AttackDamageBonus::StaticClass(), 1.f, SourceA->MakeEffectContext());
		Bonus.Data->SetSetByCallerMagnitude(NFTag_Skill::Data_Weapon_AttackDamageBonus, 9.f);
		Berserker->BonusEffect = SourceA->ApplyGameplayEffectSpecToSelf(*Bonus.Data.Get());
		Berserker->StackCount = 3;
		SourceUI->RefreshStatuses();
		TestTrue(TEXT("Berserker uses the same query"), SourceUI->GetBuffStatus(NFTag_Skill::UI_Status_Berserker, Status));
		TestEqual(TEXT("Berserker exposes current stack count"), Status.StackCount, 3);
		TestTrue(TEXT("Untimed Berserker is an infinite buff"), Status.bInfinite && !Status.bIsDebuff);
		Berserker->StackDuration = 8.f;
		Berserker->StackExpiresAt = World->GetTimeSeconds() + 8.0;
		SourceUI->RefreshStatuses();
		SourceUI->GetBuffStatus(NFTag_Skill::UI_Status_Berserker, Status);
		TestTrue(TEXT("Timed Berserker uses shared remaining time"), FMath::IsNearlyEqual(SourceUI->GetRemainingTime(Status), 8.f));
		SourceA->ClearAbility(BerserkerHandle);
		SourceUI->RefreshStatuses();
		TestFalse(TEXT("Unequip removes Berserker entry"), SourceUI->GetBuffStatus(NFTag_Skill::UI_Status_Berserker, Status));
	}

	const auto ProtectionHandle = SourceA->GiveAbility(FGameplayAbilitySpec(UNFGA_Indomitable::StaticClass(), 1));
	auto* ProtectionSpec = SourceA->FindAbilitySpecFromHandle(ProtectionHandle);
	auto* Protection = ProtectionSpec ? Cast<UNFGA_Indomitable>(ProtectionSpec->GetPrimaryInstance()) : nullptr;
	if (SourceUI && TestNotNull(TEXT("Indomitable instance"), Protection))
	{
		Protection->ProtectionEndsAt = World->GetTimeSeconds() + 3.0;
		SourceUI->RefreshStatuses();
		TestTrue(TEXT("Indomitable uses the same query"), SourceUI->GetBuffStatus(NFTag_Skill::UI_Status_Indomitable, Status));
		TestEqual(TEXT("Non-stacking protection displays one"), Status.StackCount, 1);
		TestTrue(TEXT("Protection has finite remaining time"), FMath::IsNearlyEqual(SourceUI->GetRemainingTime(Status), 3.f));
		Protection->EndProtection();
		SourceUI->RefreshStatuses();
		TestFalse(TEXT("Protection end removes entry"), SourceUI->GetBuffStatus(NFTag_Skill::UI_Status_Indomitable, Status));
		SourceA->ClearAbility(ProtectionHandle);
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
