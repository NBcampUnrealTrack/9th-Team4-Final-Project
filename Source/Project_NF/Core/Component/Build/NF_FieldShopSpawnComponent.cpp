#include "Core/Component/Build/NF_FieldShopSpawnComponent.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/PrimitiveComponent.h"
#include "Core/Data/DataAsset/NF_GameModeDataAsset.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GamePlay/BuildSystem/BuildShop/NF_BuildShopZone.h"
#include "Kismet/GameplayStatics.h"

bool UNF_FieldShopSpawnComponent::TryFindFieldShopSpawnLocation(const AActor& Point, FVector& OutLocation) const
{
	constexpr int32 MaxMoves = 4;
	constexpr float SeparationMargin = 0.5f;
	// 바닥 중앙 피벗, 본체 100 x 100 x 200cm. 바닥 접촉을 제외하도록 하단을 1cm 띄운다.
	const FCollisionShape Box = FCollisionShape::MakeBox(FVector(50.0, 50.0, 99.5));
	const FQuat Rotation = Point.GetActorQuat();
	const FVector CenterOffset = Rotation.RotateVector(FVector(0.0, 0.0, 100.5));
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FieldShopPlacement), false, &Point);
	Params.bIgnoreTouches = true;

	FVector Location = Point.GetActorLocation();
	TArray<FOverlapResult> Overlaps;
	for (int32 Moves = 0; Moves <= MaxMoves; ++Moves)
	{
		const FVector Center = Location + CenterOffset;
		Overlaps.Reset();
		if (!GetWorld()->OverlapMultiByChannel(Overlaps, Center, Rotation, ECC_Visibility, Box, Params))
		{
			OutLocation = Location;
			return true;
		}
		if (Moves == MaxMoves) break;

		FVector Adjustment = FVector::ZeroVector;
		float DeepestPenetration = 0.0f;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			UPrimitiveComponent* Obstacle = Overlap.GetComponent();
			FMTDResult MTD;
			if (!IsValid(Obstacle) || !Obstacle->ComputePenetration(MTD, Box, Center, Rotation)
				|| MTD.Distance <= DeepestPenetration) continue;

			const FVector HorizontalNormal(MTD.Direction.X, MTD.Direction.Y, 0.0);
			const double HorizontalSizeSquared = HorizontalNormal.SizeSquared();
			if (HorizontalSizeSquared < KINDA_SMALL_NUMBER) continue;

			// Z를 고정한 채 법선 방향으로 필요한 분리 거리를 확보한다.
			Adjustment = HorizontalNormal * ((MTD.Distance + SeparationMargin) / HorizontalSizeSquared);
			DeepestPenetration = MTD.Distance;
		}

		if (Adjustment.IsNearlyZero()) break;

		Location += Adjustment;
	}
	return false;
}

bool UNF_FieldShopSpawnComponent::TrySpawnFieldShops(const UNF_GameModeDataAsset* Settings, FString& OutError)
{
    if (!IsValid(Settings))
    {
        OutError = TEXT("필드상점 설정을 읽을 GameMode DA가 없습니다.");
        return false;
    }

    const int32 MinCount = Settings->MinFieldShopCount;
    const int32 MaxCount = Settings->MaxFieldShopCount;

    if (MinCount < 0 || MaxCount < MinCount)
    {
        OutError = FString::Printf(TEXT("필드상점 생성 수량 설정 오류. 최소=%d 최대=%d"),MinCount, MaxCount);
        return false;
    }

    if (MaxCount == 0) {return true;}

    if (!Settings->FieldShopClass || !Settings->FieldShopSpawnPointClass)
    {
        OutError = TEXT("GameMode DA에 필드상점 클래스와 후보 포인트 클래스를 지정하세요.");
        return false;
    }

    TArray<AActor*> Candidates;
    UGameplayStatics::GetAllActorsOfClass(this, Settings->FieldShopSpawnPointClass, Candidates);

    if (Candidates.Num() < MaxCount)
    {
        OutError = FString::Printf(TEXT("필드상점 후보가 부족합니다. 맵의 후보=%d 설정된 최대 수량=%d"),Candidates.Num(), MaxCount);
        return false;
    }

    const int32 SpawnCount = FMath::RandRange(MinCount, MaxCount);

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride =ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    TArray<ANF_BuildShopZone*> NewShops;
    while (NewShops.Num() < SpawnCount && !Candidates.IsEmpty())
    {
        const int32 SelectedIndex = FMath::RandRange(0, Candidates.Num() - 1);
        AActor* Point = Candidates[SelectedIndex];
        Candidates.RemoveAtSwap(SelectedIndex);

        FVector SpawnLocation;
        if (!IsValid(Point) || !TryFindFieldShopSpawnLocation(*Point, SpawnLocation))
        {
            UE_LOG(LogTemp, Display, TEXT("[FieldShop] 배치 불가. Point=%s"), *GetNameSafe(Point));
            continue;
        }

        ANF_BuildShopZone* Shop = GetWorld()->SpawnActor<ANF_BuildShopZone>(
            Settings->FieldShopClass, SpawnLocation, Point->GetActorRotation(), SpawnParams);

        if (!IsValid(Shop))
        {
            UE_LOG(LogTemp, Warning, TEXT("[FieldShop] 생성 실패. Point=%s"), *GetNameSafe(Point));
            continue;
        }

        NewShops.Add(Shop);

        UE_LOG(LogTemp, Display,
            TEXT("[FieldShop] 생성 %d/%d Point=%s Shop=%s 보정거리=%.1fcm"),
            NewShops.Num(), SpawnCount, *GetNameSafe(Point), *GetNameSafe(Shop),
            FVector::Dist(Point->GetActorLocation(), SpawnLocation));
    }

    if (NewShops.Num() < SpawnCount)
    {
        OutError = FString::Printf(TEXT("필드상점 후보 소진. 목표=%d 생성 성공=%d"), SpawnCount, NewShops.Num());
        for (ANF_BuildShopZone* Shop : NewShops)
        {
            if (IsValid(Shop)) {Shop->Destroy();}
        }
        return false;
    }

    for (ANF_BuildShopZone* Shop : NewShops)
    {
        SpawnedFieldShops.Add(Shop);
    }
    return true;
}

void UNF_FieldShopSpawnComponent::DestroyFieldShops()
{
	for (ANF_BuildShopZone* Shop : SpawnedFieldShops)
	{
		if (IsValid(Shop))
		{
			Shop->Destroy();
		}
	}
	SpawnedFieldShops.Reset();
}
