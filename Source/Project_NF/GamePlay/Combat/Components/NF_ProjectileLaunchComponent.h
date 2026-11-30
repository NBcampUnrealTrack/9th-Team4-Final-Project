#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "NF_ProjectileLaunchComponent.generated.h"

class UShapeComponent;
class UProjectileMovementComponent;
class USceneComponent;

USTRUCT()
struct FNF_ProjectileFlightRotationState
{
	GENERATED_BODY()
	UPROPERTY()
	bool bActive = false;
	UPROPERTY()
	double StartServerTime = 0.0;
};

// @Owner: 스킬 담당 (구현: Codex) | 2026-10-14
// 목적: 조합 투사체의 발사 계산/충돌 루트/서버 이동을 관리한다. 피해/폭발은 담당하지 않는다.
UCLASS(ClassGroup = (NF), BlueprintType, meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_ProjectileLaunchComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UNF_ProjectileLaunchComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	bool HasValidSettings() const;
	// UShapeComponent 공통 지원. 비구형은 외접 구로 발사/프리뷰를 검사하고 실제 이동은 원래 형상을 사용한다.
	static float GetCollisionRadius(const UShapeComponent* Shape, bool bTemplate = false);
	bool ConfigureComponents();
	bool CalculateLaunch(AActor* Avatar, FVector AimDirection, float CollisionRadius, float MaxSpeed,
		FVector& Location, FVector& Velocity) const;
	bool PrepareLaunch(AActor* Avatar, FVector AimDirection);
	bool Launch(AActor* Avatar);
	void StopProjectile();
	// 점착 시 비행 중 회전을 정지하고 메시의 기본 상대 회전을 복원한다.
	void StopFlightRotation();
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch", meta = (ClampMin = "1.0", Units = "cm/s"))
	float ThrowSpeed = 1200.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch", meta = (ClampMin = "-80.0", ClampMax = "80.0"))
	float ThrowAngleOffset = 15.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch", meta = (ClampMin = "1.0", Units = "cm"))
	float AimDistance = 10000.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch")
	FVector SpawnOffset = FVector(60.0f, 0.0f, -20.0f);
	// 궤적은 유지하고 발사 방향 기준의 액터 자세만 보정한다.
	// 켜면 속도 방향 자동 회전을 꺼 발사 자세가 덮어써지지 않게 한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch|Rotation")
	bool bUseLaunchRotationOffset = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch|Rotation", meta = (EditCondition = "bUseLaunchRotationOffset"))
	FRotator LaunchRotationOffset = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch|Flight Rotation")
	bool bRotateDuringFlight = false;
	// 비워두면 첫 StaticMesh 컴포넌트를 사용한다. 충돌 루트는 회전시키지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch|Flight Rotation", meta = (EditCondition = "bRotateDuringFlight"))
	FName FlightRotationMeshName = NAME_None;
	// 로컬 축 기준 초당 회전 각도. X=Roll, Y=Pitch, Z=Yaw.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch|Flight Rotation", meta = (EditCondition = "bRotateDuringFlight", Units = "deg/s"))
	FVector FlightRotationRate = FVector(360.f, 0.f, 0.f);
	// 기본적으로 월드/캐릭터를 Block하고 시전자만 이동 충돌에서 제외한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch")
	bool bConfigureCollision = true;
	// 첫 바운스 후 ProjectileMovement를 끄고 충돌 루트에 물리를 켠다. 시한 폭발(Fuse), 비점착용.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch|Impact Physics", meta = (DisplayName = "Simulate Physics After Impact"))
	bool bSimulatePhysicsAfterImpact = false;
	// 전환 순간 충돌체의 로컬 XYZ 축으로 줄 회전 속도. 0이면 추가 회전 없음.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Projectile Launch|Impact Physics", meta = (EditCondition = "bSimulatePhysicsAfterImpact", Units = "deg/s"))
	FVector ImpactAngularVelocity = FVector(0.f, 180.f, 0.f);
private:
	friend class FNF_ProjectileImpactPhysicsTest;
	UFUNCTION()
	void HandleProjectileBounce(const FHitResult& Hit, const FVector& ImpactVelocity);
	void QueueImpactPhysics(const FHitResult& Hit, FVector Velocity);
	void StartImpactPhysics();
	UFUNCTION()
	void OnRep_ImpactPhysics();
	UPROPERTY(ReplicatedUsing = OnRep_ImpactPhysics)
	bool bImpactPhysicsActive = false;
	bool bImpactPhysicsPending = false;
	FVector ImpactLinearVelocity = FVector::ZeroVector;
	FTimerHandle ImpactPhysicsTimer;
	void LogProjectileTransforms(const TCHAR* Stage) const;
	UFUNCTION()
	void HandleProjectileStopped(const FHitResult& Hit);
	friend class FNF_DetonationStickyTest;
	UFUNCTION()
	void OnRep_FlightRotation();
	void StartFlightRotation();
	bool ResolveFlightRotationMesh();
	double GetFlightRotationTime() const;
	UPROPERTY(ReplicatedUsing = OnRep_FlightRotation)
	FNF_ProjectileFlightRotationState FlightRotationState;
	TWeakObjectPtr<USceneComponent> FlightRotationMesh;
	FQuat InitialMeshRotation = FQuat::Identity;
	TWeakObjectPtr<UShapeComponent> Collision;
	TWeakObjectPtr<UProjectileMovementComponent> Movement;
	FVector InitialVelocity = FVector::ZeroVector;
	bool bPrepared = false;
};
