#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GAS/Foundation/NF_AbilitySystemComponent.h"
#include "GamePlay/Combat/Skill/Active/Movement/NFGA_Teleport.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_TeleportTest, "NF.Skills.Teleport.InputAndArrival",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNF_TeleportTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
		.CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
	auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	const auto Box = [World](FVector Position, FVector Extent, bool bVisibleToTrace)
	{
		auto* Actor = World->SpawnActor<AActor>();
		auto* Shape = NewObject<UBoxComponent>(Actor);
		Actor->AddInstanceComponent(Shape); Actor->SetRootComponent(Shape);
		Shape->SetBoxExtent(Extent);
		Shape->SetCollisionObjectType(ECC_WorldStatic);
		Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Shape->SetCollisionResponseToAllChannels(ECR_Block);
		if (!bVisibleToTrace) { Shape->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore); }
		Shape->RegisterComponent(); Actor->SetActorLocation(Position);
		return Actor;
	};
	Box(FVector(0, 0, -20), FVector(5000, 5000, 20), true);
	auto* Character = World->SpawnActor<ACharacter>(FVector(0, 0, 100), FRotator::ZeroRotator);
	auto* Controller = World->SpawnActor<APlayerController>();
	Controller->Possess(Character);
	Controller->SetControlRotation(FRotator(-20, 0, 0));
	auto* ASC = NewObject<UNF_AbilitySystemComponent>(Character);
	Character->AddInstanceComponent(ASC); ASC->RegisterComponent();
	ASC->InitAbilityActorInfo(Character, Character);
	const auto Handle = ASC->GiveAbility(FGameplayAbilitySpec(UNFGA_Teleport::StaticClass(), 1, 7));
	auto* Skill = Cast<UNFGA_Teleport>(ASC->FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
	if (!TestNotNull(TEXT("Teleport granted"), Skill))
	{
		GEngine->DestroyWorldContext(World); World->DestroyWorld(false); return false;
	}
	const FVector Initial = Character->GetActorLocation();
	ASC->AbilityLocalInputPressed(7);
	TestTrue(TEXT("First press starts aiming"), Skill->IsLocalInputHolding());
	TestTrue(TEXT("First press does not teleport"), Character->GetActorLocation().Equals(Initial));
	ASC->AbilityLocalInputReleased(7);
	TestTrue(TEXT("Key release keeps aiming"), Skill->IsLocalInputHolding());
	ASC->AbilityLocalInputPressed(7);
	TestFalse(TEXT("Second press ends aiming"), Skill->IsLocalInputHolding());
	TestTrue(TEXT("Second press teleports to the selected ground"), Character->GetActorLocation().X > Initial.X + 100.f);
	TestFalse(TEXT("Instant teleport finishes its ability"), Skill->IsActive());

	Character->SetActorLocation(Initial);
	FVector Arrival;
	const FVector Ground(400, 200, 0);
	TestTrue(TEXT("Clear walkable floor accepts capsule"), Skill->ResolveArrival(Character, Ground, Arrival));
	TestFalse(TEXT("Target beyond range is rejected"), Skill->ResolveArrival(Character, FVector(4000, 0, 0), Arrival));
	TestFalse(TEXT("Target with no floor is rejected"), Skill->ResolveArrival(Character, FVector(400, 0, 500), Arrival));
	const auto Target = UNFGA_SkillBase::MakeSkillTargetData(ENF_SkillTargetKind::GroundPoint, Ground, FVector::ForwardVector);
	Skill->GetMutableActiveDefaults().CastTime = 1.f;
	TestTrue(TEXT("Server starts delayed teleport"), ASC->RequestSkillActivationWithTarget(Handle, Target));
	TestTrue(TEXT("Cast delay keeps original position"), Character->GetActorLocation().Equals(Initial));
	// Visibility는 무시하지만 Pawn은 막는 물체: 바닥 트레이스만으로 통과하지 않아야 한다.
	auto* Blocker = Box(Ground + FVector(0, 0, 100), FVector(80, 80, 100), false);
	TestFalse(TEXT("Occupied arrival rejects the capsule"), Skill->ResolveArrival(Character, Ground, Arrival));
	World->Tick(LEVELTICK_TimeOnly, 1.1f);
	TestFalse(TEXT("Blocked destination ends delayed teleport"), Skill->IsActive());
	TestTrue(TEXT("Obstacle added during cast prevents movement"), Character->GetActorLocation().Equals(Initial));
	Blocker->Destroy();
	TestTrue(TEXT("Can start after invalid destination"), ASC->RequestSkillActivationWithTarget(Handle, Target));
	ASC->CancelAbilityHandle(Handle);
	World->Tick(LEVELTICK_TimeOnly, 1.1f);
	TestTrue(TEXT("Cancel clears the teleport timer"), Character->GetActorLocation().Equals(Initial));
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
