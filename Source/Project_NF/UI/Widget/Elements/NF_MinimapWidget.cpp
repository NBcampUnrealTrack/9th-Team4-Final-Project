#include "NF_MinimapWidget.h"
#include "GamePlay/Minimap/NF_MinimapGeometry.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Textures/SlateShaderResource.h"

#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Player/State/NF_PlayerState.h"
#include "Player/Data/DataAsset/NF_PlayerCosmeticDataAsset.h"
#include "GamePlay/Minimap/NF_MinimapSettings.h"

// @owner: 이정준 (구현: Codex) | 2026-10-15
// 목적: 북쪽 고정 미니맵의 로컬 표시. 외부 시스템이 허용한 좌표만 소비한다.
UNF_MinimapWidget::UNF_MinimapWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetClipping(EWidgetClipping::ClipToBounds);
}

void UNF_MinimapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	TeamColorDataAsset = GetDefault<UNF_MinimapSettings>()->TeamColorDataAsset.LoadSynchronous();
}

// @Owner: 이정준 (구현: Codex) | 2026-10-26
void UNF_MinimapWidget::SetSnapshot(const FNF_MinimapSnapshot& InSnapshot)
{
	bSnapshotDriven = true;
	bHasView = InSnapshot.bHasView && !InSnapshot.ViewLocation.ContainsNaN()
		&& FMath::IsFinite(InSnapshot.ViewYaw);
	Center = bHasView ? InSnapshot.ViewLocation : FVector::ZeroVector;
	CenterYaw = bHasView ? InSnapshot.ViewYaw : 0.0f;
	LocalTeamID = InSnapshot.LocalTeamID;
	Entries.Reset();
	if (bHasView)
	{
		Entries.Reserve(InSnapshot.Markers.Num());
		for (const FNF_MinimapMarker& Marker : InSnapshot.Markers)
		{
			if (Marker.Id.IsNone() || Marker.WorldLocation.ContainsNaN()
				|| !FMath::IsFinite(Marker.Size) || Marker.Size <= 0.0f) { continue; }
			FNF_MinimapEntry& Entry = Entries.AddDefaulted_GetRef();
			Entry.Marker = Marker;
			Entry.ExpiresAt = 0.0; // The VM owns snapshot marker lifetime.
		}
	}
	InvalidateLayoutAndVolatility();
}

bool UNF_MinimapWidget::UpsertMarker(const FNF_MinimapMarker& Marker, float Lifetime)
{
	if (bSnapshotDriven || Marker.Id.IsNone() || Marker.WorldLocation.ContainsNaN() || !FMath::IsFinite(Marker.Size)
		|| Marker.Size <= 0.0f || !FMath::IsFinite(Lifetime) || Lifetime < 0.0f
		|| (Lifetime > 0.0f && !GetWorld())) { return false; }
	FNF_MinimapEntry* Entry = Entries.FindByPredicate([&](const FNF_MinimapEntry& Existing) { return Existing.Marker.Id == Marker.Id; });
	if (!Entry) { Entry = &Entries.AddDefaulted_GetRef(); }
	Entry->Marker = Marker;
	Entry->ExpiresAt = Lifetime > 0.0f ? GetWorld()->GetTimeSeconds() + static_cast<double>(Lifetime) : 0.0;
	InvalidateLayoutAndVolatility();
	return true;
}

bool UNF_MinimapWidget::RemoveMarker(FName Id)
{
	if (bSnapshotDriven) { return false; }
	const bool bRemoved = Entries.RemoveAll([&](const FNF_MinimapEntry& Entry) { return Entry.Marker.Id == Id; }) > 0;
	if (bRemoved) { InvalidateLayoutAndVolatility(); }
	return bRemoved;
}

void UNF_MinimapWidget::ClearMarkers()
{
	if (bSnapshotDriven) { return; }
	Entries.Reset(); InvalidateLayoutAndVolatility();
}
void UNF_MinimapWidget::ClearMarkersByType(ENF_MinimapMarkerType Type)
{
	if (bSnapshotDriven) { return; }
	Entries.RemoveAll([&](const FNF_MinimapEntry& Entry) { return Entry.Marker.Type == Type; });
	InvalidateLayoutAndVolatility();
}
void UNF_MinimapWidget::SetViewLocation(FVector Location, float ViewYaw)
{
	if (bSnapshotDriven || Location.ContainsNaN() || !FMath::IsFinite(ViewYaw)) { return; }
	Center = Location; CenterYaw = ViewYaw; bHasView = true;
	InvalidateLayoutAndVolatility();
}
void UNF_MinimapWidget::SetVisibleWorldSize(float SizeInCentimeters)
{
	if (!FMath::IsFinite(SizeInCentimeters) || SizeInCentimeters <= 0.0f) { return; }
	VisibleWorldSize = SizeInCentimeters;
	InvalidateLayoutAndVolatility();
}

bool UNF_MinimapWidget::ProjectWorldToMinimap(FVector Location, FVector ViewLocation,
	float WorldSize, FVector2D WidgetSize, FVector2D& Out)
{
	Out = FVector2D::ZeroVector;
	if (Location.ContainsNaN() || ViewLocation.ContainsNaN() || WidgetSize.ContainsNaN()
		|| !FMath::IsFinite(WorldSize) || WorldSize <= 0.0f || WidgetSize.GetMin() <= 0.0) { return false; }
	const double Side = WidgetSize.GetMin();
	const FVector Delta = Location - ViewLocation;
	const FVector2D Normalized(Delta.Y / WorldSize + 0.5, 0.5 - Delta.X / WorldSize);
	Out = (WidgetSize - FVector2D(Side)) * 0.5 + Normalized * Side;
	return Normalized.X >= 0.0 && Normalized.X <= 1.0 && Normalized.Y >= 0.0 && Normalized.Y <= 1.0;
}

bool UNF_MinimapWidget::ProjectWorldToFullMap(FVector Location, FVector2D WorldMin,
	FVector2D WorldMax, FVector2D WidgetSize, FVector2D& Out)
{
	Out = FVector2D::ZeroVector;
	const FVector2D WorldSpan = WorldMax - WorldMin;
	if (Location.ContainsNaN() || WorldMin.ContainsNaN() || WorldMax.ContainsNaN()
		|| WorldSpan.ContainsNaN() || WidgetSize.ContainsNaN() || WorldSpan.GetMin() <= 0.0
		|| WidgetSize.GetMin() <= 0.0) { return false; }
	const double Side = WidgetSize.GetMin();
	const FVector2D UV((Location.Y - WorldMin.Y) / WorldSpan.Y, (WorldMax.X - Location.X) / WorldSpan.X);
	Out = (WidgetSize - FVector2D(Side)) * 0.5 + UV * Side;
	return UV.X >= 0.0 && UV.X <= 1.0 && UV.Y >= 0.0 && UV.Y <= 1.0;
}

void UNF_MinimapWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	// Only legacy manual markers use widget-owned expiry. No game-state collection.
	if (bSnapshotDriven) { return; }
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (Entries.RemoveAll([Now](const FNF_MinimapEntry& Entry) { return Entry.ExpiresAt > 0.0 && Entry.ExpiresAt <= Now; }) > 0)
	{
		InvalidateLayoutAndVolatility();
	}
}

bool UNF_MinimapWidget::ArePlayerStatesTeammates(const APlayerState* Viewer, const APlayerState* Other)
{
	const auto* Local = Cast<ANF_PlayerState>(Viewer);
	const auto* Target = Cast<ANF_PlayerState>(Other);
	return IsValid(Local) && IsValid(Target) && Local->NF_TeamID >= 1 && Local->NF_TeamID == Target->NF_TeamID;
}

FLinearColor UNF_MinimapWidget::GetTeamColor(int32 TeamID, FLinearColor Fallback) const
{
	if (TeamID >= 1 && IsValid(TeamColorDataAsset))
	{
		if (const FLinearColor* Color = TeamColorDataAsset->TeamColorMap.Find(TeamID))
		{
			return *Color;
		}
	}
	return Fallback;
}

FLinearColor UNF_MinimapWidget::GetMarkerColor(ENF_MinimapMarkerType Type) const
{
	switch (Type)
	{
	case ENF_MinimapMarkerType::Teammate: return TeammateColor;
	case ENF_MinimapMarkerType::Monster: return MonsterColor;
	case ENF_MinimapMarkerType::RevealedEnemy: return EnemyColor;
	case ENF_MinimapMarkerType::Boss: return BossColor;
	case ENF_MinimapMarkerType::Ping: return PingColor;
	case ENF_MinimapMarkerType::Objective: return ObjectiveColor;
	case ENF_MinimapMarkerType::Player: return PlayerColor;
	default: return FLinearColor::White;
	}
}



int32 UNF_MinimapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
	const FSlateRect& CullingRect, FSlateWindowElementList& Elements, int32 LayerId,
	const FWidgetStyle& Style, bool bParentEnabled) const
{
	// 지도→대상 아이콘→본인 화살표 순으로 그리고 BP 자식 위젯은 그 위에 겹친다.
	const FVector2D Size = Geometry.GetLocalSize();
	const double FrameSide = Size.GetMin();
	const double DiameterRatio = FrameTexture && FMath::IsFinite(FramedMapDiameterRatio)
		? FMath::Clamp(static_cast<double>(FramedMapDiameterRatio), 0.1, 1.0) : 1.0;
	const double Side = FrameSide * DiameterRatio;
	if (Size.ContainsNaN() || Side <= 0.0
		|| (!bShowFullMap && (!FMath::IsFinite(VisibleWorldSize) || VisibleWorldSize <= 0.0f)))
	{
		return Super::NativePaint(Args, Geometry, CullingRect, Elements, LayerId, Style, bParentEnabled);
	}
	const FVector2D Offset = (Size - FVector2D(Side)) * 0.5;
	const FVector2D MapCenter = Size * 0.5;
	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
	const auto Box = [&](FVector2D Position, FVector2D BoxSize, const FSlateBrush* Brush, FLinearColor Color, int32 Layer)
	{
		if (bCircularMinimap)
		{
			const TArray<FVector2D> Points = NFMinimapGeometry::ClipBoxToCircle(Position, BoxSize, MapCenter, Side * 0.5);
			if (Points.Num() < 3 || !FSlateApplication::IsInitialized()) { return; }
			const auto Resource = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Brush);
			const auto* Proxy = Resource.GetResourceProxy();
			FBox2f UVRegion = Brush->GetUVRegion();
			if (!UVRegion.bIsValid) { UVRegion = FBox2f(FVector2f::ZeroVector, FVector2f(1, 1)); }
			TArray<FSlateVertex> Vertices;
			TArray<SlateIndex> Indices;
			const FColor VertexColor = (Color * Tint).ToFColor(true);
			for (FVector2D Point : Points)
			{
				const FVector2f UV = UVRegion.Min + FVector2f((Point - Position) / BoxSize) * UVRegion.GetSize();
				Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geometry.GetAccumulatedRenderTransform(),
					FVector2f(Point), Proxy ? Proxy->StartUV + UV * Proxy->SizeUV : UV, VertexColor));
			}
			for (int32 Index = 1; Index + 1 < Vertices.Num(); ++Index)
			{
				Indices.Add(0); Indices.Add(static_cast<SlateIndex>(Index)); Indices.Add(static_cast<SlateIndex>(Index + 1));
			}
			FSlateDrawElement::MakeCustomVerts(Elements, Layer, Resource, Vertices, Indices, nullptr, 0, 0);
			return;
		}
		FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(FVector2f(BoxSize), FSlateLayoutTransform(FVector2f(Position))), Brush,
			ESlateDrawEffect::None, Color * Tint);
	};
	const auto FinishPaint = [&]()
	{
		if (FrameTexture)
		{
			FSlateBrush FrameBrush; FrameBrush.DrawAs = ESlateBrushDrawType::Image; FrameBrush.SetResourceObject(FrameTexture);
			FSlateDrawElement::MakeBox(Elements, LayerId + 4,
				Geometry.ToPaintGeometry(FVector2f(FrameSide), FSlateLayoutTransform(FVector2f((Size - FVector2D(FrameSide)) * 0.5))),
				&FrameBrush, ESlateDrawEffect::None, FrameTint * Tint);
		}
		return Super::NativePaint(Args, Geometry, CullingRect, Elements, LayerId + 5, Style, bParentEnabled);
	};
	Box(Offset, FVector2D(Side), White, BackgroundColor, LayerId);
	const FVector2D MapSize = MapWorldMax - MapWorldMin;
	const bool bValidMapBounds = !MapWorldMin.ContainsNaN() && !MapWorldMax.ContainsNaN()
		&& !MapSize.ContainsNaN() && MapSize.GetMin() > 0.0;
	if (bShowFullMap && !bValidMapBounds)
	{
		return FinishPaint();
	}
	if (bHasView && MapTexture && bShowFullMap)
	{
		FSlateBrush Brush; Brush.DrawAs = ESlateBrushDrawType::Image; Brush.SetResourceObject(MapTexture);
		Box(Offset, FVector2D(Side), &Brush, MapTint, LayerId + 1);
	}
	else if (bHasView && MapTexture && bValidMapBounds)
	{
		// 전체 지도 UV: U=+Y, V=-X. 이미지 밖 영역은 배경색으로 남긴다.
		const FVector2D UVCenter((Center.Y - MapWorldMin.Y) / MapSize.Y, (MapWorldMax.X - Center.X) / MapSize.X);
		const FVector2D UVSpan(VisibleWorldSize / MapSize.Y, VisibleWorldSize / MapSize.X);
		const FVector2D RawMin = UVCenter - UVSpan * 0.5;
		const FVector2D RawMax = UVCenter + UVSpan * 0.5;
		const FVector2D UVMin(FMath::Max(0.0, RawMin.X), FMath::Max(0.0, RawMin.Y));
		const FVector2D UVMax(FMath::Min(1.0, RawMax.X), FMath::Min(1.0, RawMax.Y));
		if (UVMax.X > UVMin.X && UVMax.Y > UVMin.Y)
		{
			FSlateBrush Brush; Brush.DrawAs = ESlateBrushDrawType::Image; Brush.SetResourceObject(MapTexture);
			Brush.SetUVRegion(FBox2D(UVMin, UVMax));
			Box(Offset + (UVMin - RawMin) / UVSpan * Side, (UVMax - UVMin) / UVSpan * Side, &Brush, MapTint, LayerId + 1);
		}
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (bHasView)
	{
		const auto Project = [&](FVector Location, FVector2D& Out)
		{
			const bool bInsideSquare = bShowFullMap
				? ProjectWorldToFullMap(Location, MapWorldMin, MapWorldMax, FVector2D(Side), Out)
				: ProjectWorldToMinimap(Location, Center, VisibleWorldSize, FVector2D(Side), Out);
			Out += Offset;
			return bInsideSquare && (!bCircularMinimap || (Out - MapCenter).SizeSquared() <= FMath::Square(Side * 0.5));
		};
		const auto DrawMarker = [&](const FNF_MinimapMarker& Marker)
		{
			FVector2D Position;
			const bool bInside = Project(Marker.WorldLocation, Position);
			if (Position.ContainsNaN()) { return; }
			const double IconSize = FMath::Min(static_cast<double>(Marker.Size), Side);
			UTexture2D* Icon = Marker.Icon.Get();
			if (!Icon && Marker.Type == ENF_MinimapMarkerType::Objective) { Icon = KeyIcon.Get(); }
			if (!Icon && Marker.Type == ENF_MinimapMarkerType::Teammate) { Icon = TeammateIcon.Get(); }
			if (!Icon && Marker.Type == ENF_MinimapMarkerType::Boss) { Icon = BossIcon.Get(); }
			if (!Icon && Marker.Type == ENF_MinimapMarkerType::RevealedEnemy) { Icon = EnemyIcon.Get(); }
			if (!Icon && Marker.Type == ENF_MinimapMarkerType::Ping) { Icon = PingIcon.Get(); }
			FSlateBrush Brush; Brush.DrawAs = ESlateBrushDrawType::Image; Brush.SetResourceObject(Icon);
			FLinearColor Color = GetMarkerColor(Marker.Type);
			if (Marker.Type == ENF_MinimapMarkerType::Teammate
				|| Marker.Type == ENF_MinimapMarkerType::RevealedEnemy
				|| Marker.Type == ENF_MinimapMarkerType::Player)
			{
				Color = GetTeamColor(Marker.TeamID, Color);
			}
			if (!bInside)
			{
				if (!bShowOffscreenArrows || !FMath::IsFinite(OffscreenArrowSize)
					|| OffscreenArrowSize <= 0.f || !FMath::IsFinite(OffscreenArrowPadding)) { return; }
				const double ArrowSize = FMath::Min(static_cast<double>(OffscreenArrowSize), Side * 0.5);
				const float Thickness = FMath::IsFinite(OffscreenArrowLineThickness) ? FMath::Clamp(OffscreenArrowLineThickness, 0.5f, 10.f) : 4.f;
				const float Outline = FMath::IsFinite(OffscreenArrowOutlineThickness) ? FMath::Clamp(OffscreenArrowOutlineThickness, 0.f, 5.f) : 1.5f;
				const double Radius = ArrowSize * 0.5;
				const FVector2D Delta = Position - MapCenter;
				const double LongestAxis = FMath::Max(FMath::Abs(Delta.X), FMath::Abs(Delta.Y));
				if (!FMath::IsFinite(LongestAxis) || LongestAxis <= UE_SMALL_NUMBER) { return; }
				// Intersect the center-to-target ray with an inset square so the entire arrow stays visible.
				const double Padding = FMath::Clamp(static_cast<double>(OffscreenArrowPadding) + Thickness * 0.5 + Outline, 0.0, Side * 0.5 - Radius);
				const double HalfExtent = Side * 0.5 - Radius - Padding;
				const FVector2D ArrowCenter = bCircularMinimap
					? NFMinimapGeometry::InsetCirclePosition(Position, MapCenter, Side * 0.5, Radius + Padding)
					: MapCenter + Delta * (HalfExtent / LongestAxis);
				const FVector2D Direction = Delta.GetSafeNormal();
				const FVector2D Right(-Direction.Y, Direction.X);
				const FVector2D Tip = ArrowCenter + Direction * Radius;
				const FVector2D Tail = ArrowCenter - Direction * Radius;
				const FVector2D Shoulder = ArrowCenter - Direction * Radius * 0.2;
				TArray<FVector2D> Head { Shoulder + Right * Radius * 0.65, Tip, Shoulder - Right * Radius * 0.65 };
				TArray<FVector2D> Stem { Tail, Tip };
				if (Outline > 0.f)
				{
					const FLinearColor BorderColor = FLinearColor(0.f, 0.f, 0.f, Color.A) * Tint;
					FSlateDrawElement::MakeLines(Elements, LayerId + 2, Geometry.ToPaintGeometry(), Head,
						ESlateDrawEffect::None, BorderColor, true, Thickness + Outline * 2.f);
					FSlateDrawElement::MakeLines(Elements, LayerId + 2, Geometry.ToPaintGeometry(), Stem,
						ESlateDrawEffect::None, BorderColor, true, Thickness + Outline * 2.f);
				}
				FSlateDrawElement::MakeLines(Elements, LayerId + 3, Geometry.ToPaintGeometry(), Head,
					ESlateDrawEffect::None, Color * Tint, true, Thickness);
				FSlateDrawElement::MakeLines(Elements, LayerId + 3, Geometry.ToPaintGeometry(), Stem,
					ESlateDrawEffect::None, Color * Tint, true, Thickness);
				return;
			}
			Box(Position - FVector2D(IconSize * 0.5), FVector2D(IconSize), Icon ? &Brush : White, Color, LayerId + 2);
		};
		for (const FNF_MinimapEntry& Entry : Entries)
		{
			if (!bSnapshotDriven && Entry.ExpiresAt > 0.0 && Entry.ExpiresAt <= Now) { continue; }
			DrawMarker(Entry.Marker);
		}
		if (bShowLocalPlayer && FMath::IsFinite(LocalPlayerSize) && LocalPlayerSize > 0.0f)
		{
			const double Radius = FMath::Min(static_cast<double>(LocalPlayerSize), Side) * 0.5;
			const double Radians = FMath::DegreesToRadians(static_cast<double>(CenterYaw));
			const FVector2D Forward(FMath::Sin(Radians), -FMath::Cos(Radians));
			const FVector2D Right(-Forward.Y, Forward.X);
			FVector2D Middle;
			if (!Project(Center, Middle) || Middle.ContainsNaN())
			{
				return FinishPaint();
			}
			if (bCircularMinimap)
			{
				// Include the triangle's back corners and line thickness in the circular boundary.
				const double Inset = Radius * 1.25 + 5.0;
				if ((Middle - MapCenter).Size() > FMath::Max(0.0, Side * 0.5 - Inset))
				{
					Middle = NFMinimapGeometry::InsetCirclePosition(Middle, MapCenter, Side * 0.5, Inset);
				}
			}
			TArray<FVector2D> Points { Middle + Forward * Radius, Middle - Forward * Radius + Right * Radius * 0.7,
				Middle - Forward * Radius - Right * Radius * 0.7, Middle + Forward * Radius };
			const float Thickness = FMath::IsFinite(LocalPlayerLineThickness) ? FMath::Clamp(LocalPlayerLineThickness, 0.5f, 10.f) : 3.f;
			FSlateDrawElement::MakeLines(Elements, LayerId + 3, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, GetTeamColor(LocalTeamID, LocalPlayerColor) * Tint, true, Thickness);
		}
	}
	return FinishPaint();
}
