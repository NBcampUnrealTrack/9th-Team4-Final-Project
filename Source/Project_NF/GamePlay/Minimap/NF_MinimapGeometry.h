#pragma once

#include "CoreMinimal.h"

namespace NFMinimapGeometry
{
	// Convex intersection retains texture UVs by deriving them from the original rectangle.
	inline TArray<FVector2D> ClipBoxToCircle(FVector2D Position, FVector2D Size, FVector2D Center, double Radius)
	{
		TArray<FVector2D> Points;
		if (Position.ContainsNaN() || Size.ContainsNaN() || Center.ContainsNaN()
			|| !FMath::IsFinite(Radius) || Radius <= 0 || Size.GetMin() <= 0) { return Points; }
		const FVector2D Max = Position + Size;
		const FVector2D Closest(FMath::Clamp(Center.X, Position.X, Max.X), FMath::Clamp(Center.Y, Position.Y, Max.Y));
		if ((Closest - Center).SizeSquared() > Radius * Radius) { return Points; }
		Points = {Position, FVector2D(Max.X, Position.Y), Max, FVector2D(Position.X, Max.Y)};
		if (Points.ContainsByPredicate([&](FVector2D P) { return (P - Center).SizeSquared() > Radius * Radius; }))
		{
			Points.Reset(96);
			for (int32 Index = 0; Index < 96; ++Index)
			{
				const double Angle = Index * (2.0 * UE_DOUBLE_PI / 96.0);
				Points.Add(Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
			}
			for (int32 Plane = 0; Plane < 4 && !Points.IsEmpty(); ++Plane)
			{
				const auto Distance = [&](FVector2D P)
				{
					switch (Plane)
					{
					case 0: return P.X - Position.X;
					case 1: return Max.X - P.X;
					case 2: return P.Y - Position.Y;
					default: return Max.Y - P.Y;
					}
				};
				TArray<FVector2D> Clipped;
				FVector2D Previous = Points.Last();
				double PreviousDistance = Distance(Previous);
				for (FVector2D Current : Points)
				{
					const double CurrentDistance = Distance(Current);
					if ((PreviousDistance >= 0) != (CurrentDistance >= 0))
					{
						Clipped.Add(FMath::Lerp(Previous, Current, PreviousDistance / (PreviousDistance - CurrentDistance)));
					}
					if (CurrentDistance >= 0) { Clipped.Add(Current); }
					Previous = Current; PreviousDistance = CurrentDistance;
				}
				Points = MoveTemp(Clipped);
			}
		}
		return Points;
	}

	inline FVector2D InsetCirclePosition(FVector2D Position, FVector2D Center, double Radius, double Inset)
	{
		const FVector2D Delta = Position - Center;
		return Center + Delta.GetSafeNormal() * FMath::Max(0.0, Radius - Inset);
	}
}
