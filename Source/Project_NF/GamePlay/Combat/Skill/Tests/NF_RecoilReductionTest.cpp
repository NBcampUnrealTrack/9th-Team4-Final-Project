#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_RecoilReduction.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_RecoilReductionTest, "NF.Skills.Passive.RecoilReduction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_RecoilReductionTest::RunTest(const FString& Parameters)
{
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("Test world"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };

	auto* Owner = World->SpawnActor<AActor>();
	auto* ASC = NewObject<UAbilitySystemComponent>(Owner);
	Owner->AddInstanceComponent(ASC);
	ASC->RegisterComponent();
	ASC->InitAbilityActorInfo(Owner, Owner);
	auto* Data = NewObject<UNF_PassiveSkillDataAsset>();
	Data->AbilityClass = UNFGA_RecoilReduction::StaticClass();
	const auto Handle = Data->GrantTo(ASC);
	auto* Spec = ASC->FindAbilitySpecFromHandle(Handle);
	auto* Skill = Spec ? Cast<UNFGA_RecoilReduction>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("Passive is granted without manual activation"), Skill)) { return false; }

	// Simulate the weapon component appearing after the passive was granted.
	auto* Weapons = NewObject<UNF_WeaponComponent>(Owner);
	Owner->AddInstanceComponent(Weapons);
	Weapons->RegisterComponent();
	// Test fixture sets the reflected property without changing the component's protected API.
	auto* EquippedWeaponProperty = FindFProperty<FObjectPropertyBase>(UNF_WeaponComponent::StaticClass(), TEXT("EquippedWeapon"));
	if (!TestNotNull(TEXT("Equipped weapon property"), EquippedWeaponProperty))
	{
		ASC->ClearAbility(Handle);
		return false;
	}
	auto SetEquippedWeapon = [Weapons, EquippedWeaponProperty](ANF_WeaponBase* Weapon)
	{
		EquippedWeaponProperty->SetObjectPropertyValue_InContainer(Weapons, Weapon);
	};
	auto* First = World->SpawnActor<ANF_WeaponBase>();
	auto* Second = World->SpawnActor<ANF_WeaponBase>();
	First->SetRecoilMultiplier(.8f);
	SetEquippedWeapon(First);
	Skill->RefreshWeaponComponent();
	TestEqual(TEXT("Late weapon receives 50 percent reduction"), First->GetRecoilMultiplier(), .4f);
	Skill->RefreshWeaponComponent();
	TestEqual(TEXT("Refresh does not apply reduction repeatedly"), First->GetRecoilMultiplier(), .4f);

	// Exercise the same public change notification used by weapon equip/unequip.
	SetEquippedWeapon(Second);
	Weapons->OnEquippedWeaponChanged.Broadcast(Second);
	TestEqual(TEXT("Previous weapon restores its original multiplier"), First->GetRecoilMultiplier(), .8f);
	TestEqual(TEXT("New weapon receives the passive immediately"), Second->GetRecoilMultiplier(), .5f);
	SetEquippedWeapon(nullptr);
	Weapons->OnEquippedWeaponChanged.Broadcast(nullptr);
	TestEqual(TEXT("Unequipped weapon restores"), Second->GetRecoilMultiplier(), 1.f);

	Skill->RecoilReductionPercent = 100.f;
	SetEquippedWeapon(Second);
	Weapons->OnEquippedWeaponChanged.Broadcast(Second);
	TestEqual(TEXT("100 percent reduction removes recoil"), Second->GetRecoilMultiplier(), 0.f);
	ASC->ClearAbility(Handle);
	TestEqual(TEXT("Removing passive restores even a zero multiplier"), Second->GetRecoilMultiplier(), 1.f);
	SetEquippedWeapon(First);
	Weapons->OnEquippedWeaponChanged.Broadcast(First);
	TestEqual(TEXT("Removed passive no longer observes weapon changes"), First->GetRecoilMultiplier(), .8f);
	return true;
}

#endif
