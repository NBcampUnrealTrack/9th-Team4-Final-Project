#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GamePlay/Combat/Components/NF_BeamTargetingComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_BeamAimTest, "NF.Skills.Beam.CameraConvergenceAndObstruction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_BeamAimTest::RunTest(const FString& Parameters)
{
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Source = World->SpawnActor<AActor>();
	auto* Execution = World->SpawnActor<AActor>();
	auto* Beam = NewObject<UNF_BeamTargetingComponent>(Execution);
	Execution->AddInstanceComponent(Beam);
	Beam->RegisterComponent();
	const FVector Camera(-200., 100., 0.);
	const FVector Direction = FVector::ForwardVector;
	FVector Start, End;
	FHitResult Hit;
	TestTrue(TEXT("Shoulder camera accepted"), Beam->ValidateAimView(Source, Camera, Direction));
	TestFalse(TEXT("Distant fabricated camera rejected"), Beam->ValidateAimView(Source, FVector(100000., 0., 0.), Direction));
	TestFalse(TEXT("Backward view rejected"), Beam->ValidateAimView(Source, Camera, -Direction));
	TestTrue(TEXT("Empty-space beam calculated"), Beam->CalculateBeamFromView(Source, Camera, Direction, Start, End, &Hit));
	const double Range = FVector::Distance(Start, End);
	TestTrue(TEXT("Range endpoint stays on crosshair ray"), FVector::CrossProduct(End - Camera, Direction).IsNearlyZero(0.001));
	TestTrue(TEXT("Range is measured from beam origin"), FMath::IsNearlyEqual(Range, 2000., 0.001));
	const auto SpawnBlocker = [World](FVector Location, FVector Extent)
	{
		auto* Actor = World->SpawnActor<AActor>();
		auto* Box = NewObject<UBoxComponent>(Actor);
		Actor->AddInstanceComponent(Box);
		Actor->SetRootComponent(Box);
		Box->SetBoxExtent(Extent);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionObjectType(ECC_WorldStatic);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Box->RegisterComponent();
		Actor->SetActorLocation(Location);
		return Actor;
	};
	auto* NearTarget = SpawnBlocker(FVector(500., 100., 0.), FVector(10., 10., 50.));
	TestTrue(TEXT("Nearby target calculated"), Beam->CalculateBeamFromView(Source, Camera, Direction, Start, End, &Hit));
	TestTrue(TEXT("Nearby hit is the camera target"), Hit.GetActor() == NearTarget);
	TestTrue(TEXT("Nearby endpoint stays on crosshair ray"), FVector::CrossProduct(End - Camera, Direction).IsNearlyZero(0.001));
	auto* MuzzleWall = SpawnBlocker(FVector(200., 40., 0.), FVector(10., 15., 50.));
	TestTrue(TEXT("Muzzle obstruction calculated"), Beam->CalculateBeamFromView(Source, Camera, Direction, Start, End, &Hit));
	TestTrue(TEXT("Muzzle wall wins even when camera sees the target"), Hit.GetActor() == MuzzleWall);
	NearTarget->SetActorEnableCollision(false);
	MuzzleWall->SetActorEnableCollision(false);
	SpawnBlocker(FVector(2500., 100., 0.), FVector(10., 10., 50.));
	TestTrue(TEXT("Out-of-range beam still calculated"), Beam->CalculateBeamFromView(Source, Camera, Direction, Start, End, &Hit));
	TestFalse(TEXT("Target beyond range not hit"), Hit.bBlockingHit);
	TestTrue(TEXT("Final beam never exceeds range"), FVector::Distance(Start, End) <= Range + 0.001);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
