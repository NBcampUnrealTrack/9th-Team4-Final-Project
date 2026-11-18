#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/SceneComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillVisualActor.h"

// 로컬 수명/부착/정리 검사. 네트워크와 BP Niagara 외형은 별도 PIE 검증이 필요하다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_SkillVisualActorTest, "NF.Skills.VisualActor.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNF_SkillVisualActorTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Source = World->SpawnActor<AActor>();
	auto* Root = NewObject<USceneComponent>(Source);
	Source->AddInstanceComponent(Root); Source->SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Movable); Root->RegisterComponent();
	FNF_SkillVisualSettings Settings;
	Settings.VisualActorClass = ANF_SkillVisualActor::StaticClass();
	Settings.LocationOffset = FVector(0, 0, 20);
	Settings.InstantDuration = 0.2f;
	Settings.CleanupDelay = 0.5f;
	const auto Spawn = [World, Source, &Settings](bool bInstant)
	{
		auto* Actor = World->SpawnActorDeferred<ANF_SkillVisualActor>(Settings.VisualActorClass, FTransform::Identity, Source);
		Actor->InitializeVisual(Source, Settings, bInstant);
		Actor->FinishSpawning(FTransform::Identity);
		if (!Actor->HasActorBegunPlay()) { Actor->DispatchBeginPlay(); }
		return Actor;
	};
	auto* Sustained = Spawn(false);
	TestTrue(TEXT("Visual attaches to caster"), Sustained->GetAttachParentActor() == Source);
	TestFalse(TEXT("Cosmetic actor collision is disabled"), Sustained->GetActorEnableCollision());
	Source->SetActorLocation(FVector(100, 0, 0));
	TestTrue(TEXT("Attached visual follows caster"), Sustained->GetActorLocation().Equals(FVector(100, 0, 20), 0.01f));
	World->Tick(LEVELTICK_TimeOnly, 0.3f);
	TestFalse(TEXT("Sustained visual does not use instant timer"), Sustained->bStopped);
	Sustained->StopVisual();
	TestTrue(TEXT("Stop deactivates without immediate destruction"), Sustained->bStopped && !Sustained->IsActorBeingDestroyed());
	TestNull(TEXT("Stopped trail detaches"), Sustained->GetAttachParentActor());
	const FVector StoppedLocation = Sustained->GetActorLocation();
	Source->SetActorLocation(FVector(200, 0, 0));
	TestTrue(TEXT("Stopped trail stays at its last location"), Sustained->GetActorLocation().Equals(StoppedLocation, 0.01f));
	auto* Instant = Spawn(true);
	World->Tick(LEVELTICK_TimeOnly, 0.3f);
	TestTrue(TEXT("Instant visual stops on its own timer"), Instant->bStopped);
	World->Tick(LEVELTICK_TimeOnly, 0.6f);
	TestTrue(TEXT("Stopped visual is cleaned up after grace period"), !IsValid(Instant) || Instant->IsActorBeingDestroyed());
	auto* Orphan = Spawn(false);
	Source->Destroy();
	TestTrue(TEXT("Caster destruction stops sustained visual"), Orphan->bStopped);
	GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
