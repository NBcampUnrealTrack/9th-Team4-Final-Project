#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketTypes.h"
#include "NF_TrinketPreviewStage.generated.h"

class UCameraComponent;
class UMeshComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UNF_TrinketDataAsset;
class UNF_WeaponDataAsset;

/**
 * 로비 커스터마이징 화면에서 총과 악세사리를 보여 주는 무대. 커스터마이징 위젯이 런타임에 스폰한다.
 * 총의 오른쪽 옆면(+Y)을 정면에서 비추고, 악세사리가 흔들리도록 총을 천천히 좌우로 흔든다.
 */
UCLASS(NotPlaceable)
class PROJECT_NF_API ANF_TrinketPreviewStage : public AActor
{
	GENERATED_BODY()

public:
	ANF_TrinketPreviewStage();

	virtual void Tick(float DeltaSeconds) override;

	/** 총 메시를 바꾸고 화면에 꽉 차도록 카메라 거리를 맞춘다. 기존 악세사리는 제거된다. */
	void ShowWeapon(const UNF_WeaponDataAsset* WeaponData);

	/** 현재 총에 악세사리를 붙인다. nullptr이면 제거한다. */
	void ShowTrinket(const UNF_TrinketDataAsset* Trinket, const FNF_TrinketMount& Mount);

	/** 커스터마이징 위젯이 스폰 위치로 쓰는 기본 위치(로비 캐릭터 기준). */
	static FVector GetDefaultSpawnOffset() { return FVector(0.0f, -3000.0f, 300.0f); }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "NF|Trinket")
	TObjectPtr<USceneComponent> Pivot;

	UPROPERTY(VisibleAnywhere, Category = "NF|Trinket")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;

	UPROPERTY(VisibleAnywhere, Category = "NF|Trinket")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, Category = "NF|Trinket")
	TObjectPtr<UPointLightComponent> FillLight;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket", meta = (ClampMin = "5.0", ClampMax = "170.0"))
	float FieldOfView = 30.0f;

	/** 총 경계 구가 화면에 차지하는 여유 배율. 클수록 멀리서 비춘다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket", meta = (ClampMin = "1.0"))
	float FramingMargin = 1.25f;

	/** 좌우로 흔드는 최대 각도와 한 번 왕복하는 시간. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket", meta = (ClampMin = "0.0"))
	float SwayDegrees = 8.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Trinket", meta = (ClampMin = "0.1"))
	float SwayPeriod = 4.0f;

private:
	TWeakObjectPtr<UMeshComponent> TrinketMesh;
	float SwayTime = 0.0f;
};
