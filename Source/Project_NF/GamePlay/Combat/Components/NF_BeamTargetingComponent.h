#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_BeamTargetingComponent.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UStaticMeshComponent;
class UNiagaraSystem;
class UNiagaraComponent;
class UDecalComponent;
struct FHitResult;
class UPrimitiveComponent;
struct FGameplayEffectSpec;

// @Owner: 스킬 담당 (구현: Codex) | 2026-10-14
// 목적: 서버 조준으로 빔의 시작/끝을 계산하고 복제된 결과를 클라이언트에서 표시한다.
UCLASS(ClassGroup = (NF), BlueprintType, meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_BeamTargetingComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UNF_BeamTargetingComponent();
	bool CalculateBeam(AActor* Avatar, FVector& Start, FVector& End, FHitResult* OutHit = nullptr) const;
	// 클라이언트는 조준선만 전달한다. 충돌 대상/끝점은 서버가 직접 계산한다.
	bool ValidateAimView(AActor* Avatar, FVector ViewLocation, FVector ViewDirection) const;
	bool CalculateBeamFromView(AActor* Avatar, FVector ViewLocation, FVector ViewDirection,
		FVector& Start, FVector& End, FHitResult* OutHit = nullptr) const;
	void ShowBeam(FVector Start, FVector End);
	// 복제된 적중 정보로 데칼과 적중 파티클을 표시한다.
	void UpdateImpactDecal(bool bSurfaceHit, FVector Location, FVector Normal, UPrimitiveComponent* HitComponent, FName BoneName, FVector BeamDirection);
	void HideBeam();
	float GetHalfWidth() const { return HalfWidth; }
	bool IsHitFeedbackEnabled() const { return bEnableHitFeedback; }
	float GetHitFeedbackInterval() const { return HitFeedbackInterval; }
	bool HasValidSettings() const { return FMath::IsFinite(Range) && Range > 0.0f && FMath::IsFinite(HalfWidth) && HalfWidth > 0.0f && !ViewOffset.ContainsNaN(); }
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	// 실제 적 플레이어 피해에 기존 총기 히트마커/명중 사운드를 재사용한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Hit Feedback")
	bool bEnableHitFeedback = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Hit Feedback", meta = (ClampMin = "0.05", Units = "s"))
	float HitFeedbackInterval = 0.15f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam", meta = (ClampMin = "1.0"))
	float Range = 2000.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam", meta = (ClampMin = "0.1"))
	float HalfWidth = 20.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam")
	FVector ViewOffset = FVector::ZeroVector;
	// 서버 눈 위치와 클라이언트 카메라 사이에 허용할 최대 거리.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Aim", meta = (ClampMin = "1.0", Units = "cm"))
	float MaxAimViewOffset = 1000.f;
	// 서버 ControlRotation의 갱신 지연과 카메라 연출에 허용할 각도 오차.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Aim", meta = (ClampMin = "1.0", ClampMax = "89.0", Units = "deg"))
	float MaxAimAngleDifference = 60.f;
	// 관통 빔은 벽만 Block하는 채널을 지정한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;
	// 지정하면 메시 대신 Niagara를 표시한다. 시작/끝은 월드 좌표 Position 파라미터다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual")
	TObjectPtr<UNiagaraSystem> VisualNiagara;
	// 발사 방향에 대한 Niagara 로컬 회전 보정(도). X=Roll, Y=Pitch, Z=Yaw.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual", meta = (Units = "deg"))
	FVector VisualRotationOffset = FVector::ZeroVector;
	// 메시 Z 전체 길이 * 초기 Z 스케일(cm). SM_Cylinder 약 33cm, 초기 Z=10이면 약 330cm.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual", meta = (ClampMin = "0.01", Units = "cm"))
	float NiagaraReferenceLength = 330.0f;
	// 메시 원점이 중앙이고 파티클 위치 보정이 없는 에셋에서만 켠다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual")
	bool bNiagaraOriginAtCenter = false;
	// Particle Update의 Scale Mesh Size.Scale Factor에 연결한다. 로컬 Z가 길이 축이다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual")
	FName BeamScaleParameter = TEXT("User.BeamScale");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual")
	FName BeamLengthParameter = TEXT("User.BeamLength");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual")
	FName BeamStartParameter = TEXT("User.BeamStart");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual")
	FName BeamEndParameter = TEXT("User.BeamEnd");
	// Niagara에서 사용하는 전체 폭(cm). 공격 판정의 HalfWidth * 2를 전달한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual")
	FName BeamWidthParameter = TEXT("User.BeamWidth");
	// 100cm 크기, 로컬 X축 방향의 메시를 기준으로 늘린다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual")
	TObjectPtr<UStaticMesh> VisualMesh;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Visual")
	TObjectPtr<UMaterialInterface> VisualMaterial;
	// 표면 적중 시 로컬 +Z가 표면 바깥쪽을 향하도록 일회 생성한다. None이면 생략한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Niagara")
	TObjectPtr<UNiagaraSystem> ImpactNiagara;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Niagara", meta = (ClampMin = "0.01"))
	FVector ImpactNiagaraScale = FVector::OneVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Niagara", meta = (Units = "deg"))
	FRotator ImpactNiagaraRotationOffset = FRotator::ZeroRotator;
	// 데칼의 경로 보간/생성 간격과 독립적으로 파티클 생성 빈도를 제한한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Niagara", meta = (ClampMin = "0.01", Units = "s"))
	float ImpactNiagaraInterval = 0.1f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Niagara", meta = (ClampMin = "0.0", Units = "cm"))
	float ImpactNiagaraSurfaceOffset = 1.f;

	// 공용 Deferred Decal 머티리얼. 대상의 기존 머티리얼/CPU Access 설정을 변경하지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal")
	TObjectPtr<UMaterialInterface> ImpactDecalMaterial;
	// 단일 머티리얼 내부 이미지 선택 수. N개이면 0~N-1 중 무작위 인덱스를 전달한다.
	// 머티리얼의 실제 선택 분기 수와 맞춰야 한다. 1이면 기존 머티리얼을 그대로 사용한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "1"))
	int32 ImpactDecalVariantCount = 1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal")
	FName ImpactDecalVariantParameter = TEXT("VariantIndex");
	// 표면 위 회전 범위(도). X=최소, Y=최대. 같은 값으로 지정하면 고정 회전.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (Units = "deg"))
	FVector2D ImpactDecalRotationRange = FVector2D(0.0f, 360.0f);
	// 표면 크기 Y/Z에 동일한 랜덤 배율을 적용한다. X 투영 깊이는 유지한다.
	// X=최소, Y=최대. (1, 1)이면 기존 크기를 그대로 사용한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "0.01"))
	FVector2D ImpactDecalScaleRange = FVector2D(0.7f, 1.3f);
	// X=투영 깊이, Y/Z=표면 위 반크기(cm). 경로 길이 자동 모드에서는 길이 축을 코드가 결정한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "0.1", Units = "cm"))
	FVector ImpactDecalSize = FVector(2.0f, 1.5f, 3.0f);
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal")
	bool bAlignDecalsToPath = true;
	// 경로의 짧은 구간 중앙에 배치하고 실제 이동 거리에 맞춰 길이를 조절한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal")
	bool bFitDecalLengthToPath = true;
	// 기본은 기존 경로 정렬과 같은 Z축. 머티리얼의 선 방향이 반대 축이면 켠다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal")
	bool bDecalLengthAlongY = false;
	// 텍스처 전체 길이 중 실제 흰 선의 비율. 양끝 여백이 각각 10%이면 0.8.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float DecalTextureLengthFraction = 0.8f;
	// 구간 연결부의 작은 틈을 가리는 길이 중첩 비율.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "0.0", ClampMax = "0.1"))
	float DecalSegmentOverlap = 0.05f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "0.0", Units = "deg"))
	float PathRotationJitter = 0.0f;
	// 큰 이동/표면 전환 시 중간을 잇지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "1.0", Units = "cm"))
	float MaxDecalConnectDistance = 50.0f;
	// 캐릭터의 캡슐에 맞으면 이 표시 메시를 추가 검사해 본에 부착한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal")
	FName CharacterDecalMeshName = TEXT("VisualMesh");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "0.1", Units = "s"))
	float ImpactDecalLifetime = 10.0f;
	// 0이면 즉시 표시. 머티리얼의 Decal Lifetime Opacity로 반영된다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "0.0", Units = "s"))
	float ImpactDecalFadeInDuration = 0.1f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "0.0", Units = "s"))
	float ImpactDecalFadeDuration = 2.0f;
	// 고정 크기 데칼 모드의 생성 간격. 경로 길이 자동 모드는 전달된 위치를 매번 처리한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "0.01", Units = "s"))
	float ImpactDecalInterval = 0.033f;
	// 경로 길이 자동 모드의 최대 구간 길이(2cm 이하). 작을수록 데칼 수와 표면 검사 비용이 증가한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "0.1", Units = "cm"))
	float ImpactDecalSpacing = 2.0f;
	// 실행 액터 하나가 남길 수 있는 살아 있는 데칼 수. 초과 시 가장 오래된 것부터 제거한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Beam|Impact Decal", meta = (ClampMin = "1"))
	int32 MaxImpactDecals = 128;
private:
	friend class FNF_BeamHitFeedbackTest;
	void SpawnImpactNiagara(FVector Location, FVector Normal);
	double LastImpactNiagaraTime = -1.;
	void HandleDamageResolved(AActor* Source, AActor* Target, float HealthDamage, float ShieldDamage, const FGameplayEffectSpec& Spec);
	FDelegateHandle DamageResolvedHandle;
	double NextHitFeedbackTime = 0.;

	TWeakObjectPtr<UPrimitiveComponent> LastDecalComponent;
	FName LastDecalBone;
	TArray<TWeakObjectPtr<UDecalComponent>> ImpactDecals;
	FVector LastDecalLocation = FVector::ZeroVector;
	FVector LastDecalNormal = FVector::ZeroVector;
	FVector LastDecalLocalPosition = FVector::ZeroVector;
	double LastDecalTime = -1.0;
	bool bWasHittingSurface = false;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> BeamNiagara;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> BeamMesh;
};
