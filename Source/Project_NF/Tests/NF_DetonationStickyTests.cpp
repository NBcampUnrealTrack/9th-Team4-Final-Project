#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GamePlay/Combat/Components/NF_DetonationComponent.h"
#include "GamePlay/Combat/Components/NF_ProjectileLaunchComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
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
	// Sphere와 동일한 실행 경로에서 Box가 이동 루트가 되고 점착하는지 검사한다.
	auto* BoxBomb = World->SpawnActor<ANF_SkillExecutionActor>();
	auto* Box = NewObject<UBoxComponent>(BoxBomb);
	BoxBomb->AddInstanceComponent(Box); Box->SetupAttachment(BoxBomb->GetRootComponent());
	Box->SetMobility(EComponentMobility::Movable); Box->SetBoxExtent(FVector(10, 20, 30)); Box->RegisterComponent();
	auto* BoxMovement = NewObject<UProjectileMovementComponent>(BoxBomb);
	BoxBomb->AddInstanceComponent(BoxMovement); BoxMovement->RegisterComponent();
	auto* BoxLaunch = NewObject<UNF_ProjectileLaunchComponent>(BoxBomb);
	BoxBomb->AddInstanceComponent(BoxLaunch); BoxLaunch->RegisterComponent();
	auto* BoxDetonation = NewObject<UNF_DetonationComponent>(BoxBomb);
	BoxBomb->AddInstanceComponent(BoxDetonation); BoxDetonation->RegisterComponent(); BoxDetonation->bStickOnImpact = true;
	TestTrue(TEXT("Box projectile composition is accepted"), BoxBomb->ValidateComposition());
	TestTrue(TEXT("Box launch configures collision"), BoxLaunch->ConfigureComponents());
	TestTrue(TEXT("Box remains the actual movement collision"), BoxBomb->GetRootComponent() == Box && BoxMovement->UpdatedComponent == Box);
	TestTrue(TEXT("Preview radius encloses box corners"), FMath::IsNearlyEqual(UNF_ProjectileLaunchComponent::GetCollisionRadius(Box), static_cast<float>(FVector(10, 20, 30).Size())));
	TestTrue(TEXT("Box sticky arms"), BoxDetonation->Arm(Box));
	auto* Visual = NewObject<UStaticMeshComponent>(BoxBomb, TEXT("FlightTestMesh"));
	BoxBomb->AddInstanceComponent(Visual); Visual->SetupAttachment(Box);
	Visual->SetMobility(EComponentMobility::Movable); Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision); Visual->RegisterComponent();
	const FQuat InitialVisualRotation = FRotator(0, 20, 0).Quaternion();
	Visual->SetRelativeRotation(InitialVisualRotation);
	BoxLaunch->bRotateDuringFlight = true; BoxLaunch->FlightRotationMeshName = Visual->GetFName();
	BoxLaunch->FlightRotationRate = FVector(360, 0, 0);
	BoxLaunch->StartFlightRotation();
	BoxLaunch->FlightRotationState.StartServerTime -= 0.25;
	const FQuat CollisionRotation = Box->GetComponentQuat();
	BoxLaunch->TickComponent(0.25f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("Flight rotation spins visual by configured local rate"), Visual->GetRelativeRotation().Quaternion().Equals(InitialVisualRotation * FRotator(0, 0, 90).Quaternion(), 0.001f));
	TestTrue(TEXT("Flight spin does not rotate box collision"), Box->GetComponentQuat().Equals(CollisionRotation, 0.001f));
	Collide(BoxDetonation);
	TestFalse(TEXT("Sticking stops flight spin"), BoxLaunch->FlightRotationState.bActive);
	TestTrue(TEXT("Sticking restores visual base pose"), Visual->GetRelativeRotation().Quaternion().Equals(InitialVisualRotation, 0.001f));
	TestTrue(TEXT("Box sticks to target and disables collision"), BoxDetonation->bStuck && Box->GetAttachParent() == TargetShape && Box->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	BoxDetonation->Disarm();
	Box->SetBoxExtent(FVector(0, 20, 30));
	TestFalse(TEXT("Flat box is rejected"), BoxBomb->ValidateComposition());
	// 크게 확대한 바닥에 붙어도 복제할 상대 스케일이 0 근처로 작아지면 안 된다.
	Target->SetActorScale3D(FVector(1000, 1000, 1));
	auto* ScaleBomb = MakeBomb();
	ScaleBomb->bStickOnImpact = true;
	auto* ScaleRoot = ScaleBomb->GetOwner()->GetRootComponent();
	ScaleRoot->SetWorldScale3D(FVector(1, 1, 0.5));
	auto* ScaleMesh = NewObject<UStaticMeshComponent>(ScaleBomb->GetOwner());
	ScaleBomb->GetOwner()->AddInstanceComponent(ScaleMesh); ScaleMesh->SetupAttachment(ScaleRoot);
	ScaleMesh->SetRelativeScale3D(FVector(0.2)); ScaleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); ScaleMesh->RegisterComponent();
	const FVector OriginalScale = ScaleRoot->GetComponentScale();
	const FVector OriginalMeshScale = ScaleMesh->GetComponentScale();
	ScaleBomb->Arm(Cast<UPrimitiveComponent>(ScaleRoot));
	Collide(ScaleBomb);
	TestTrue(TEXT("Sticky root uses absolute scale"), ScaleRoot->IsUsingAbsoluteScale());
	TestTrue(TEXT("Attachment replicates full bomb scale, not inverse floor scale"), ScaleRoot->GetRelativeScale3D().Equals(OriginalScale, 0.001f));
	TestTrue(TEXT("Cube keeps original world size after attaching to large floor"), ScaleMesh->GetComponentScale().Equals(OriginalMeshScale, 0.001f));
	Target->SetActorScale3D(FVector(2000, 500, 2));
	TestTrue(TEXT("Parent scale changes do not squash sticky mesh"), ScaleMesh->GetComponentScale().Equals(OriginalMeshScale, 0.001f));
	// 클라이언트에서 부착이 먼저 도착한 경우에도 OnRep가 크기를 복구한다.
	ScaleRoot->SetAbsolute(false, false, false);
	ScaleRoot->SetRelativeScale3D(FVector(0, 0, 0.5));
	ScaleBomb->OnRep_StuckWorldScale();
	TestTrue(TEXT("Replicated scale state restores root and child mesh size"), ScaleRoot->GetComponentScale().Equals(OriginalScale, 0.001f)
		&& ScaleMesh->GetComponentScale().Equals(OriginalMeshScale, 0.001f));
	ScaleBomb->Disarm();
	GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
