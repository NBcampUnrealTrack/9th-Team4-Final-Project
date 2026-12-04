#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_AreaIndicatorComponent.generated.h"

class UDecalComponent;
class UMaterialInterface;

/** @Owner: 스킬 담당 (구현: Codex) | 2026-10-12
 * 목적: 위치, 반경, 표면 법선을 받아 원형 범위를 표시하는 재사용 컴포넌트.
 * 수류탄/GA/GE에 의존하지 않으며 피해 판정과 네트워크 전달은 호출 측이 담당한다.
 */
UCLASS(ClassGroup = (NF), meta = (BlueprintSpawnableComponent), BlueprintType)
class PROJECT_NF_API UNF_AreaIndicatorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_AreaIndicatorComponent();

	UFUNCTION(BlueprintCallable, Category = "NF|Area Indicator")
	void ShowArea(FVector Location, float Radius, FVector SurfaceNormal);

	// Direction을 바닥 평면에 투영해 데칼 방향으로 사용한다. 매 프레임 호출하면 조준을 따라 회전한다.
	UFUNCTION(BlueprintCallable, Category = "NF|Area Indicator")
	void ShowAreaFacing(FVector Location, float Radius, FVector SurfaceNormal, FVector Direction);

	UFUNCTION(BlueprintCallable, Category = "NF|Area Indicator")
	void HideArea();

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 원형 마스크를 가진 Deferred Decal 머티리얼. 비워두면 테스트용 원형 디버그 표시.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Area Indicator")
	TObjectPtr<UMaterialInterface> DecalMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Area Indicator", meta = (ClampMin = "1.0"))
	float ProjectionDepth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Area Indicator", meta = (ClampMin = "0.0"))
	float SurfaceOffset = 2.0f;

	// 머티리얼의 가로/세로 축이 조준 축과 다르면 90도로 보정한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Area Indicator", meta = (Units = "deg"))
	float RotationOffsetDegrees = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Area Indicator|Debug")
	FColor AreaColor = FColor(255, 160, 30, 80);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Area Indicator|Debug")
	FColor BorderColor = FColor::Orange;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Area Indicator|Debug", meta = (ClampMin = "12", ClampMax = "128"))
	int32 CircleSegments = 64;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Area Indicator|Debug", meta = (ClampMin = "0.1"))
	float BorderThickness = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Area Indicator|Debug")
	bool bDrawFilledArea = true;

private:
	void UpdateDecal();
	void DrawDebugArea() const;

	UPROPERTY(Transient)
	TObjectPtr<UDecalComponent> AreaDecal;

	FVector AreaLocation = FVector::ZeroVector;
	FVector AreaNormal = FVector::UpVector;
	FVector AreaDirection = FVector::ZeroVector;
	float AreaRadius = 0.0f;
	bool bAreaVisible = false;
};
