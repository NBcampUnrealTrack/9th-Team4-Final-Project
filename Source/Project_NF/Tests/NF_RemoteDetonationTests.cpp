#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GAS/Foundation/NF_AbilitySystemComponent.h"
#include "GamePlay/Combat/Skill/Active/Movement/NFGA_Acceleration.h"
#include "GamePlay/Combat/Components/NF_DetonationComponent.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_RemoteDetonationTest, "NF.Skills.Detonation.RepressOrFuse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_RemoteDetonationTest::RunTest(const FString& Parameters)
{
    TGuardValue<uint64> FrameGuard(GFrameCounter, GFrameCounter);
    const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
        .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
    if (!TestNotNull(TEXT("World"), World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
    auto* Avatar = World->SpawnActor<AActor>();
    auto* OtherAvatar = World->SpawnActor<AActor>();
    auto* ASC = NewObject<UNF_AbilitySystemComponent>(Avatar);
    Avatar->AddInstanceComponent(ASC); ASC->RegisterComponent(); ASC->InitAbilityActorInfo(Avatar, Avatar);
    const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_Acceleration::StaticClass(), 1, 0));
    const auto OtherSlot = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_Acceleration::StaticClass(), 1, 1));
    const auto MakeBomb = [World](AActor* Owner, bool bEnabled)
    {
        auto* Bomb = World->SpawnActor<AActor>();
        Bomb->SetOwner(Owner);
        auto* Detonation = NewObject<UNF_DetonationComponent>(Bomb);
        Bomb->AddInstanceComponent(Detonation); Detonation->RegisterComponent();
        Detonation->bDetonateOnRepress = bEnabled;
        Detonation->FuseTime = 1.f;
        Detonation->Arm(nullptr);
        return Detonation;
    };
    auto* Disabled = MakeBomb(Avatar, false);
    ASC->RegisterRemoteDetonation(Handle, Disabled);
    TestFalse(TEXT("Disabled option preserves ordinary behavior"), ASC->TryRemoteDetonation(Handle));
    auto* Foreign = MakeBomb(OtherAvatar, true);
    ASC->RegisterRemoteDetonation(Handle, Foreign);
    TestFalse(TEXT("Cannot register another player's bomb"), ASC->TryRemoteDetonation(Handle));
    auto* Remote = MakeBomb(Avatar, true);
    ASC->RegisterRemoteDetonation(Handle, Remote);
    TestTrue(TEXT("Owning client gets a pending handle"), ASC->RemoteDetonationHandles.Contains(Handle));
    TestFalse(TEXT("Other slot cannot detonate"), ASC->TryRemoteDetonation(OtherSlot));
    ASC->SetUserAbilityActivationInhibited(true);
    TestTrue(TEXT("Repress does not require a new ability activation"), ASC->TryRemoteDetonation(Handle));
    TestTrue(TEXT("Repress explodes immediately"), Remote->bDetonated);
    TestFalse(TEXT("Explosion cancels fuse"), World->GetTimerManager().TimerExists(Remote->DetonationTimer));
    TestFalse(TEXT("Duplicate request cannot explode again"), ASC->TryRemoteDetonation(Handle));
    TestTrue(TEXT("Registration removed after explosion"), ASC->RemoteDetonationHandles.IsEmpty());
    auto* Timed = MakeBomb(Avatar, true);
    ASC->RegisterRemoteDetonation(Handle, Timed);
    TestEqual(TEXT("Registration preserves original fuse"), World->GetTimerManager().GetTimerRate(Timed->DetonationTimer), 1.f);
    ++GFrameCounter; World->Tick(LEVELTICK_TimeOnly, 0.1f);
    TestFalse(TEXT("No premature explosion without input"), Timed->bDetonated);
    ++GFrameCounter; World->Tick(LEVELTICK_TimeOnly, 1.1f);
    TestTrue(TEXT("Without input the original fuse explodes"), Timed->bDetonated);
    TestTrue(TEXT("Timer explosion clears remote handle"), ASC->RemoteDetonationHandles.IsEmpty());
    auto* Removed = MakeBomb(Avatar, true);
    ASC->RegisterRemoteDetonation(Handle, Removed);
    ASC->ClearAbility(Handle);
    TestFalse(TEXT("Removed skill cannot trigger old bomb"), ASC->TryRemoteDetonation(Handle));
    TestFalse(TEXT("Removing skill leaves bomb's fuse running"), Removed->bDetonated);
    auto* OldAvatarBomb = MakeBomb(Avatar, true);
    ASC->RegisterRemoteDetonation(OtherSlot, OldAvatarBomb);
    ASC->InitAbilityActorInfo(Avatar, OtherAvatar);
    TestFalse(TEXT("New avatar cannot trigger previous avatar's bomb"), ASC->TryRemoteDetonation(OtherSlot));
    return true;
}
#endif
