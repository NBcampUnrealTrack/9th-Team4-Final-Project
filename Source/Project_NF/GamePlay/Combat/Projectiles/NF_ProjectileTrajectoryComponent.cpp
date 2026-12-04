#include "GamePlay/Combat/Projectiles/NF_ProjectileTrajectoryComponent.h"
#include "GamePlay/Combat/Components/NF_TeamBarrierComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

UNF_ProjectileTrajectoryComponent::UNF_ProjectileTrajectoryComponent()
{
	// 부착된 표시 액터가 최신 데이터를 전달한다. 자체 갱신/GA 의존성은 없다.
	PrimaryComponentTick.bCanEverTick = false;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(
		TEXT("/Game/ProjectNF/Dev/Resource/Material/Skill/M_TrajectoryPreview.M_TrajectoryPreview"));
	if (Cylinder.Succeeded()) { PathMesh = Cylinder.Object; }
	if (Sphere.Succeeded()) { ImpactMarkerMesh = Sphere.Object; }
	if (Material.Succeeded()) { PreviewMaterial = Material.Object; }
}

void UNF_ProjectileTrajectoryComponent::StartPreview()
{
	bPreviewEnabled = true;
	bHasPredictedImpact = false;
}

void UNF_ProjectileTrajectoryComponent::StopPreview()
{
	bPreviewEnabled = false;
	bHasPredictedImpact = false;
	HideMeshPreview();
}

void UNF_ProjectileTrajectoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopPreview();
	DestroyMeshPreview();
	Super::EndPlay(EndPlayReason);
}

bool UNF_ProjectileTrajectoryComponent::GetPredictedImpact(FHitResult& OutHit) const
{
	OutHit = bHasPredictedImpact ? PredictedImpact : FHitResult();
	return bHasPredictedImpact;
}

void UNF_ProjectileTrajectoryComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	DestroyMeshPreview();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UNF_ProjectileTrajectoryComponent::UpdatePreview(FVector StartLocation, FVector LaunchVelocity,
	float ProjectileRadius, float GravityZ, float FlightTime)
{
	bHasPredictedImpact = false;
	// 플레이어에 직접 붙이거나, 플레이어를 Instigator로 가진 표시 액터에 부착할 수 있다.
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn && GetOwner())
	{
		Pawn = GetOwner()->GetInstigator();
	}
	if (!bPreviewEnabled || !Pawn || !Pawn->IsLocallyControlled() || GetNetMode() == NM_DedicatedServer
		|| StartLocation.ContainsNaN() || LaunchVelocity.ContainsNaN() || !FMath::IsFinite(ProjectileRadius)
		|| !FMath::IsFinite(GravityZ) || !FMath::IsFinite(FlightTime) || !FMath::IsFinite(SimulationFrequency))
	{
		HideMeshPreview();
		return;
	}

	FPredictProjectilePathParams Params(FMath::Max(ProjectileRadius, 1.0f), StartLocation,
		LaunchVelocity, FMath::Max(FlightTime, 0.1f), TraceChannel, GetOwner());
	Params.SimFrequency = FMath::Clamp(SimulationFrequency, 10.0f, 60.0f);
	Params.ActorsToIgnore.Add(Pawn);
	for (AActor* Barrier : UNF_TeamBarrierComponent::GetFriendlyBarriers(Pawn)) { Params.ActorsToIgnore.Add(Barrier); }
	// PredictProjectilePath는 0을 월드 중력 사용으로 해석하므로 무중력은 극소값으로 표현한다.
	Params.OverrideGravityZ = FMath::IsNearlyZero(GravityZ) ? SMALL_NUMBER : GravityZ;
	FPredictProjectilePathResult Result;
	const bool bHit = UGameplayStatics::PredictProjectilePath(this, Params, Result);
	bHasPredictedImpact = bHit;
	PredictedImpact = Result.HitResult;
	UpdateMeshPreview(Result, bHit);
}

void UNF_ProjectileTrajectoryComponent::HideMeshPreview()
{
	for (const auto& Segment : PathSegments) { if (IsValid(Segment)) { Segment->SetVisibility(false); } }
	if (IsValid(ImpactMarker)) { ImpactMarker->SetVisibility(false); }
}

void UNF_ProjectileTrajectoryComponent::DestroyMeshPreview()
{
	for (const auto& Segment : PathSegments) { if (IsValid(Segment)) { Segment->DestroyComponent(); } }
	PathSegments.Reset();
	if (IsValid(ImpactMarker)) { ImpactMarker->DestroyComponent(); }
	ImpactMarker = nullptr;
	PathMaterialInstance = nullptr;
	ImpactMaterialInstance = nullptr;
}

void UNF_ProjectileTrajectoryComponent::UpdateMeshPreview(const FPredictProjectilePathResult& Result, bool bHit)
{
	if (!GetOwner() || !GetWorld() || GetNetMode() == NM_DedicatedServer) { HideMeshPreview(); return; }
	if (PreviewMaterial)
	{
		if (!PathMaterialInstance || PathMaterialInstance->Parent != PreviewMaterial)
		{
			PathMaterialInstance = UMaterialInstanceDynamic::Create(PreviewMaterial, this);
			ImpactMaterialInstance = UMaterialInstanceDynamic::Create(PreviewMaterial, this);
		}
		PathMaterialInstance->SetVectorParameterValue(ColorParameter, FLinearColor(PathColor));
		ImpactMaterialInstance->SetVectorParameterValue(ColorParameter, FLinearColor(ImpactColor));
	}
	const auto ConfigureMesh = [this](UStaticMeshComponent* Component)
	{
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetReceivesDecals(false);
		Component->SetAbsolute(true, true, true);
		if (GetOwner()->GetRootComponent()) { Component->SetupAttachment(GetOwner()->GetRootComponent()); }
	};
	const int32 PointCount = Result.PathData.Num();
	const int32 SegmentCount = PathMesh && PointCount > 1 ? FMath::Min(PointCount - 1, FMath::Clamp(MaxPathSegments, 1, 256)) : 0;
	const float Diameter = FMath::IsFinite(LineThickness) ? FMath::Max(LineThickness, 0.1f) : 2.f;
	FVector2D CrossSection(1.f, 1.f);
	if (PathMesh)
	{
		const FVector Size = PathMesh->GetBoundingBox().GetSize();
		// Spline의 횡단면 축 순서는 Forward X=YZ, Y=ZX, Z=XY.
		if (PathForwardAxis == ESplineMeshAxis::X) { CrossSection = FVector2D(Size.Y, Size.Z); }
		else if (PathForwardAxis == ESplineMeshAxis::Y) { CrossSection = FVector2D(Size.Z, Size.X); }
		else { CrossSection = FVector2D(Size.X, Size.Y); }
	}
	const FVector2D Scale(Diameter / FMath::Max(CrossSection.X, 0.01), Diameter / FMath::Max(CrossSection.Y, 0.01));
	for (int32 Index = 0; Index < SegmentCount; ++Index)
	{
		if (!PathSegments.IsValidIndex(Index))
		{
			auto* Segment = NewObject<USplineMeshComponent>(GetOwner());
			ConfigureMesh(Segment);
			Segment->SetbNeverNeedsCookedCollisionData(true);
			Segment->SetStaticMesh(PathMesh);
			Segment->RegisterComponent();
			PathSegments.Add(Segment);
		}
		auto* Segment = PathSegments[Index].Get();
		const int32 StartIndex = Index * (PointCount - 1) / SegmentCount;
		const int32 EndIndex = (Index + 1) * (PointCount - 1) / SegmentCount;
		const auto& Start = Result.PathData[StartIndex];
		const auto& End = Result.PathData[EndIndex];
		const float Time = FMath::Max(End.Time - Start.Time, 0.f);
		Segment->SetStaticMesh(PathMesh);
		Segment->SetForwardAxis(PathForwardAxis, false);
		// 작은 로컬 좌표로 구성해 큰 월드 좌표에서도 정밀도를 유지한다.
		Segment->SetWorldTransform(FTransform(FQuat::Identity, Start.Location));
		Segment->SetStartScale(Scale, false);
		Segment->SetEndScale(Scale, false);
		Segment->SetStartAndEnd(FVector::ZeroVector, Start.Velocity * Time, End.Location - Start.Location, End.Velocity * Time, false);
		if (PreviewMaterial && PathMaterialInstance)
		{
			for (int32 Slot = 0; Slot < PathMesh->GetStaticMaterials().Num(); ++Slot) { Segment->SetMaterial(Slot, PathMaterialInstance); }
		}
		Segment->UpdateMesh();
		Segment->SetVisibility(!Start.Location.Equals(End.Location, 0.01));
	}
	for (int32 Index = SegmentCount; Index < PathSegments.Num(); ++Index) { PathSegments[Index]->SetVisibility(false); }
	if (bHit && ImpactMarkerMesh)
	{
		if (!ImpactMarker)
		{
			ImpactMarker = NewObject<UStaticMeshComponent>(GetOwner());
			ConfigureMesh(ImpactMarker);
			ImpactMarker->RegisterComponent();
		}
		ImpactMarker->SetStaticMesh(ImpactMarkerMesh);
		const FVector Size = ImpactMarkerMesh->GetBoundingBox().GetSize();
		const float Radius = FMath::IsFinite(ImpactMarkerRadius) ? FMath::Max(ImpactMarkerRadius, 1.f) : 20.f;
		FVector Normal = Result.HitResult.ImpactNormal.GetSafeNormal();
		if (Normal.IsNearlyZero()) { Normal = FVector::UpVector; }
		ImpactMarker->SetWorldTransform(FTransform(FQuat::FindBetweenNormals(FVector::UpVector, Normal),
			Result.HitResult.ImpactPoint + Normal * 1.f,
			FVector(2.f * Radius / FMath::Max(Size.X, 0.01), 2.f * Radius / FMath::Max(Size.Y, 0.01),
				Diameter / FMath::Max(Size.Z, 0.01))));
		if (PreviewMaterial && ImpactMaterialInstance)
		{
			for (int32 Slot = 0; Slot < ImpactMarkerMesh->GetStaticMaterials().Num(); ++Slot) { ImpactMarker->SetMaterial(Slot, ImpactMaterialInstance); }
		}
		ImpactMarker->SetVisibility(true);
	}
	else if (ImpactMarker) { ImpactMarker->SetVisibility(false); }
}
