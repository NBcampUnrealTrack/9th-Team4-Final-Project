#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GamePlay/Combat/Components/NF_BeamTargetingComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_SingleShotBeamTest, "NF.Skills.Beam.SingleShotSnapshotAndLifetime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_SingleShotBeamTest::RunTest(const FString& Parameters)
{
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	auto* Source = World->SpawnActor<AActor>();
	auto* Shot = World->SpawnActor<ANF_SkillExecutionActor>();
	auto* Beam = NewObject<UNF_BeamTargetingComponent>(Shot);
	Shot->AddInstanceComponent(Beam); Beam->RegisterComponent();
	Shot->SourceAvatar = Source;
	Shot->Frame.bActive = true;
	Shot->Frame.bSingleShotBeam = true;
	TestFalse(TEXT("No shot before a valid target snapshot"), Shot->FireInstantBeam());
	Shot->Frame.bHasTarget = true;
	Shot->Frame.Start = FVector(10., 20., 30.);
	Shot->Frame.End = FVector(1000., 20., 30.);
	const FVector Start = Shot->Frame.Start, End = Shot->Frame.End;
	Shot->InstantBeamVisualDuration = 0.3f;
	TestTrue(TEXT("Fire once after target snapshot arrives"), Shot->FireInstantBeam());
	TestTrue(TEXT("Single damage application submitted"), Shot->bSingleShotDamageApplied);
	TestFalse(TEXT("Second fire rejected"), Shot->FireInstantBeam());
	Source->SetActorLocationAndRotation(FVector(500., 500., 500.), FRotator(0., 90., 0.));
	Shot->Tick(0.1f);
	TestTrue(TEXT("Start stays at firing position"), Shot->Frame.Start.Equals(Start));
	TestTrue(TEXT("End stays at firing position"), Shot->Frame.End.Equals(End));
	TestFalse(TEXT("Late aim cannot redirect a fired beam"), Shot->AcceptBeamAim(FVector::ZeroVector, FVector::RightVector));
	TestEqual(TEXT("Visual timer uses configured duration"), World->GetTimerManager().GetTimerRate(Shot->InstantBeamTimer), 0.3f);
	TestTrue(TEXT("Visual remains until completion"), Shot->Frame.bActive);
	Shot->FinishInstantBeam();
	TestFalse(TEXT("Visual completion stops execution"), Shot->Frame.bActive);
	TestFalse(TEXT("Stop clears visual timer"), World->GetTimerManager().TimerExists(Shot->InstantBeamTimer));
	TestTrue(TEXT("Stopping does not reset one-shot guard"), Shot->bSingleShotDamageApplied);
	return true;
}
#endif
