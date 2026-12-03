#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Player/Character/NF_Player.h"
#include "Player/Component/NF_CharacterMovementComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_JumpCountEffect.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_DoubleJumpHeightTest, "NF.Skills.DoubleJump.SeparateAirJumpVelocity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_DoubleJumpHeightTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("World"), World)) { return false; }
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
	auto* Player = World->SpawnActor<ANF_Player>();
	if (!TestNotNull(TEXT("Player"), Player)) { return false; }
	auto* Movement = Cast<UNF_CharacterMovementComponent>(Player->GetCharacterMovement());
	if (!TestNotNull(TEXT("Player uses predicted skill-aware movement"), Movement)) { return false; }
	Movement->Activate(true); Movement->JumpZVelocity = 500.f;
	Player->JumpMaxCount = 1; Player->JumpMaxHoldTime = 0.2f;
	auto* Bridge = ANF_JumpCountEffect::FindOrCreate(Player);
	const auto Request = Bridge->AddRequest(2, 750.f);
	TestEqual(TEXT("Grant changes only the airborne jump setting"), Movement->JumpZVelocity, 500.f);
	TestEqual(TEXT("Bridge supplies configured air jump speed"), Movement->GetSkillAirJumpZVelocity(), 750.f);
	Movement->SetMovementMode(MOVE_Walking);
	Movement->Velocity = FVector::ZeroVector;
	Player->Jump(); Player->CheckJumpInput(1.f / 60.f);
	TestTrue(TEXT("First jump uses baseline speed"), FMath::IsNearlyEqual(Movement->Velocity.Z, 500.0));
	TestEqual(TEXT("First jump consumes one count"), Player->JumpCurrentCount, 1);
	Player->CheckJumpInput(1.f / 60.f);
	TestTrue(TEXT("Holding first jump does not use airborne boost"), FMath::IsNearlyEqual(Movement->Velocity.Z, 500.0));
	Player->StopJumping(); Movement->Velocity.Z = -200.f;
	Player->Jump(); Player->CheckJumpInput(1.f / 60.f);
	TestTrue(TEXT("Second jump replaces downward velocity with configured speed"), FMath::IsNearlyEqual(Movement->Velocity.Z, 750.0));
	TestEqual(TEXT("Second jump consumes second count"), Player->JumpCurrentCount, 2);
	TestEqual(TEXT("Movement baseline is restored after DoJump"), Movement->JumpZVelocity, 500.f);
	Player->StopJumping(); Movement->Velocity.Z = -100.f;
	Player->Jump(); Player->CheckJumpInput(1.f / 60.f);
	TestTrue(TEXT("Third jump is still rejected"), FMath::IsNearlyEqual(Movement->Velocity.Z, -100.0));
	Player->StopJumping();
	const auto Higher = Bridge->AddRequest(3, 900.f);
	TestEqual(TEXT("Overlapping grants choose highest air speed"), Movement->GetSkillAirJumpZVelocity(), 900.f);
	Bridge->RemoveRequest(Higher);
	TestEqual(TEXT("Removing overlapping grant restores remaining air speed"), Movement->GetSkillAirJumpZVelocity(), 750.f);
	Bridge->RemoveRequest(Request);
	TestEqual(TEXT("Last removal clears override"), Movement->GetSkillAirJumpZVelocity(), 0.f);
	TestEqual(TEXT("Last removal restores jump count"), Player->JumpMaxCount, 1);
	TestEqual(TEXT("Last removal keeps normal jump speed"), Movement->JumpZVelocity, 500.f);
	Bridge = ANF_JumpCountEffect::FindOrCreate(Player);
	const auto Lower = Bridge->AddRequest(2, 300.f);
	Player->JumpCurrentCount = 1; Player->JumpCurrentCountPreJump = 1;
	Movement->Velocity.Z = 450.f;
	Player->Jump(); Player->CheckJumpInput(1.f / 60.f);
	TestTrue(TEXT("A lower second jump does not inherit the first jump's rising speed"), FMath::IsNearlyEqual(Movement->Velocity.Z, 300.0));
	Player->StopJumping(); Bridge->RemoveRequest(Lower);
	Bridge = ANF_JumpCountEffect::FindOrCreate(Player);
	const auto Legacy = Bridge->AddRequest(2);
	Player->JumpCurrentCount = 1; Movement->Velocity.Z = -100.f;
	Player->Jump(); Player->CheckJumpInput(1.f / 60.f);
	TestTrue(TEXT("Zero setting preserves the normal airborne jump"), FMath::IsNearlyEqual(Movement->Velocity.Z, 500.0));
	Bridge->RemoveRequest(Legacy);
	return true;
}
#endif
