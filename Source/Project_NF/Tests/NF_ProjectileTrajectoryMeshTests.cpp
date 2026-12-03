#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStaticsTypes.h"
#include "GamePlay/Combat/Projectiles/NF_ProjectileTrajectoryComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_ProjectileTrajectoryMeshTest, "NF.Skills.Preview.TrajectoryMeshPool",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_ProjectileTrajectoryMeshTest::RunTest(const FString& Parameters)
{
    const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(true)
        .CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
    auto* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
    if (!TestNotNull(TEXT("World"), World)) { return false; }
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { GEngine->DestroyWorldContext(World); World->DestroyWorld(false); };
    auto* Owner = World->SpawnActor<AActor>();
    auto* Preview = NewObject<UNF_ProjectileTrajectoryComponent>(Owner);
    Owner->AddInstanceComponent(Preview);
    Preview->RegisterComponent();
    if (!TestNotNull(TEXT("Default path mesh"), Preview->PathMesh.Get())) { return false; }
    TestNotNull(TEXT("Cookable spline material"), Preview->PreviewMaterial.Get());
    FPredictProjectilePathResult Path;
    Path.PathData.Emplace(FVector(0, 0, 100), FVector(100, 0, 100), 0.f);
    Path.PathData.Emplace(FVector(100, 0, 150), FVector(100, 0, 0), 1.f);
    Path.PathData.Emplace(FVector(200, 0, 100), FVector(100, 0, -100), 2.f);
    Path.HitResult.ImpactPoint = Path.PathData.Last().Location;
    Path.HitResult.ImpactNormal = FVector::UpVector;
    Preview->StartPreview();
    Preview->UpdateMeshPreview(Path, true);
    if (!TestEqual(TEXT("Two path segments"), Preview->PathSegments.Num(), 2)) { return false; }
    auto* First = Preview->PathSegments[0].Get();
    TestEqual(TEXT("Visual has no collision"), First->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
    TestTrue(TEXT("Impact is visible"), Preview->ImpactMarker && Preview->ImpactMarker->IsVisible());
    Preview->MaxPathSegments = 1;
    Preview->UpdateMeshPreview(Path, false);
    TestTrue(TEXT("First segment reused"), Preview->PathSegments[0] == First);
    TestFalse(TEXT("Unused pooled segment hidden"), Preview->PathSegments[1]->IsVisible());
    TestTrue(TEXT("Capped path retains final endpoint"),
        First->GetComponentTransform().TransformPosition(First->GetEndPosition()).Equals(Path.PathData.Last().Location));
    TestFalse(TEXT("No hit hides marker"), Preview->ImpactMarker->IsVisible());
    Preview->StopPreview();
    TestFalse(TEXT("Stop hides path immediately"), First->IsVisible());
    Preview->DestroyComponent();
    TestEqual(TEXT("Component destruction releases pool"), Preview->PathSegments.Num(), 0);
    TestNull(TEXT("Component destruction releases marker"), Preview->ImpactMarker.Get());
    return true;
}
#endif
