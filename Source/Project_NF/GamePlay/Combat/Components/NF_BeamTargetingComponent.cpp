#include "GamePlay/Combat/Components/NF_BeamTargetingComponent.h"
#include "GamePlay/Combat/Skill/Preview/NF_SkillViewPoint.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Math/RotationMatrix.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/ConstructorHelpers.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Components/DecalComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

UNF_BeamTargetingComponent::UNF_BeamTargetingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	VisualMesh = Cube.Object;
}

bool UNF_BeamTargetingComponent::CalculateBeam(AActor* Avatar, FVector& Start, FVector& End, FHitResult* OutHit) const
{
	if (OutHit) { *OutHit = FHitResult(); }
	if (!IsValid(Avatar) || !GetWorld() || !FMath::IsFinite(Range) || Range <= 0.0f
		|| !FMath::IsFinite(HalfWidth) || HalfWidth <= 0.0f || ViewOffset.ContainsNaN()) { return false; }
	FVector Eyes;
	FRotator Aim;
	Avatar->GetActorEyesViewPoint(Eyes, Aim);
	Start = Eyes + Aim.RotateVector(ViewOffset);
	// Select the local crosshair target from the camera, but keep the beam's origin on the avatar.
	FVector ViewLocation;
	FRotator ViewRotation;
	NFGetSkillViewPoint(Avatar, ViewLocation, ViewRotation);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NF_BeamTarget), false, Avatar);
	Params.AddIgnoredActor(GetOwner());
	FHitResult Hit;
	const FVector AimEnd = ViewLocation + ViewRotation.Vector() * Range;
	const bool bAimHit = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, AimEnd, TraceChannel, Params);
	End = bAimHit ? Hit.ImpactPoint : AimEnd;
	const FHitResult AimHit = Hit;
	// 눈과 발사 위치가 다를 때 발사 위치 앞의 벽도 검사한다.
	// ViewOffset으로 시작점이 이동해도 실제 빔 길이는 Range 이내로 제한한다.
	End = Start + (End - Start).GetClampedToMaxSize(Range);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, Params))
	{
		End = Hit.ImpactPoint;
		if (OutHit) { *OutHit = Hit; }
	}
	else if (OutHit && bAimHit && End.Equals(AimHit.ImpactPoint, KINDA_SMALL_NUMBER))
	{
		// 표면에서 정확히 끝나는 두 번째 트레이스가 누락되면 원래 조준 충돌을 사용한다.
		*OutHit = AimHit;
	}
	return !Start.ContainsNaN() && !End.ContainsNaN() && FVector::DistSquared(Start, End) > 1.0;
}

void UNF_BeamTargetingComponent::ShowBeam(FVector Start, FVector End)
{
	if (GetNetMode() == NM_DedicatedServer || Start.ContainsNaN() || End.ContainsNaN()) { HideBeam(); return; }
	if (VisualNiagara)
	{
		if (BeamMesh) { BeamMesh->SetVisibility(false); }
		if (!BeamNiagara)
		{
			BeamNiagara = NewObject<UNiagaraComponent>(GetOwner());
			BeamNiagara->SetAutoActivate(false);
			BeamNiagara->SetAutoDestroy(false);
			BeamNiagara->SetAsset(VisualNiagara);
			BeamNiagara->RegisterComponent();
		}
		else if (BeamNiagara->GetAsset() != VisualNiagara)
		{
			BeamNiagara->DeactivateImmediate();
			BeamNiagara->SetAsset(VisualNiagara);
		}
		const FVector Delta = End - Start;
		const float BeamLength = Delta.Size();
		const float ReferenceLength = FMath::IsFinite(NiagaraReferenceLength) && NiagaraReferenceLength > 0.0f
			? NiagaraReferenceLength : 330.0f;
		const FQuat BeamRotation = Delta.Rotation().Quaternion();
		const FQuat OffsetRotation = FRotator(VisualRotationOffset.Y, VisualRotationOffset.Z, VisualRotationOffset.X).Quaternion();
		const FVector VisualOrigin = bNiagaraOriginAtCenter ? (Start + End) * 0.5f : Start;
		BeamNiagara->SetWorldLocationAndRotation(VisualOrigin, BeamRotation * OffsetRotation);
		if (!BeamScaleParameter.IsNone()) { BeamNiagara->SetVariableVec3(BeamScaleParameter, FVector(1.0f, 1.0f, BeamLength / ReferenceLength)); }
		if (!BeamLengthParameter.IsNone()) { BeamNiagara->SetVariableFloat(BeamLengthParameter, BeamLength); }
		if (!BeamStartParameter.IsNone()) { BeamNiagara->SetVariablePosition(BeamStartParameter, Start); }
		if (!BeamEndParameter.IsNone()) { BeamNiagara->SetVariablePosition(BeamEndParameter, End); }
		if (!BeamWidthParameter.IsNone()) { BeamNiagara->SetVariableFloat(BeamWidthParameter, HalfWidth * 2.0f); }
		BeamNiagara->SetVisibility(true);
		if (!BeamNiagara->IsActive()) { BeamNiagara->Activate(true); }
		return;
	}
	if (BeamNiagara) { BeamNiagara->DeactivateImmediate(); BeamNiagara->SetVisibility(false); }
	if (!VisualMesh) { HideBeam(); return; }
	if (!BeamMesh)
	{
		BeamMesh = NewObject<UStaticMeshComponent>(GetOwner());
		BeamMesh->SetMobility(EComponentMobility::Movable);
		BeamMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BeamMesh->SetCastShadow(false);
		BeamMesh->SetStaticMesh(VisualMesh);
		if (VisualMaterial) { BeamMesh->SetMaterial(0, VisualMaterial); }
		BeamMesh->RegisterComponent();
	}
	const FVector Delta = End - Start;
	BeamMesh->SetWorldTransform(FTransform(Delta.Rotation(), (Start + End) * 0.5f,
		FVector(Delta.Size() / 100.0f, HalfWidth * 0.02f, HalfWidth * 0.02f)));
	BeamMesh->SetVisibility(true);
}
void UNF_BeamTargetingComponent::UpdateImpactDecal(bool bSurfaceHit, FVector Location, FVector Normal,
    UPrimitiveComponent* HitComponent, FName BoneName, FVector BeamDirection)
{
    if (GetNetMode() == NM_DedicatedServer || !GetWorld()) { return; }
    if (!bSurfaceHit || !IsValid(HitComponent) || !ImpactDecalMaterial || Location.ContainsNaN() || Normal.ContainsNaN()) { bWasHittingSurface = false; return; }
    if (!ImpactDecalMaterial->GetMaterial() || ImpactDecalMaterial->GetMaterial()->MaterialDomain != MD_DeferredDecal
        || ImpactDecalSize.ContainsNaN() || ImpactDecalSize.GetMin() <= 0.0f
        || !FMath::IsFinite(ImpactDecalLifetime) || ImpactDecalLifetime <= 0.0f
        || !FMath::IsFinite(ImpactDecalInterval) || ImpactDecalInterval <= 0.0f
        || !FMath::IsFinite(ImpactDecalSpacing) || ImpactDecalSpacing <= 0.0f
        || !FMath::IsFinite(MaxDecalConnectDistance) || MaxDecalConnectDistance <= 0.0f
        || !FMath::IsFinite(PathRotationJitter) || PathRotationJitter < 0.0f
        || !FMath::IsFinite(DecalTextureLengthFraction) || DecalTextureLengthFraction < 0.1f || DecalTextureLengthFraction > 1.0f
        || !FMath::IsFinite(DecalSegmentOverlap) || DecalSegmentOverlap < 0.0f || DecalSegmentOverlap > 0.1f
        || !FMath::IsFinite(ImpactDecalFadeDuration) || ImpactDecalFadeDuration < 0.0f
        || !FMath::IsFinite(ImpactDecalFadeInDuration) || ImpactDecalFadeInDuration < 0.0f
        || ImpactDecalRotationRange.ContainsNaN() || ImpactDecalScaleRange.ContainsNaN()
        || ImpactDecalScaleRange.GetMin() <= 0.0f || MaxImpactDecals <= 0) { bWasHittingSurface = false; return; }
    // 캡슐에 맞으면 표시 메시의 Physics Asset을 추가 검사한다. CPU 스키닝은 사용하지 않는다.
    if (!HitComponent->IsA<UStaticMeshComponent>() && (!HitComponent->IsA<USkeletalMeshComponent>() || !HitComponent->IsVisible()))
    {
        USkeletalMeshComponent* Visual = nullptr;
        TArray<USkeletalMeshComponent*> Meshes;
        HitComponent->GetOwner()->GetComponents(Meshes);
        for (auto* Mesh : Meshes) { if (Mesh->GetFName() == CharacterDecalMeshName && Mesh->IsVisible()) { Visual = Mesh; break; } }
        if (!Visual) { for (auto* Mesh : Meshes) { if (Mesh->IsVisible() && Mesh->GetSkinnedAsset()) { Visual = Mesh; break; } } }
        FHitResult Hit;
        const FVector Direction = BeamDirection.GetSafeNormal();
        FCollisionQueryParams Params(SCENE_QUERY_STAT(BeamDecalCharacter), true);
        if (!Visual || Direction.IsNearlyZero() || !Visual->LineTraceComponent(Hit, Location - Direction * 100.0f, Location + Direction * 100.0f, Params)) { bWasHittingSurface = false; return; }
        HitComponent = Visual; Location = Hit.ImpactPoint; Normal = Hit.ImpactNormal; BoneName = Hit.BoneName;
    }
    if (!HitComponent->bReceivesDecals || Normal.IsNearlyZero() || (HitComponent->IsA<USkeletalMeshComponent>() && BoneName.IsNone())) { bWasHittingSurface = false; return; }
    const double Now = GetWorld()->GetTimeSeconds();
    const bool bFitPath = bAlignDecalsToPath && bFitDecalLengthToPath;
    // 회전 구간을 놓치지 않도록 경로 모드에서는 호출마다 전달된 충돌 위치를 사용한다.
    if (!bFitPath && LastDecalTime >= 0.0 && Now - LastDecalTime < ImpactDecalInterval) { return; }
    const FVector N = Normal.GetSafeNormal();
    const FTransform Anchor = HitComponent->GetSocketTransform(BoneName, RTS_World);
    const bool bSame = bWasHittingSurface && LastDecalComponent.Get() == HitComponent && LastDecalBone == BoneName;
    const FVector Previous = bSame ? Anchor.TransformPosition(LastDecalLocalPosition) : Location;
    const float Distance = FVector::Distance(Previous, Location);
    const bool bConnect = bSame && Distance <= MaxDecalConnectDistance && Now - LastDecalTime < 0.2 && FVector::DotProduct(N, LastDecalNormal) > 0.5f;
    const auto SaveContact = [&]()
    {
        LastDecalComponent = HitComponent; LastDecalBone = BoneName;
        LastDecalLocalPosition = Anchor.InverseTransformPosition(Location);
        LastDecalLocation = Location; LastDecalNormal = N; LastDecalTime = Now; bWasHittingSurface = true;
    };
    // 첫 충돌/접촉 단절/다른 표면에서는 시작점만 기록해 고정 길이 돌출을 방지한다.
    if (bFitPath && (!bConnect || Distance <= KINDA_SMALL_NUMBER)) { SaveContact(); return; }
    if (!bFitPath && bSame && Distance < ImpactDecalSpacing && FVector::DotProduct(N, LastDecalNormal) > 0.95f && Now - LastDecalTime < ImpactDecalLifetime) { return; }
    const float Step = bFitPath ? FMath::Min(ImpactDecalSpacing, 2.0f) : ImpactDecalSpacing;
    // 보간 상한을 넘는 이동은 연결하지 않아 구간이 길게 늘어나는 것을 방지한다.
    if (bFitPath && Distance > Step * 128.0f) { SaveContact(); return; }
    const int32 Count = bConnect ? FMath::Clamp(FMath::CeilToInt(Distance / Step), 1, bFitPath ? 128 : 16) : 1;
    const auto ProjectToSurface = [&](const FVector& Candidate, FVector& OutPoint, FVector& OutNormal)
    {
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(BeamDecalProject), true);
        const float Depth = FMath::Max(10.0f, ImpactDecalSize.X * 2.0f);
        if (!HitComponent->LineTraceComponent(Hit, Candidate + N * Depth, Candidate - N * Depth, Params)
            || Hit.BoneName != BoneName || Hit.ImpactNormal.IsNearlyZero()) { return false; }
        OutPoint = Hit.ImpactPoint; OutNormal = Hit.ImpactNormal.GetSafeNormal();
        return FVector::DotProduct(OutNormal, N) > 0.5f;
    };
    ImpactDecals.RemoveAll([](const TWeakObjectPtr<UDecalComponent>& D) { return !D.IsValid(); });
    bool bSpawned = false;
    for (int32 I = 1; I <= Count; ++I)
    {
        FVector SegmentStart = bConnect ? FMath::Lerp(Previous, Location, static_cast<float>(I - 1) / Count) : Location;
        FVector SegmentEnd = bConnect ? FMath::Lerp(Previous, Location, static_cast<float>(I) / Count) : Location;
        FVector Point = SegmentEnd;
        FVector SurfaceNormal = N;
        if (bConnect)
        {
            if (bFitPath)
            {
                FVector StartNormal, EndNormal;
                if (!ProjectToSurface(SegmentStart, SegmentStart, StartNormal)
                    || !ProjectToSurface(SegmentEnd, SegmentEnd, EndNormal)
                    || FVector::DotProduct(StartNormal, EndNormal) < 0.95f
                    || !ProjectToSurface((SegmentStart + SegmentEnd) * 0.5f, Point, SurfaceNormal)) { continue; }
                // 구멍이나 단차 너머로 선을 연결하지 않는다.
                if (FVector::Distance(Point, (SegmentStart + SegmentEnd) * 0.5f) > Step * 0.5f) { continue; }
            }
            else if (!ProjectToSurface(Point, Point, SurfaceNormal)) { continue; }
        }
        const FVector Movement = bFitPath ? SegmentEnd - SegmentStart : Location - Previous;
        const float SegmentLength = FVector::VectorPlaneProject(Movement, SurfaceNormal).Size();
        if (bFitPath && SegmentLength <= KINDA_SMALL_NUMBER) { continue; }
        FVector Tangent = FVector::VectorPlaneProject(Movement, SurfaceNormal).GetSafeNormal();
        if (Tangent.IsNearlyZero()) { Tangent = FVector::CrossProduct(SurfaceNormal, FVector::UpVector).GetSafeNormal(); }
        if (Tangent.IsNearlyZero()) { Tangent = FVector::RightVector; }
        const float Angle = bAlignDecalsToPath ? (bFitPath ? 0.0f : FMath::FRandRange(-PathRotationJitter, PathRotationJitter))
            : FMath::FRandRange(FMath::Min(ImpactDecalRotationRange.X, ImpactDecalRotationRange.Y), FMath::Max(ImpactDecalRotationRange.X, ImpactDecalRotationRange.Y));
        const FQuat Base = bAlignDecalsToPath
            ? (bDecalLengthAlongY ? FRotationMatrix::MakeFromXY(SurfaceNormal, Tangent).ToQuat() : FRotationMatrix::MakeFromXZ(SurfaceNormal, Tangent).ToQuat())
            : SurfaceNormal.Rotation().Quaternion();
        const FQuat Rotation = Base * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Angle));
        const float Scale = FMath::FRandRange(FMath::Min(ImpactDecalScaleRange.X, ImpactDecalScaleRange.Y), FMath::Max(ImpactDecalScaleRange.X, ImpactDecalScaleRange.Y));
        FVector Size(ImpactDecalSize.X, ImpactDecalSize.Y * Scale, ImpactDecalSize.Z * Scale);
        if (bFitPath)
        {
            // DecalSize는 반크기다. 텍스처 양끝 여백을 보정해 흰 부분을 구간 길이에 맞춘다.
            const float HalfLength = SegmentLength * 0.5f * (1.0f + DecalSegmentOverlap) / DecalTextureLengthFraction;
            if (bDecalLengthAlongY) { Size.Y = HalfLength; }
            else { Size.Z = HalfLength; }
        }
        while (ImpactDecals.Num() >= MaxImpactDecals)
        {
            if (auto* Oldest = ImpactDecals[0].Get()) { Oldest->DestroyComponent(); }
            ImpactDecals.RemoveAt(0);
        }
        UDecalComponent* Decal = UGameplayStatics::SpawnDecalAttached(ImpactDecalMaterial, Size, HitComponent, BoneName,
            Point, Rotation.Rotator(), EAttachLocation::KeepWorldPosition, ImpactDecalLifetime);
        if (!Decal) { continue; }
        if (ImpactDecalVariantCount > 1 && !ImpactDecalVariantParameter.IsNone())
        {
            if (auto* MID = Decal->CreateDynamicMaterialInstance()) { MID->SetScalarParameterValue(ImpactDecalVariantParameter, FMath::RandRange(0, ImpactDecalVariantCount - 1)); }
        }
        const float FadeIn = FMath::Min(ImpactDecalFadeInDuration, ImpactDecalLifetime);
        const float FadeOut = FMath::Min(ImpactDecalFadeDuration, ImpactDecalLifetime);
        if (FadeIn > 0.0f) { Decal->SetFadeIn(0.0f, FadeIn); }
        if (FadeOut > 0.0f) { Decal->SetFadeOut(ImpactDecalLifetime - FadeOut, FadeOut, false); }
        ImpactDecals.Add(Decal); bSpawned = true;
    }
    if (bSpawned || bFitPath)
    {
        SaveContact();
    }
}
void UNF_BeamTargetingComponent::HideBeam()
{
    bWasHittingSurface = false;
    LastDecalComponent.Reset(); LastDecalBone = NAME_None;
    if (BeamMesh) { BeamMesh->SetVisibility(false); }
    if (BeamNiagara) { BeamNiagara->DeactivateImmediate(); BeamNiagara->SetVisibility(false); }
}
void UNF_BeamTargetingComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    HideBeam();
    if (BeamMesh) { BeamMesh->DestroyComponent(); BeamMesh = nullptr; }
    if (BeamNiagara) { BeamNiagara->DestroyComponent(); BeamNiagara = nullptr; }
    Super::EndPlay(Reason);
}
