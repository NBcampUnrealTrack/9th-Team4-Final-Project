#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UI/Minimap/NF_MinimapGeometry.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_MinimapCircleTest, "NF.UI.Minimap.CircularClipping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_MinimapCircleTest::RunTest(const FString& Parameters)
{
	const FVector2D Center(150, 100);
	const double Radius = 70;
	const auto Map = NFMinimapGeometry::ClipBoxToCircle(FVector2D(80, 30), FVector2D(140), Center, Radius);
	TestTrue(TEXT("Background and full map are clipped to a circular polygon"), Map.Num() >= 64);
	for (FVector2D Point : Map)
	{
		TestTrue(TEXT("Circle remains centered in a wide HUD slot"), FMath::IsNearlyEqual((Point - Center).Size(), Radius, 0.001));
	}
	const auto Inside = NFMinimapGeometry::ClipBoxToCircle(FVector2D(140, 90), FVector2D(20), Center, Radius);
	TestEqual(TEXT("Interior icon keeps its full rectangle"), Inside.Num(), 4);
	const auto Outside = NFMinimapGeometry::ClipBoxToCircle(FVector2D(80, 30), FVector2D(5), Center, Radius);
	TestTrue(TEXT("Square corner outside circle is invisible"), Outside.IsEmpty());
	const FVector2D IconPosition(205, 90), IconSize(30, 20);
	const auto Edge = NFMinimapGeometry::ClipBoxToCircle(IconPosition, IconSize, Center, Radius);
	TestTrue(TEXT("Partially visible icon is retained"), Edge.Num() >= 3);
	for (FVector2D Point : Edge)
	{
		TestTrue(TEXT("Icon cannot bleed beyond circle"), (Point - Center).Size() <= Radius + 0.001);
		const FVector2D UV = (Point - IconPosition) / IconSize;
		TestTrue(TEXT("Clipping preserves valid texture coordinates"), UV.X >= -0.001 && UV.X <= 1.001 && UV.Y >= -0.001 && UV.Y <= 1.001);
	}
	for (FVector2D Direction : {FVector2D(1, 0), FVector2D(1, 1), FVector2D(-1, -1)})
	{
		const auto Arrow = NFMinimapGeometry::InsetCirclePosition(Center + Direction * 1000, Center, Radius, 18);
		TestTrue(TEXT("Offscreen arrow uses the same circular inset in every direction"), FMath::IsNearlyEqual((Arrow - Center).Size(), 52.0, 0.001));
	}
	TestTrue(TEXT("Oversized arrow cannot invert its boundary"), NFMinimapGeometry::InsetCirclePosition(Center + FVector2D(1000, 0), Center, Radius, 100).Equals(Center));
	TestTrue(TEXT("Invalid radius produces no geometry"), NFMinimapGeometry::ClipBoxToCircle(FVector2D::ZeroVector, FVector2D(10), Center, 0).IsEmpty());
	return true;
}
#endif
