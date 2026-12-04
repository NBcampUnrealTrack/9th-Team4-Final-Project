#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GamePlay/Combat/Components/NF_TeamBarrierComponent.h"
#include "Player/State/NF_PlayerState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_TeamBarrierTest, "NF.Combat.Barrier.FriendlyPassageAndEnemyBlocking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_TeamBarrierTest::RunTest(const FString& Parameters)
{
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	const auto Player = [World](int32 Team)
	{
		auto* Pawn = World->SpawnActor<APawn>();
		auto* State = World->SpawnActor<ANF_PlayerState>();
		State->NF_TeamID = Team; Pawn->SetPlayerState(State); return Pawn;
	};
	auto* Friendly = Player(1);
	auto* Enemy = Player(2);
	auto* Unknown = Player(INDEX_NONE);
	const FVector Start(0, 0, 100), End(200, 0, 100);
	const auto Projectile = [World, Start](APawn* Attacker)
	{
		auto* Actor = World->SpawnActor<AActor>(); Actor->SetInstigator(Attacker);
		auto* Sphere = NewObject<USphereComponent>(Actor); Actor->AddInstanceComponent(Sphere); Actor->SetRootComponent(Sphere);
		Sphere->InitSphereRadius(5); Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Sphere->SetCollisionResponseToAllChannels(ECR_Block); Sphere->RegisterComponent(); Actor->SetActorLocation(Start);
		UNF_TeamBarrierComponent::RegisterProjectile(Sphere, Actor); return Sphere;
	};
	// Register the projectile first: barriers appearing during flight must also be ignored.
	auto* FriendlyShot = Projectile(Friendly);
	auto* EnemyShot = Projectile(Enemy);
	FriendlyShot->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
	EnemyShot->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
	auto* BarrierActor = World->SpawnActor<AActor>(); BarrierActor->SetOwner(Friendly); BarrierActor->SetInstigator(Friendly);
	auto* Box = NewObject<UBoxComponent>(BarrierActor); BarrierActor->AddInstanceComponent(Box); BarrierActor->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(10, 80, 80)); Box->SetCollisionObjectType(ECC_WorldStatic);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly); Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->RegisterComponent(); BarrierActor->SetActorLocation(FVector(100, 0, 100));
	auto* Barrier = NewObject<UNF_TeamBarrierComponent>(BarrierActor); BarrierActor->AddInstanceComponent(Barrier); Barrier->RegisterComponent();
	// No game mode is needed for these isolated collision checks.
	BarrierActor->DispatchBeginPlay();
	TestTrue(TEXT("Own team passes"), Barrier->AllowsAttackFrom(Friendly));
	TestFalse(TEXT("Other team is blocked"), Barrier->AllowsAttackFrom(Enemy));
	TestFalse(TEXT("Unknown team is not treated as friendly"), Barrier->AllowsAttackFrom(Unknown));
	TestTrue(TEXT("An in-flight friendly projectile ignores a newly created barrier"), FriendlyShot->GetMoveIgnoreActors().Contains(BarrierActor));
	TestFalse(TEXT("An enemy projectile keeps barrier collision"), EnemyShot->GetMoveIgnoreActors().Contains(BarrierActor));
	auto* LaterShot = Projectile(Friendly);
	TestTrue(TEXT("A later projectile also ignores existing allied barriers"), LaterShot->GetMoveIgnoreActors().Contains(BarrierActor));
	LaterShot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TestEqual(TEXT("Character collision response is preserved"), Box->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);
	FHitResult Hit;
	FriendlyShot->MoveComponent(End - Start, FQuat::Identity, true, &Hit);
	TestFalse(TEXT("Friendly movement sweep crosses barrier"), Hit.bBlockingHit);
	EnemyShot->MoveComponent(End - Start, FQuat::Identity, true, &Hit);
	TestTrue(TEXT("Enemy movement sweep hits barrier"), Hit.bBlockingHit && Hit.GetActor() == BarrierActor);
	const auto Trace = [&](AActor* Attacker)
	{
		FCollisionQueryParams Query;
		Query.AddIgnoredActor(FriendlyShot->GetOwner()); Query.AddIgnoredActor(EnemyShot->GetOwner());
		UNF_TeamBarrierComponent::AddFriendlyBarriersToQuery(Attacker, Query);
		return World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query);
	};
	TestFalse(TEXT("Friendly laser trace crosses barrier"), Trace(Friendly));
	TestTrue(TEXT("Enemy laser trace stops on barrier"), Trace(Enemy) && Hit.GetActor() == BarrierActor);
	TestFalse(TEXT("Friendly explosion crosses barrier"), UNF_TeamBarrierComponent::IsAreaDamageBlocked(Friendly, Enemy, Start, End, ECC_Visibility));
	TestTrue(TEXT("Enemy explosion is occluded by barrier"), UNF_TeamBarrierComponent::IsAreaDamageBlocked(Enemy, Friendly, Start, End, ECC_Visibility));
	TestFalse(TEXT("Barrier itself remains damageable"), UNF_TeamBarrierComponent::IsAreaDamageBlocked(Enemy, BarrierActor, Start, End, ECC_Visibility));
	Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TestFalse(TEXT("Expired collision does not block explosions"), UNF_TeamBarrierComponent::IsAreaDamageBlocked(Enemy, Friendly, Start, End, ECC_Visibility));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BarrierActor->SetOwner(nullptr); BarrierActor->SetInstigator(nullptr);
	TestTrue(TEXT("Barrier retains its server team after losing its caster"), Barrier->AllowsAttackFrom(Friendly));
	Barrier->DestroyComponent();
	TestFalse(TEXT("Removing the component clears its projectile exclusion"), FriendlyShot->GetMoveIgnoreActors().Contains(BarrierActor));
	TestTrue(TEXT("Removing the component restores ordinary trace collision"), Trace(Friendly));
	return true;
}
#endif
