#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GamePlay/Combat/Skill/Portal/NF_Portal.h"

// @owner: 이정준 (구현: Codex) | 2026-10-15
// 목적: 실제 충돌 월드에서 출구 바닥·캡슐 여유 공간과 쌍의 활성/종료를 검증한다.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_PortalPlacementTest, "NF.Skills.Portal.PlacementAndLifetime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNF_PortalPlacementTest::RunTest(const FString& Parameters)
{
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	const auto Obstacle = [World](FVector Location, FVector Extent)
	{
		AActor* Actor = World->SpawnActor<AActor>();
		auto* Box = NewObject<UBoxComponent>(Actor); Actor->AddInstanceComponent(Box); Actor->SetRootComponent(Box);
		Box->SetBoxExtent(Extent); Box->SetCollisionObjectType(ECC_WorldStatic);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly); Box->SetCollisionResponseToAllChannels(ECR_Block);
		Box->RegisterComponent(); Actor->SetActorLocation(Location); return Actor;
	};
	AActor* Floor = Obstacle(FVector(0, 0, -20), FVector(10000, 10000, 20));
	FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACharacter* Character = World->SpawnActor<ACharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Params);
	auto* ASC = NewObject<UAbilitySystemComponent>(Character);
	Character->AddInstanceComponent(ASC); ASC->RegisterComponent(); ASC->InitAbilityActorInfo(Character, Character);
	ANF_Portal* Entrance = World->SpawnActor<ANF_Portal>(FVector(300, 0, 0), FRotator::ZeroRotator, Params);
	ANF_Portal* Exit = World->SpawnActor<ANF_Portal>(FVector(1500, 0, 0), FRotator::ZeroRotator, Params);
	Entrance->InitializePortal(Exit, false, Character, ASC); Exit->InitializePortal(Entrance, true, Character, ASC);
	World->Tick(LEVELTICK_All, 0.016f);
	FVector Arrival;
	TestTrue(TEXT("Portal fits in open area"), Exit->CanPlaceFor(Character));
	TestTrue(TEXT("Open exit has grounded capsule space"), Exit->FindArrivalLocation(Character, Arrival));
	AActor* Ceiling = Obstacle(FVector(1660, 0, 180), FVector(80, 80, 20));
	World->Tick(LEVELTICK_All, 0.016f);
	TestFalse(TEXT("Low ceiling blocks arrival"), Exit->FindArrivalLocation(Character, Arrival));
	Ceiling->Destroy(); Floor->Destroy(); World->Tick(LEVELTICK_All, 0.016f);
	TestFalse(TEXT("No floor blocks arrival"), Exit->FindArrivalLocation(Character, Arrival));
	const FRotator SlopeRotation(30.f, 0.f, 0.f);
	AActor* Slope = Obstacle(Exit->GetActorLocation() - SlopeRotation.RotateVector(FVector::UpVector) * 20.f,
		FVector(1000, 1000, 20));
	Slope->SetActorRotation(SlopeRotation);
	World->Tick(LEVELTICK_All, 0.016f);
	TestTrue(TEXT("Upright portal permits a walkable 30 degree slope"), Exit->CanPlaceFor(Character));
	TestTrue(TEXT("Arrival follows sloped ground beyond stair height"), Exit->FindArrivalLocation(Character, Arrival));
	TestTrue(TEXT("Slope arrival can exceed the character stair-height limit"), Arrival.Z
		> Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + Character->GetCharacterMovement()->MaxStepHeight);
	TestTrue(TEXT("Portal stays upright on sloped ground"), Exit->GetActorUpVector().Equals(FVector::UpVector));
	Exit->ArrivalHeightTolerance = 25.f;
	TestFalse(TEXT("Configured arrival height limit still applies"), Exit->FindArrivalLocation(Character, Arrival));
	Exit->ArrivalHeightTolerance = 150.f;
	Exit->PlacementGroundTolerance = 0.f;
	TestFalse(TEXT("Zero ground allowance restores strict volume test"), Exit->CanPlaceFor(Character));
	Exit->PlacementGroundTolerance = 150.f;
	// Put a wall on the same Actor as the floor: ignoring the floor Actor would miss it.
	auto* SlopeWall = NewObject<UBoxComponent>(Slope); Slope->AddInstanceComponent(SlopeWall);
	SlopeWall->SetBoxExtent(FVector(10, 100, 100)); SlopeWall->SetCollisionObjectType(ECC_WorldStatic);
	SlopeWall->SetCollisionEnabled(ECollisionEnabled::QueryOnly); SlopeWall->SetCollisionResponseToAllChannels(ECR_Block);
	SlopeWall->RegisterComponent(); SlopeWall->SetWorldLocation(Exit->GetActorLocation() + FVector(10, 0, 160));
	TestFalse(TEXT("Wall on the same Actor as walkable floor still blocks portal"), Exit->CanPlaceFor(Character));
	SlopeWall->DestroyComponent();
	AActor* SlopeCeiling = Obstacle(Exit->GetActorLocation() + FVector(0, 0, 200), FVector(100, 150, 10));
	TestFalse(TEXT("Ceiling above slope still blocks portal"), Exit->CanPlaceFor(Character));
	SlopeCeiling->Destroy();
	Slope->SetActorRotation(FRotator(70.f, 0.f, 0.f));
	TestFalse(TEXT("Steep terrain still rejects arrival"), Exit->FindArrivalLocation(Character, Arrival));
	Slope->Destroy();
	TestTrue(TEXT("Exit starts before entrance"), Exit->StartPortal());
	TestTrue(TEXT("Entrance starts after exit"), Entrance->StartPortal());
	Entrance->ClosePortalPair();
	TestFalse(TEXT("Entrance closes"), Entrance->IsPortalActive());
	TestFalse(TEXT("Partner exit closes"), Exit->IsPortalActive());
	GEngine->DestroyWorldContext(World); World->DestroyWorld(false);
	return true;
}
#endif
