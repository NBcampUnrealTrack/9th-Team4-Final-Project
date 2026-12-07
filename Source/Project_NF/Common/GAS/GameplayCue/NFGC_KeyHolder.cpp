#include "NFGC_KeyHolder.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Player/Character/NF_Player.h"
#include "Materials/MaterialInterface.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Engine/Scene.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "Player/Character/Component/NF_WeaponComponent.h"
#include "GamePlay/Weapons/WeaponBase/NF_WeaponBase.h"

ANFGC_KeyHolder::ANFGC_KeyHolder()
{
	bAutoDestroyOnRemove = true;
	AutoDestroyDelay = 0.0f;
	
	// 투시 활성화 중에만 Tick 사용
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	
	// 기존 Sonar의 카메라 합성 시점과 동일하게 설정
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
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
	if ((!IsValid(MyTarget) || MyTarget->GetNetMode() == NM_DedicatedServer))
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
	
	if (OverlayTargetMesh.Get() != TargetMesh)
	{
		StopKeyHolderVFX();
		OverlayTargetMesh = TargetMesh;
	}
	
	if (!IsValid(SpawnedVFXComponent) && IsValid(KeyHolderVFX))
	{
		SpawnedVFXComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
		KeyHolderVFX, TargetPlayer->VisualMesh, AttachSocketName, RelativeLocation, 
		RelativeRotation, EAttachLocation::KeepRelativeOffset, false, 
		false, ENCPoolMethod::None, false);
		
		if (IsValid(SpawnedVFXComponent))
		{
			SpawnedVFXComponent->SetRelativeScale3D(RelativeScale);
			SpawnedVFXComponent->SetVariableBool(FName(TEXT("User.ShowThroughWalls")), bShowThroughWalls);
			SpawnedVFXComponent->SetVariableBool(FName(TEXT("User.ShowNormal")), !bShowThroughWalls);
			SpawnedVFXComponent->Activate(true);
		}
	}
	
	if (!IsValid(AppliedOverlayMaterial) && IsValid(KeyHolderOverlayNormal))
	{
		PreviousOverlayMaterial = TargetMesh->GetOverlayMaterial();
		AppliedOverlayMaterial = KeyHolderOverlayNormal.Get();
		TargetMesh->SetOverlayMaterial(AppliedOverlayMaterial.Get());
	}
	
	if (bShowThroughWalls)
	{
		StartThroughWalls();
	}
	else
	{
		StopThroughWalls();
	}
	
	return IsValid(SpawnedVFXComponent) || IsValid(AppliedOverlayMaterial) || IsActorTickEnabled();
}

void ANFGC_KeyHolder::StartThroughWalls()
{
	if (!bShowThroughWalls || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	
	if (!IsValid(KeyHolderPostProcessMaterial) || !OverlayTargetMesh.IsValid())
	{
		return;
	}
	
	// Post Process 메테리얼인지 확인
	UMaterial* BaseMaterial = KeyHolderPostProcessMaterial->GetMaterial();
	
	if (!IsValid(BaseMaterial) || BaseMaterial->MaterialDomain != MD_PostProcess)
	{
		return;
	}
	
	if (KeyHolderStencilValue < 1 || KeyHolderStencilValue > 207)
	{
		return;
	}
	
	// 열쇠 보유자의 장비 Stencil 설정
	ANF_Player* TargetPlayer =
		Cast<ANF_Player>(OverlayTargetMesh->GetOwner());

	StartEquipmentStencil(TargetPlayer);
	
	SetActorTickEnabled(true);
}

bool ANFGC_KeyHolder::UpdateThroughWallsProxy(USkeletalMeshComponent* SourceMesh)
{
	if (!IsValid(SourceMesh) || !SourceMesh->IsRegistered() || !IsValid(SourceMesh->GetSkeletalMeshAsset()))
	{
		return false;
	}
	
	if (!IsValid(ThroughWallsProxy))
	{
		ThroughWallsProxy = NewObject<USkeletalMeshComponent>(this);

		if (!IsValid(ThroughWallsProxy))
		{
			return false;
		}
		
		AddInstanceComponent(ThroughWallsProxy);

		// 실제 캐릭터 메시를 따라가도록 부착
		ThroughWallsProxy->SetupAttachment(SourceMesh);
		ThroughWallsProxy->SetRelativeTransform(FTransform::Identity);
		ThroughWallsProxy->SetIsReplicated(false);
		ThroughWallsProxy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ThroughWallsProxy->SetGenerateOverlapEvents(false);
		ThroughWallsProxy->SetCastShadow(false);
		ThroughWallsProxy->SetReceivesDecals(false);
		ThroughWallsProxy->SetRenderInMainPass(false);
		ThroughWallsProxy->SetRenderInDepthPass(false);
		ThroughWallsProxy->SetRenderCustomDepth(true);
		ThroughWallsProxy->SetCustomDepthStencilValue(KeyHolderStencilValue);
	}
	if (!ThroughWallsProxy->IsRegistered())
	{
		ThroughWallsProxy->RegisterComponent();
		if (!ThroughWallsProxy->IsRegistered())
		{
			return false;
		}
	}
	
	if (ThroughWallsProxy->GetSkeletalMeshAsset() != SourceMesh->GetSkeletalMeshAsset())
	{
		ThroughWallsProxy->SetSkeletalMeshAsset(SourceMesh->GetSkeletalMeshAsset());
		
		for (int32 Slot = 0;
			Slot < ThroughWallsProxy->GetNumMaterials();
			++Slot)
		{
			// 투명 슬롯을 불투명하게 만들면 원본에 없는 윤곽이 기록된다.
			ThroughWallsProxy->SetMaterial(Slot, SourceMesh->GetMaterial(Slot));
		}
		
		ThroughWallsProxy->SetLeaderPoseComponent(SourceMesh);
	}
	
	return true;
}

void ANFGC_KeyHolder::UpdateThroughWallsPostProcess()
{
	if (!IsValid(KeyHolderPostProcessMaterial) || !GetWorld())
	{
		return;
	}
	
	if (!IsValid(ThroughWallsMID))
	{
		ThroughWallsMID =UMaterialInstanceDynamic::Create(KeyHolderPostProcessMaterial,this);

		if (!IsValid(ThroughWallsMID))
		{
			return;
		}
		
		ThroughWallsMID->SetScalarParameterValue(TEXT("KeyHolderStencil"), static_cast<float>(KeyHolderStencilValue));

		ThroughWallsMID->SetScalarParameterValue(TEXT("EffectEnabled"), 1.0f);
	}
	
	for (FConstPlayerControllerIterator It =GetWorld()->GetPlayerControllerIterator(); 
		It;
		++It)
	{
		APlayerController* PC = It->Get();
		
		if (!IsValid(PC) || !PC->IsLocalController() || !PC->GetLocalPlayer() || !IsValid(PC->PlayerCameraManager))
		{
			continue;
		}
		
		APlayerCameraManager* CameraManager = PC->PlayerCameraManager;

		const TArray<FPostProcessSettings>* CachedSettings = nullptr;
		const TArray<float>* CachedWeights = nullptr;
		const TArray<EViewTargetBlendOrder>* CachedOrders = nullptr;
		
		CameraManager->GetCachedPostProcessBlends(CachedSettings,CachedWeights,CachedOrders);
		
		// 동일 PP가 중복 등록되는 것 방지
		bool bAlreadyAdded = false;
		
		if (CachedSettings)
		{
			for (const FPostProcessSettings& Cached : *CachedSettings)
			{
				if (Cached.WeightedBlendables.Array.ContainsByPredicate([this](const FWeightedBlendable& Blend)
						{
							return Blend.Object == ThroughWallsMID;
						}))
				{
					bAlreadyAdded = true;
					break;
				}
			}
		}
		
		if (bAlreadyAdded)
		{
			continue;
		}

		FPostProcessSettings Settings;

		Settings.AddBlendable(ThroughWallsMID,1.0f);

		CameraManager->AddCachedPPBlend(Settings,1.0f,VTBlendOrder_Override);
	}
}

void ANFGC_KeyHolder::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bShowThroughWalls || GetNetMode() == NM_DedicatedServer)
	{
		StopThroughWalls();
		return;
	}

	USkeletalMeshComponent* SourceMesh = OverlayTargetMesh.Get();

	if (!IsValid(SourceMesh) || !IsValid(SourceMesh->GetOwner()) || SourceMesh->GetOwner()->IsActorBeingDestroyed())
	{
		StopThroughWalls();
		return;
	}

	if (!UpdateThroughWallsProxy(SourceMesh))
	{
		if (!bThroughWallsSuspended)
		{
			if (IsValid(ThroughWallsProxy))
			{
				ThroughWallsProxy->SetRenderCustomDepth(false);
			}

			if (IsValid(ThroughWallsMID))
			{
				ThroughWallsMID->SetScalarParameterValue(TEXT("EffectEnabled"), 0.0f);
			}

			bThroughWallsSuspended = true;
		}

		return;
	}
	
	if (bThroughWallsSuspended)
	{
		if (IsValid(ThroughWallsProxy))
		{
			ThroughWallsProxy->SetRenderCustomDepth(true);
		}

		if (IsValid(ThroughWallsMID))
		{
			ThroughWallsMID->SetScalarParameterValue(TEXT("EffectEnabled"), 1.0f);
		}

		bThroughWallsSuspended = false;
	}

	UpdateThroughWallsPostProcess();
}

void ANFGC_KeyHolder::StopThroughWalls()
{
	SetActorTickEnabled(false);
	
	bThroughWallsSuspended = false;
	
	StopEquipmentStencil();

	if (IsValid(ThroughWallsMID))
	{
		ThroughWallsMID->SetScalarParameterValue(TEXT("EffectEnabled"),0.0f);
	}

	ThroughWallsMID = nullptr;

	if (IsValid(ThroughWallsProxy))
	{
		RemoveInstanceComponent(ThroughWallsProxy);
		ThroughWallsProxy->DestroyComponent();
	}

	ThroughWallsProxy = nullptr;
}

void ANFGC_KeyHolder::StartEquipmentStencil(ANF_Player* TargetPlayer)
{
	if (!IsValid(TargetPlayer))
	{
		return;
	}

	// 단검
	ApplyEquipmentStencil(TargetPlayer->MeleeAttackMeshComponent,DaggerStencilState);

	// 용검
	ApplyEquipmentStencil(TargetPlayer->SwordMeshComponent,SwordStencilState);

	UNF_WeaponComponent* WeaponComponent = TargetPlayer->NF_WeaponComponent;

	// 총 교체 중복 등록 방지
	if (BoundWeaponComponent.Get() != WeaponComponent)
	{
		if (UNF_WeaponComponent* PreviousComponent = BoundWeaponComponent.Get())
		{
			PreviousComponent->OnEquippedWeaponChanged.RemoveAll(this);
		}

		BoundWeaponComponent = WeaponComponent;

		if (IsValid(WeaponComponent))
		{
			WeaponComponent->OnEquippedWeaponChanged.AddUObject(this, &ANFGC_KeyHolder::HandleEquippedWeaponChanged);
		}
	}

	// 현재 장착 중인 총
	ApplyEquipmentStencil(IsValid(WeaponComponent) ? WeaponComponent->GetEquippedWeaponMesh() : nullptr,
		GunStencilState);
}

void ANFGC_KeyHolder::ApplyEquipmentStencil(UStaticMeshComponent* Mesh,FEquipmentStencilState& State)
{
	if (IsValid(Mesh) && State.Mesh.Get() == Mesh)
	{
		return;
	}

	RestoreEquipmentStencil(State);

	if (!IsValid(Mesh))
	{
		return;
	}

	State.Mesh = Mesh;
	State.bPreviousRenderCustomDepth = Mesh->bRenderCustomDepth;
	State.PreviousStencilValue = Mesh->CustomDepthStencilValue;

	Mesh->SetCustomDepthStencilValue(EquipmentStencilValue);
	Mesh->SetRenderCustomDepth(true);
}

void ANFGC_KeyHolder::RestoreEquipmentStencil(FEquipmentStencilState& State)
{
	if (UStaticMeshComponent* Mesh = State.Mesh.Get())
	{
		if (Mesh->bRenderCustomDepth && Mesh->CustomDepthStencilValue == EquipmentStencilValue)
		{
			Mesh->SetCustomDepthStencilValue(State.PreviousStencilValue);
			Mesh->SetRenderCustomDepth(State.bPreviousRenderCustomDepth);
		}
	}

	State = FEquipmentStencilState();
}

void ANFGC_KeyHolder::HandleEquippedWeaponChanged(
	ANF_WeaponBase* NewWeapon)
{
	ApplyEquipmentStencil(IsValid(NewWeapon) ? NewWeapon->GetWeaponMesh() : nullptr,GunStencilState);
}

void ANFGC_KeyHolder::StopEquipmentStencil()
{
	if (UNF_WeaponComponent* WeaponComponent = BoundWeaponComponent.Get())
	{
		WeaponComponent->OnEquippedWeaponChanged.RemoveAll(this);
	}

	BoundWeaponComponent.Reset();

	RestoreEquipmentStencil(DaggerStencilState);
	RestoreEquipmentStencil(GunStencilState);
	RestoreEquipmentStencil(SwordStencilState);
}

void ANFGC_KeyHolder::StopKeyHolderVFX()
{
	StopThroughWalls();
	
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

