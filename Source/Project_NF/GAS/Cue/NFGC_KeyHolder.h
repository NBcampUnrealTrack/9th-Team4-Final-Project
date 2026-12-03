#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Actor.h"
#include "NFGC_KeyHolder.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;
class UMaterialInterface;
class USkeletalMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class ANF_Player;
class ANF_WeaponBase;
class UNF_WeaponComponent;

UCLASS(Blueprintable)
class PROJECT_NF_API ANFGC_KeyHolder : public AGameplayCueNotify_Actor
{
	GENERATED_BODY()

public:
	ANFGC_KeyHolder();
	
	virtual bool OnActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;
	virtual bool WhileActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;
	virtual bool OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;
	virtual bool Recycle() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	
protected:
	UPROPERTY(EditDefaultsOnly, Category = "KeyHolder|VFX")
	TObjectPtr<UNiagaraSystem> KeyHolderVFX;
	
	UPROPERTY(EditDefaultsOnly, Category = "KeyHolder|VFX")
	FName AttachSocketName = NAME_None;
	
	UPROPERTY(EditDefaultsOnly, Category = "KeyHolder|VFX")
	FVector RelativeLocation = FVector::ZeroVector;
	
	UPROPERTY(EditDefaultsOnly, Category = "KeyHolder|VFX")
	FRotator RelativeRotation = FRotator::ZeroRotator;
	
	UPROPERTY(EditDefaultsOnly, Category = "KeyHolder|VFX")
	FVector RelativeScale = FVector::OneVector;
	
	UPROPERTY(EditDefaultsOnly, Category = "KeyHolder|Overlay")
	TObjectPtr<UMaterialInterface> KeyHolderOverlayNormal;
	
	UPROPERTY(EditDefaultsOnly, Category = "KeyHolder|Overlay")
	TObjectPtr<UMaterialInterface> KeyHolderOverlayThroughWalls;
	
	// 벽 투시 여부
	UPROPERTY(EditDefaultsOnly, Category = "KeyHolder|Visibility")
	bool bShowThroughWalls = false;
	
	UPROPERTY(EditDefaultsOnly, Category = "KeyHolder|PostProcess")
	TObjectPtr<UMaterialInterface> KeyHolderPostProcessMaterial;
	
	UPROPERTY(EditDefaultsOnly, Category = "KeyHolder|PostProcess", meta = (ClampMin = "1", ClampMax = "207"))
	int32 KeyHolderStencilValue = 207;
	
private:
	bool StartKeyHolderVFX(AActor* MyTarget);
	
	void StopKeyHolderVFX();
	
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> SpawnedVFXComponent;
	
	UPROPERTY(Transient)
	TWeakObjectPtr<USkeletalMeshComponent> OverlayTargetMesh;
	
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> PreviousOverlayMaterial;
	
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> AppliedOverlayMaterial;
	
	void StartThroughWalls();

	void StopThroughWalls();

	bool UpdateThroughWallsProxy(USkeletalMeshComponent* SourceMesh);

	void UpdateThroughWallsPostProcess();
	
	// Custom Depth 기록 전용 메시
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> ThroughWallsProxy;
	
	// 투시용 동적 MI
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ThroughWallsMID;
	
	bool bThroughWallsSuspended = false;
	
	struct FEquipmentStencilState
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		bool bPreviousRenderCustomDepth = false;
		int32 PreviousStencilValue = 0;
	};
	
	FEquipmentStencilState DaggerStencilState;
	FEquipmentStencilState GunStencilState;
	FEquipmentStencilState SwordStencilState;

	TWeakObjectPtr<UNF_WeaponComponent> BoundWeaponComponent;
	
	static constexpr int32 EquipmentStencilValue = 206;
	
	void StartEquipmentStencil(ANF_Player* TargetPlayer);
	void StopEquipmentStencil();
	void ApplyEquipmentStencil(UStaticMeshComponent* Mesh, FEquipmentStencilState& State);
	void RestoreEquipmentStencil(FEquipmentStencilState& State);
	
	void HandleEquippedWeaponChanged(ANF_WeaponBase* NewWeapon);
};
