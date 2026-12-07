#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "NF_DetonationComponent.generated.h"

class UPrimitiveComponent;
class UParticleSystem;
class UNF_AbilitySystemComponent;
UENUM(BlueprintType)
enum class ENF_DetonationMode : uint8 { Fuse, Impact, FuseOrImpact };
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNF_Detonated);

// @Owner: 스킬 담당 (구현: Codex) | 2026-10-14
// 목적: 서버의 시간/충돌 조건을 단일 폭발 요청으로 바꾼다. 피해 적용은 공통 실행 액터가 담당한다.
UCLASS(ClassGroup = (NF), BlueprintType, meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_DetonationComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UNF_DetonationComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	bool HasValidSettings() const;
	float GetPreviewTime() const;
	// 첫 충돌 뒤 굴러가는 물리 투사체는 시한 폭발이며 점착하지 않아야 한다.
	bool AllowsPhysicsAfterImpact() const { return Mode == ENF_DetonationMode::Fuse && !bStickOnImpact; }
	// Ground travel reports obstacles explicitly; ordinary floor contacts must not detonate it.
	bool Arm(UPrimitiveComponent* Collision, bool bListenForCollision = true);
	void Disarm();
	bool CanDetonateOnRepress() const { return bDetonateOnRepress && bArmed && !bDetonated; }
	void PlayCosmetic(FVector Location, float Radius);
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Detonation")
	void Detonate();
	UPROPERTY(BlueprintAssignable, Category = "NF|Detonation")
	FNF_Detonated OnDetonated;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation")
	ENF_DetonationMode Mode = ENF_DetonationMode::Fuse;
	// 같은 스킬 버튼을 다시 누르면 서버에서 즉시 폭발. 입력이 없으면 기존 타이머를 유지한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation")
	bool bDetonateOnRepress = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation", meta = (ClampMin = "0.01", Units = "s"))
	float FuseTime = 3.0f;
	// 충돌하지 않는 Impact 투사체도 무한히 남지 않게 시간 만료 시 폭발한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation", meta = (ClampMin = "0.01", Units = "s"))
	float MaxLifetime = 10.0f;
	// Fuse 모드 전용. 첫 유효 충돌에서 이동을 멈추고 맞은 컴포넌트에 부착한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation|Sticky", meta = (EditCondition = "Mode == ENF_DetonationMode::Fuse"))
	bool bStickOnImpact = false;
	// 켜면 부착 시점부터 FuseTime을 다시 센다. 끄면 발사 시 시작한 타이머를 유지한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation|Sticky", meta = (EditCondition = "bStickOnImpact && Mode == ENF_DetonationMode::Fuse"))
	bool bRestartFuseOnStick = true;
	// 로컬 +X가 표면 안쪽을 향한다. 기존 BP 동작을 유지하기 위해 기본 비활성.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation|Sticky", meta = (EditCondition = "bStickOnImpact && Mode == ENF_DetonationMode::Fuse"))
	bool bAlignToSurfaceOnStick = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation|Sticky", meta = (EditCondition = "bStickOnImpact && bAlignToSurfaceOnStick && Mode == ENF_DetonationMode::Fuse"))
	FRotator StickRotationOffset = FRotator::ZeroRotator;
	// 점착 후 최종 액터 회전 기준 로컬 XYZ 이동량(cm). 스케일은 적용하지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation|Sticky", meta = (EditCondition = "bStickOnImpact && Mode == ENF_DetonationMode::Fuse", Units = "cm"))
	FVector StickPositionOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation|Visual")
	TObjectPtr<UParticleSystem> ExplosionEffect;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Detonation|Visual")
	bool bDrawDebugRadius = true;
private:
	friend class UNF_AbilitySystemComponent;
	friend class FNF_RemoteDetonationTest;
	TWeakObjectPtr<UNF_AbilitySystemComponent> RemoteDetonationASC;
	friend class FNF_DetonationStickyTest;
	bool TryStick(UPrimitiveComponent* OtherComponent, const FHitResult& Hit);
	UFUNCTION()
	void OnRep_StuckWorldScale();
	// 큰 부모의 역스케일을 복제하지 않고, 점착 직전 월드 크기를 직접 보존한다.
	UPROPERTY(ReplicatedUsing = OnRep_StuckWorldScale)
	FVector StuckWorldScale = FVector::ZeroVector;
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		FVector NormalImpulse, const FHitResult& Hit);
	TWeakObjectPtr<UPrimitiveComponent> BoundCollision;
	FTimerHandle DetonationTimer;
	bool bArmed = false;
	bool bDetonated = false;
	bool bStuck = false;
};
