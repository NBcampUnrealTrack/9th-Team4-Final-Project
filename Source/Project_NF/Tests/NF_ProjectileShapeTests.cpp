#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "GamePlay/Combat/Components/NF_ProjectileLaunchComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_ProjectileShapeTest, "NF.Skills.Projectile.ShapeCollisionRadius",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_ProjectileShapeTest::RunTest(const FString& Parameters)
{
	auto* Capsule = NewObject<UCapsuleComponent>();
	Capsule->InitCapsuleSize(4.f, 12.f);
	TestEqual(TEXT("Capsule preview covers its half height"), UNF_ProjectileLaunchComponent::GetCollisionRadius(Capsule, true), 12.f);
	Capsule->SetRelativeScale3D(FVector(2.f));
	TestEqual(TEXT("Template capsule includes authored scale"), UNF_ProjectileLaunchComponent::GetCollisionRadius(Capsule, true), 24.f);
	TestEqual(TEXT("Runtime capsule includes component scale"), UNF_ProjectileLaunchComponent::GetCollisionRadius(Capsule), 24.f);
	auto* Sphere = NewObject<USphereComponent>();
	Sphere->InitSphereRadius(5.f);
	TestEqual(TEXT("Sphere radius is unchanged"), UNF_ProjectileLaunchComponent::GetCollisionRadius(Sphere, true), 5.f);
	auto* Box = NewObject<UBoxComponent>();
	Box->InitBoxExtent(FVector(3.f, 4.f, 12.f));
	TestEqual(TEXT("Box keeps circumscribed radius"), UNF_ProjectileLaunchComponent::GetCollisionRadius(Box, true), 13.f);
	TestEqual(TEXT("Missing collision is rejected"), UNF_ProjectileLaunchComponent::GetCollisionRadius(nullptr), 0.f);
	Capsule->InitCapsuleSize(0.f, 0.f);
	TestEqual(TEXT("Empty capsule is rejected"), UNF_ProjectileLaunchComponent::GetCollisionRadius(Capsule, true), 0.f);
	return true;
}
#endif
