#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GamePlay/Combat/Components/NF_DetonationComponent.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_DetonationStickyTest, "NF.Skills.Detonation.StickyFuse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNF_DetonationStickyTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	const auto MakeBomb = [World]()
	{
		auto* Actor = World->SpawnActor<AActor>();
		Actor->SetReplicates(true); Actor->SetReplicateMovement(true);
		auto* Collision = NewObject<USphereComponent>(Actor);
		Actor->AddInstanceComponent(Collision); Actor->SetRootComponent(Collision);
		Collision->SetMobility(EComponentMobility::Movable);
		Collision->InitSphereRadius(10.f);
		Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Collision->RegisterComponent();
		auto* Movement = NewObject<UProjectileMovementComponent>(Actor);
		Actor->AddInstanceComponent(Movement); Movement->RegisterComponent();
		Movement->SetUpdatedComponent(Collision); Movement->Velocity = FVector(1000, 0, 0); Movement->bShouldBounce = true;
		auto* Detonation = NewObject<UNF_DetonationComponent>(Actor);
		Actor->AddInstanceComponent(Detonation); Detonation->RegisterComponent();
		return Detonation;
	};
	auto* Target = World->SpawnActor<AActor>();
	auto* TargetShape = NewObject<UBoxComponent>(Target);
	Target->AddInstanceComponent(TargetShape); Target->SetRootComponent(TargetShape);
	TargetShape->SetMobility(EComponentMobility::Movable); TargetShape->RegisterComponent();
	const auto Collide = [Target, TargetShape](UNF_DetonationComponent* Detonation)
	{
		auto* Collision = Cast<UPrimitiveComponent>(Detonation->GetOwner()->GetRootComponent());
		FHitResult Hit;
		Hit.bBlockingHit = true; Hit.Component = TargetShape;
		Hit.ImpactPoint = Collision->GetComponentLocation(); Hit.ImpactNormal = FVector::ForwardVector;
		Collision->OnComponentHit.Broadcast(Collision, Target, TargetShape, FVector::ZeroVector, Hit);
	};
	auto* Sticky = MakeBomb();
	Sticky->bStickOnImpact = true;
	TestTrue(TEXT("Sticky Fuse settings valid"), Sticky->HasValidSettings());
	TestFalse(TEXT("Sticky cannot arm without hit listening"), Sticky->Arm(Cast<UPrimitiveComponent>(Sticky->GetOwner()->GetRootComponent()), false));
	TestTrue(TEXT("Sticky arms with collision"), Sticky->Arm(Cast<UPrimitiveComponent>(Sticky->GetOwner()->GetRootComponent())));
	World->Tick(LEVELTICK_TimeOnly, 1.f);
	Collide(Sticky);
	TestTrue(TEXT("First collision sticks instead of exploding"), Sticky->bStuck && !Sticky->bDetonated);
	TestTrue(TEXT("Bomb attaches to hit component"), Sticky->GetOwner()->GetRootComponent()->GetAttachParent() == TargetShape);
	auto* Movement = Sticky->GetOwner()->FindComponentByClass<UProjectileMovementComponent>();
	TestNull(TEXT("Sticky stops projectile simulation"), Movement->UpdatedComponent.Get());
	TestTrue(TEXT("Sticky disables further collision"), Cast<UPrimitiveComponent>(Sticky->GetOwner()->GetRootComponent())->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	TestTrue(TEXT("Fuse restarts at attachment"), World->GetTimerManager().GetTimerRemaining(Sticky->DetonationTimer) > 2.9f);
	const FVector BeforeMove = Sticky->GetOwner()->GetActorLocation();
	Target->SetActorLocation(Target->GetActorLocation() + FVector(200, 0, 0));
	TestTrue(TEXT("Bomb follows moving parent"), Sticky->GetOwner()->GetActorLocation().Equals(BeforeMove + FVector(200, 0, 0), 0.01f));
	World->Tick(LEVELTICK_TimeOnly, 3.1f);
	TestTrue(TEXT("Attached bomb detonates when fuse ends"), Sticky->bDetonated);

	auto* KeepFuse = MakeBomb();
	KeepFuse->bStickOnImpact = true; KeepFuse->bRestartFuseOnStick = false;
	KeepFuse->Arm(Cast<UPrimitiveComponent>(KeepFuse->GetOwner()->GetRootComponent()));
	World->Tick(LEVELTICK_TimeOnly, 1.f);
	const float Remaining = World->GetTimerManager().GetTimerRemaining(KeepFuse->DetonationTimer);
	Collide(KeepFuse);
	TestTrue(TEXT("Option preserves original fuse"), FMath::IsNearlyEqual(Remaining, World->GetTimerManager().GetTimerRemaining(KeepFuse->DetonationTimer)));
	auto* Normal = MakeBomb();
	Normal->Arm(Cast<UPrimitiveComponent>(Normal->GetOwner()->GetRootComponent()));
	Collide(Normal);
	TestFalse(TEXT("Ordinary Fuse does not attach or detonate on hit"), Normal->bStuck || Normal->bDetonated);
	Normal->Disarm();
	Normal->bStickOnImpact = true; Normal->Mode = ENF_DetonationMode::Impact;
	TestFalse(TEXT("Sticky rejects impact explosion mode"), Normal->HasValidSettings());
	GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
