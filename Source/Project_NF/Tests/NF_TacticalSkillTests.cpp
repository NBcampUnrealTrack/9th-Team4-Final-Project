#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GAS/Effects/NFGE_TacticalSkills.h"
#include "GAS/Effects/NF_CommonDamageEffects.h"
#include "GAS/Tags/NFTag_BossCombat.h"
#include "GamePlay/Combat/Skill/Execution/NF_MeleeStunState.h"
#include "GamePlay/Combat/Skill/Execution/NF_ReconDrone.h"
#include "GamePlay/Combat/Skill/Execution/NF_SonarReveal.h"
#include "Materials/Material.h"
#include "Player/Character/NF_PlayerStatusAttribute.h"
#include "Player/State/NF_PlayerState.h"
#include "UI/Minimap/NF_MinimapRevealRegistry.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_TacticalSkillTest, "NF.Skills.Tactical.StatusDamageMinimapAndStun",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNF_TacticalSkillTest::RunTest(const FString& Parameters)
{
 const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
  .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false);
 UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
 GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
 FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
 auto* Viewer = World->SpawnActor<ACharacter>(Params);
 auto* Victim = World->SpawnActor<ACharacter>(Params);
 auto* PC = World->SpawnActor<APlayerController>();
 auto* LocalState = World->SpawnActor<ANF_PlayerState>(); LocalState->SetNFTeamID(1);
 auto* EnemyState = World->SpawnActor<ANF_PlayerState>(); EnemyState->SetNFTeamID(2);
 PC->Possess(Viewer); Viewer->SetPlayerState(LocalState); Victim->SetPlayerState(EnemyState);
 const auto MakeASC = [](AActor* Owner)
 {
  auto* ASC = NewObject<UAbilitySystemComponent>(Owner); Owner->AddInstanceComponent(ASC);
  ASC->RegisterComponent(); ASC->InitAbilityActorInfo(Owner, Owner); return ASC;
 };
 auto* SourceASC = MakeASC(Viewer);
 auto* TargetASC = MakeASC(Victim);
 const auto Apply = [TargetASC](TSubclassOf<UGameplayEffect> Class, float Rate)
 {
  auto Spec = TargetASC->MakeOutgoingSpec(Class, 1.f, TargetASC->MakeEffectContext());
  Spec.Data->SetSetByCallerMagnitude(NFTacticalTags::Duration, 5.f);
  Spec.Data->SetSetByCallerMagnitude(NFTacticalTags::ReductionAmount, Rate);
  return TargetASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
 };
 auto* Registry = NewObject<UNF_MinimapRevealRegistry>(PC); Registry->Initialize(PC);
 Registry->RegisterReveal(FGuid::NewGuid(), Victim, ENF_MinimapRevealKind::EscapeKey);
 Registry->RegisterReveal(FGuid::NewGuid(), Victim, ENF_MinimapRevealKind::Clairvoyance, 5.f);
 TArray<FNF_MinimapRevealMarker> Markers;
 Registry->BuildServerSnapshot(Markers); TestEqual(TEXT("Key and scan merge"), Markers.Num(), 1);
 const auto Stealth = Apply(UNFGE_Stealth::StaticClass(), 0.f);
 Registry->BuildServerSnapshot(Markers); TestEqual(TEXT("Stealth hides enemy even with key and scan"), Markers.Num(), 0);
 EnemyState->SetNFTeamID(1);
 Registry->BuildServerSnapshot(Markers); TestEqual(TEXT("Stealth keeps teammate marker"), Markers.Num(), 1);
 EnemyState->SetNFTeamID(2); TargetASC->RemoveActiveGameplayEffect(Stealth);
 Registry->BuildServerSnapshot(Markers); TestEqual(TEXT("Ending stealth restores existing reveal source"), Markers.Num(), 1);

 const auto First = Apply(UNFGE_DamageReduction::StaticClass(), .3f);
 const auto Second = Apply(UNFGE_DamageReduction::StaticClass(), .5f);
 TestTrue(TEXT("Strongest reduction wins instead of adding"), FMath::IsNearlyEqual(NFGetSkillDamageMultiplier(TargetASC), .5f));
 TargetASC->RemoveActiveGameplayEffect(Second);
 TestTrue(TEXT("Removing stronger effect restores weaker effect"), FMath::IsNearlyEqual(NFGetSkillDamageMultiplier(TargetASC), .7f));
 TargetASC->AddAttributeSetSubobject(NewObject<UNF_PlayerStatusAttribute>(Victim));
 const auto Health = UNF_PlayerStatusAttribute::GetHealthAttribute();
 TargetASC->SetNumericAttributeBase(Health, 100.f);
 TargetASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetShieldAttribute(), 0.f);
 TargetASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetDefenceAttribute(), 0.f);
 auto Damage = SourceASC->MakeOutgoingSpec(UNFGE_CommonDamage::StaticClass(), 1.f, SourceASC->MakeEffectContext());
 Damage.Data->SetSetByCallerMagnitude(NFTag_BossCombat::Data_Damage, 20.f);
 SourceASC->ApplyGameplayEffectSpecToTarget(*Damage.Data, TargetASC);
 TestTrue(TEXT("Common damage applies reduction once: 20 -> 14"), FMath::IsNearlyEqual(TargetASC->GetNumericAttribute(Health), 86.f));
 TargetASC->RemoveActiveGameplayEffect(First);
 TestEqual(TEXT("Protection removal restores multiplier"), NFGetSkillDamageMultiplier(TargetASC), 1.f);

 // A real drone scan adds/removes targets without restarting its reveal actor.
 auto* Drone = World->SpawnActor<ANF_ReconDrone>(Params);
 Drone->SilhouetteMaterial = UMaterial::GetDefaultMaterial(MD_PostProcess);
 Drone->SetActorLocation(FVector(0, 0, 500)); Drone->DetectionRadius = 1000.f; Drone->DetectionDepth = 1000.f;
 Drone->DispatchBeginPlay();
 Victim->SetActorLocation(FVector(100, 0, 0));
 TestTrue(TEXT("Drone initializes with silhouette material"), Drone->InitializeDrone(Viewer, PC, 5.f));
 if (TestNotNull(TEXT("Drone creates recipient reveal"), Drone->Reveal.Get()))
 {
  TestTrue(TEXT("Enemy below drone is revealed"), Drone->Reveal->Frame.Targets.Contains(Victim));
  Victim->SetActorLocation(FVector(1500, 0, 0)); Drone->Scan();
  TestFalse(TEXT("Leaving radius removes silhouette"), Drone->Reveal->Frame.Targets.Contains(Victim));
  Victim->SetActorLocation(FVector(100, 0, 600)); Drone->Scan();
  TestFalse(TEXT("Enemy above drone is not revealed"), Drone->Reveal->Frame.Targets.Contains(Victim));
  Victim->SetActorLocation(FVector(100, 0, 0)); Drone->Scan();
  TestTrue(TEXT("Reentering range restores silhouette"), Drone->Reveal->Frame.Targets.Contains(Victim));
 }
 TestEqual(TEXT("Friendly fire cannot damage drone"), Drone->TakeDamage(10.f, FDamageEvent(), PC, Viewer), 0.f);
 TestEqual(TEXT("Enemy damage reaches drone health"), Drone->TakeDamage(10.f, FDamageEvent(), nullptr, Victim), 10.f);
 Drone->TakeDamage(1000.f, FDamageEvent(), nullptr, Victim);
 TestTrue(TEXT("Depleted drone is destroyed"), Drone->IsActorBeingDestroyed());

 Victim->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 TestTrue(TEXT("Stun applies"), ANF_MeleeStunState::Apply(Viewer, Victim, UNFGE_MeleeStun::StaticClass(), .2f));
 TestTrue(TEXT("Stun actually disables movement"), Victim->GetCharacterMovement()->MovementMode == MOVE_None);
 TestTrue(TEXT("Repeated stun refreshes same victim"), ANF_MeleeStunState::Apply(Viewer, Victim, UNFGE_MeleeStun::StaticClass(), .5f));
 int32 States = 0; for (TActorIterator<ANF_MeleeStunState> It(World); It; ++It) ++States;
 TestEqual(TEXT("Overlapping hits use a single movement owner"), States, 1);
 for (TActorIterator<ANF_MeleeStunState> It(World); It; ++It) { It->DispatchBeginPlay(); It->Destroy(); }
 TestTrue(TEXT("Stun cleanup restores previous mode"), Victim->GetCharacterMovement()->MovementMode == MOVE_Walking);
 TestFalse(TEXT("Stun cleanup removes only its owned effects"), TargetASC->HasMatchingGameplayTag(NFTag_BossCombat::State_Stunned));
 GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return true;
}
#endif
