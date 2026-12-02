#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Actor.h"
#include "NFGC_KeyHolder.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;
class UMaterialInterface;
class USkeletalMeshComponent;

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
};
