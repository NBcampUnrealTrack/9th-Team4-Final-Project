#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GamePlay/Combat/Components/NF_ProjectileLaunchComponent.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_ProjectileImpactPhysicsTest, "NF.Skills.Projectile.ImpactPhysics",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_ProjectileImpactPhysicsTest::RunTest(const FString& Parameters)
{
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Actor = World->SpawnActor<AActor>();
	Actor->SetReplicates(true); Actor->SetReplicateMovement(true);
	auto* Capsule = NewObject<UCapsuleComponent>(Actor);
	Actor->AddInstanceComponent(Capsule); Actor->SetRootComponent(Capsule);
	Capsule->InitCapsuleSize(5.f, 11.f); Capsule->SetMobility(EComponentMobility::Movable); Capsule->RegisterComponent();
	auto* Movement = NewObject<UProjectileMovementComponent>(Actor);
	Actor->AddInstanceComponent(Movement); Movement->RegisterComponent();
	auto* Launch = NewObject<UNF_ProjectileLaunchComponent>(Actor);
	Actor->AddInstanceComponent(Launch); Launch->RegisterComponent();
	TestTrue(TEXT("Capsule projectile configures"), Launch->ConfigureComponents());
	Launch->bPrepared = true;
	FHitResult Hit(World->SpawnActor<AActor>(), nullptr, FVector::ZeroVector, FVector::UpVector);
	Hit.bBlockingHit = true;
	Launch->QueueImpactPhysics(Hit, FVector(100.f, 0.f, 20.f));
	TestFalse(TEXT("Default option preserves projectile movement"), Launch->bImpactPhysicsPending);
	Launch->bSimulatePhysicsAfterImpact = true;
	Movement->Velocity = FVector(100.f, 0.f, 20.f);
	Launch->HandleProjectileBounce(Hit, FVector(100.f, 0.f, -200.f));
	Launch->HandleProjectileStopped(Hit);
	TestTrue(TEXT("First hit queues physics transition"), Launch->bImpactPhysicsPending);
	TestEqual(TEXT("Stop event cannot overwrite post-bounce velocity"), Launch->ImpactLinearVelocity, FVector(100.f, 0.f, 20.f));
	World->GetTimerManager().ClearTimer(Launch->ImpactPhysicsTimer);
	Launch->StartImpactPhysics();
	TestTrue(TEXT("Capsule simulates after handoff"), Capsule->IsSimulatingPhysics());
	TestTrue(TEXT("Handoff state replicates"), Launch->bImpactPhysicsActive);
	TestNull(TEXT("Projectile movement releases collision"), Movement->UpdatedComponent.Get());
	TestFalse(TEXT("Projectile movement stops ticking"), Movement->IsActive());
	TestEqual(TEXT("Physics collision is enabled"), Capsule->GetCollisionEnabled(), ECollisionEnabled::QueryAndPhysics);
	TestTrue(TEXT("Post-bounce speed is preserved"), Capsule->GetPhysicsLinearVelocity().Equals(FVector(100.f, 0.f, 20.f), .1f));
	Launch->StopProjectile();
	TestFalse(TEXT("Explosion stops physics"), Capsule->IsSimulatingPhysics());
	TestFalse(TEXT("Explosion clears replicated handoff state"), Launch->bImpactPhysicsActive);
	TestEqual(TEXT("Explosion disables collision"), Capsule->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	Launch->bPrepared = true;
	Launch->QueueImpactPhysics(Hit, FVector(100.f, 0.f, 20.f));
	Launch->StopProjectile();
	Launch->StartImpactPhysics();
	TestFalse(TEXT("Canceled deferred handoff cannot reactivate physics"), Capsule->IsSimulatingPhysics());
	GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
