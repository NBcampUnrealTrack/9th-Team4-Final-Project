#include "NFGC_KeyHolder.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Player/Character/NF_Player.h"
#include "Materials/MaterialInterface.h"

ANFGC_KeyHolder::ANFGC_KeyHolder()
{
	bAutoDestroyOnRemove = true;
	AutoDestroyDelay = 0.0f;
}

bool ANFGC_KeyHolder::OnActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	return StartKeyHolderVFX(MyTarget);
}

bool ANFGC_KeyHolder::WhileActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	return StartKeyHolderVFX(MyTarget);
}

bool ANFGC_KeyHolder::StartKeyHolderVFX(AActor* MyTarget)
{
	if (IsValid(SpawnedVFXComponent))
	{
		return true;
	}
	if (!IsValid(MyTarget) || MyTarget->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	
	if (!IsValid(KeyHolderVFX))
	{
		return false;
	}
	
	ANF_Player* TargetPlayer = Cast<ANF_Player>(MyTarget);
	
	if (!IsValid(TargetPlayer))
	{
		UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(MyTarget);
		
		if (IsValid(ASC))
		{
			TargetPlayer = Cast<ANF_Player>(ASC->GetAvatarActor());
		}
	}
	
	if (!IsValid(TargetPlayer) || TargetPlayer->IsActorBeingDestroyed() || !IsValid(TargetPlayer->VisualMesh))
	{
		return false;
	}
	
	USkeletalMeshComponent* TargetMesh = TargetPlayer->VisualMesh;
	StopKeyHolderVFX();
	
	SpawnedVFXComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
		KeyHolderVFX, TargetPlayer->VisualMesh, AttachSocketName, RelativeLocation, 
		RelativeRotation, EAttachLocation::KeepRelativeOffset, false, 
		false, ENCPoolMethod::None, false);
	
	if (!IsValid(SpawnedVFXComponent))
	{
		return false;
	}
	
	SpawnedVFXComponent->SetRelativeScale3D(RelativeScale);
	SpawnedVFXComponent->SetVariableBool(FName(TEXT("User.ShowThroughWalls")), bShowThroughWalls);
	SpawnedVFXComponent->SetVariableBool(FName(TEXT("User.ShowNormal")), !bShowThroughWalls);
	SpawnedVFXComponent->Activate(true);
	
	UMaterialInterface* SelectedOverlayMaterial = bShowThroughWalls ? KeyHolderOverlayThroughWalls.Get() : KeyHolderOverlayNormal.Get();
	
	if (IsValid(SelectedOverlayMaterial))
	{
		OverlayTargetMesh = TargetMesh;
		PreviousOverlayMaterial = TargetMesh->GetOverlayMaterial();
		AppliedOverlayMaterial = SelectedOverlayMaterial;
		TargetMesh->SetOverlayMaterial(SelectedOverlayMaterial);
	}
	return true;
}

void ANFGC_KeyHolder::StopKeyHolderVFX()
{
	if (IsValid(SpawnedVFXComponent))
	{
		SpawnedVFXComponent->DestroyComponent();
	}
	
	SpawnedVFXComponent = nullptr;
	
	if (USkeletalMeshComponent* TargetMesh = OverlayTargetMesh.Get())
	{
		if (IsValid(AppliedOverlayMaterial) && TargetMesh->GetOverlayMaterial() == AppliedOverlayMaterial.Get())
		{
			TargetMesh->SetOverlayMaterial(PreviousOverlayMaterial.Get());
		}
	}
	
	OverlayTargetMesh.Reset();
	PreviousOverlayMaterial = nullptr;
	AppliedOverlayMaterial = nullptr;
}

bool ANFGC_KeyHolder::OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	StopKeyHolderVFX();
	return true;
}

bool ANFGC_KeyHolder::Recycle()
{
	StopKeyHolderVFX();
	return Super::Recycle();
}

void ANFGC_KeyHolder::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopKeyHolderVFX();
	Super::EndPlay(EndPlayReason);
}

