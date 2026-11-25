#include "Core/Lobby/NF_TrinketPreviewStage.h"

#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketAttachLibrary.h"

ANF_TrinketPreviewStage::ANF_TrinketPreviewStage()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(RootComponent);

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(Pivot);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetMobility(EComponentMobility::Movable);

	// 총 오른쪽 옆면(+Y)을 정면에서 본다. 거리는 ShowWeapon에서 정한다.
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));

	FillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(RootComponent);
	FillLight->SetRelativeLocation(FVector(-60.0f, 120.0f, 80.0f));
	FillLight->SetIntensityUnits(ELightUnits::Candelas);
	FillLight->SetIntensity(20.0f);
	FillLight->SetAttenuationRadius(600.0f);
	FillLight->SetCastShadows(false);
}

void ANF_TrinketPreviewStage::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FNF_TrinketAttachLibrary::Destroy(TrinketMesh.Get());
	TrinketMesh.Reset();
	Super::EndPlay(EndPlayReason);
}

void ANF_TrinketPreviewStage::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	SwayTime += DeltaSeconds;
	const float Yaw = SwayDegrees * FMath::Sin(SwayTime * UE_TWO_PI / SwayPeriod);
	Pivot->SetRelativeRotation(FRotator(0.0f, Yaw, 0.0f));
}

void ANF_TrinketPreviewStage::ShowWeapon(const UNF_WeaponDataAsset* WeaponData)
{
	FNF_TrinketAttachLibrary::Destroy(TrinketMesh.Get());
	TrinketMesh.Reset();

	UStaticMesh* Mesh = IsValid(WeaponData) ? WeaponData->WeaponMesh.Get() : nullptr;
	WeaponMesh->SetStaticMesh(Mesh);
	WeaponMesh->EmptyOverrideMaterials();
	if (IsValid(WeaponData))
	{
		const int32 SlotCount = FMath::Min(WeaponMesh->GetNumMaterials(), WeaponData->WeaponMaterials.Num());
		for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
		{
			if (UMaterialInterface* Material = WeaponData->WeaponMaterials[SlotIndex].Get())
			{
				WeaponMesh->SetMaterial(SlotIndex, Material);
			}
		}
	}
	if (IsValid(Mesh) == false)
		return;

	// 총의 경계 중심이 회전 중심(Pivot)에 오도록 옮기고, 경계 구가 화면에 들어오도록 카메라를 뺀다.
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	WeaponMesh->SetRelativeLocation(-Bounds.Origin);

	Camera->SetFieldOfView(FieldOfView);
	const float HalfFovRadians = FMath::DegreesToRadians(FieldOfView * 0.5f);
	const float Distance = Bounds.SphereRadius * FramingMargin / FMath::Tan(HalfFovRadians);
	Camera->SetRelativeLocation(FVector(0.0f, Distance, 0.0f));
	FillLight->SetRelativeLocation(FVector(-Distance * 0.3f, Distance * 0.6f, Distance * 0.4f));
	FillLight->SetAttenuationRadius(Distance * 3.0f);
}

void ANF_TrinketPreviewStage::ShowTrinket(const UNF_TrinketDataAsset* Trinket, const FNF_TrinketMount& Mount)
{
	TrinketMesh = FNF_TrinketAttachLibrary::Apply(TrinketMesh.Get(), WeaponMesh, Trinket, Mount);
}
