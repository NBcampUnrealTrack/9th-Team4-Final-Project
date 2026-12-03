#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillVisualSettings.h"
#include "NF_SkillVisualActor.generated.h"

class USkeletalMeshComponent;
class UMaterialInterface;

// 연출 전용 BP 부모. 서버는 생성/종료 상태만 복제하고 VFX는 각 클라이언트에서 재생한다.
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_SkillVisualActor : public AActor
{
	GENERATED_BODY()
public:
	ANF_SkillVisualActor();
	// Deferred Spawn 후 FinishSpawning 전에 서버에서 호출한다.
	bool InitializeVisual(AActor* Avatar, const FNF_SkillVisualSettings& InSettings, bool bInstant,
		bool bCharge = false, ANF_SkillVisualActor* PreviousVisual = nullptr);
	// 후속 연출이 로컬에서 시작할 때까지 차징 머티리얼을 유지한다.
	void StopVisualAfter(ANF_SkillVisualActor* NextVisual);
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Skill Visual")
	void StopVisual();
	// 플레이어의 표시 메시(VisualMesh)를 우선 반환한다. 애니메이션 구동용 Mesh와 구분한다.
	UFUNCTION(BlueprintPure, Category = "NF|Skill Visual")
	USkeletalMeshComponent* GetSourceVisualMesh() const;
	UFUNCTION(BlueprintPure, Category = "NF|Skill Visual")
	float GetVisualDuration() const { return Settings.InstantDuration; }
	UFUNCTION(BlueprintPure, Category = "NF|Skill Visual")
	bool IsChargeVisual() const { return bChargeVisual; }
	// Timeline에서 호출한다. 현재 메시 바운드로 높이 기준도 갱신하므로 순간이동 후에도 맞는다.
	UFUNCTION(BlueprintCallable, Category = "NF|Skill Visual|Material")
	void SetSourceRevealProgress(float Progress);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UFUNCTION(BlueprintImplementableEvent, BlueprintCosmetic, Category = "NF|Skill Visual")
	void VisualStarted();
	// 자식 액터/커스텀 연출이 있다면 이 이벤트에서 생성 중단 처리를 연결한다.
	UFUNCTION(BlueprintImplementableEvent, BlueprintCosmetic, Category = "NF|Skill Visual")
	void VisualStopped();
	// 지정하면 연출 시작 전에 표시 메시의 모든 슬롯에 적용하고 종료 시 원래 머티리얼로 복구한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill Visual|Material")
	TObjectPtr<UMaterialInterface> SourceVisualMaterialOverride;
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_VisualReady, Category = "NF|Skill Visual")
	TObjectPtr<AActor> SourceAvatar;
private:
	friend class FNF_SkillVisualActorTest;
	UFUNCTION()
	void OnRep_VisualReady();
	void TryStartLocalVisual();
	void RestoreSourceMaterials();
	void TryFinishTransition();
	UPROPERTY(ReplicatedUsing = OnRep_VisualReady)
	TObjectPtr<ANF_SkillVisualActor> PrecedingVisual;
	UPROPERTY(ReplicatedUsing = OnRep_VisualReady)
	bool bHasPrecedingVisual = false;
	UPROPERTY(Replicated)
	bool bChargeVisual = false;
	UPROPERTY(ReplicatedUsing = OnRep_Stopped)
	TObjectPtr<ANF_SkillVisualActor> FollowingVisual;
	UPROPERTY(ReplicatedUsing = OnRep_Stopped)
	bool bWaitForFollowingVisual = false;
	FTimerHandle TransitionTimer;
	double TransitionDeadline = 0.;
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> MaterialMesh;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> OriginalMaterials;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> AppliedMaterials;
	bool bLocalStarted = false;
	FTimerHandle VisualReadyTimer;
	UFUNCTION()
	void OnRep_Stopped();
	UFUNCTION()
	void HandleSourceDestroyed(AActor* DestroyedActor);
	void StopLocalVisual();
	UPROPERTY(ReplicatedUsing = OnRep_VisualReady)
	FNF_SkillVisualSettings Settings;
	UPROPERTY(ReplicatedUsing = OnRep_Stopped)
	bool bStopped = false;
	bool bLocalStopped = false;
	bool bInstantVisual = false;
	FTimerHandle InstantTimer;
};
