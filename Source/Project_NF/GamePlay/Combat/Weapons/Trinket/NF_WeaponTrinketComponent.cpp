#include "GamePlay/Combat/Weapons/Trinket/NF_WeaponTrinketComponent.h"

#include "Project_NF.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketConfigDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketDataAsset.h"
#include "Net/UnrealNetwork.h"
#include "PhysicsEngine/PhysicsAsset.h"

UNF_WeaponTrinketComponent::UNF_WeaponTrinketComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UNF_WeaponTrinketComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNF_WeaponTrinketComponent, Selections);
}

void UNF_WeaponTrinketComponent::BeginPlay()
{
	Super::BeginPlay();

	if (IsValid(Config) == false)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[Trinket] %s의 Config가 비어 있습니다."), *GetNameSafe(GetOwner()));
		return;
	}

	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		OwnerPawn->ReceiveControllerChangedDelegate.AddDynamic(this, &ThisClass::OnPawnControllerChanged);
	}

	if (UNF_WeaponComponent* Weapons = GetOwner()->FindComponentByClass<UNF_WeaponComponent>())
	{
		WeaponComponent = Weapons;
		EquippedWeaponChangedHandle = Weapons->OnEquippedWeaponChanged.AddUObject(this, &ThisClass::HandleEquippedWeaponChanged);
		HandleEquippedWeaponChanged(Weapons->GetEquippedWeapon());
	}

	// 컨트롤러가 BeginPlay 이전에 이미 복제된 경우 위 델리게이트를 놓치므로 여기서도 보낸다.
	SendLocalSelections();
}

void UNF_WeaponTrinketComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		OwnerPawn->ReceiveControllerChangedDelegate.RemoveDynamic(this, &ThisClass::OnPawnControllerChanged);
	}
	if (WeaponComponent.IsValid())
	{
		WeaponComponent->OnEquippedWeaponChanged.Remove(EquippedWeaponChangedHandle);
	}
	BindWeapon(nullptr);
	DestroyTrinketMesh();

	Super::EndPlay(EndPlayReason);
}

void UNF_WeaponTrinketComponent::RequestSetSelections(const TArray<FNF_TrinketSelection>& NewSelections)
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (OwnerPawn == nullptr || OwnerPawn->IsLocallyControlled() == false)
		return;

	ServerSetSelections(NewSelections);
}

void UNF_WeaponTrinketComponent::ServerSetSelections_Implementation(const TArray<FNF_TrinketSelection>& NewSelections)
{
	if (IsValid(Config) == false)
		return;

	// 무기 종류당 하나만, 등록된 악세사리만 받는다.
	TArray<FNF_TrinketSelection> Validated;
	for (const FNF_TrinketSelection& Selection : NewSelections)
	{
		if (Selection.WeaponType == ENF_WeaponType::None || Config->IsRegisteredTrinket(Selection.Trinket) == false)
			continue;

		const bool bDuplicated = Validated.ContainsByPredicate([&Selection](const FNF_TrinketSelection& Existing)
		{
			return Existing.WeaponType == Selection.WeaponType;
		});
		if (bDuplicated == false)
		{
			Validated.Add(Selection);
		}
	}

	Selections = MoveTemp(Validated);
	// 리슨 서버 호스트 화면에도 반영한다.
	OnRep_Selections();
	GetOwner()->ForceNetUpdate();
}

void UNF_WeaponTrinketComponent::OnRep_Selections()
{
	RefreshTrinket();
}

void UNF_WeaponTrinketComponent::OnPawnControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	SendLocalSelections();
}

void UNF_WeaponTrinketComponent::SendLocalSelections()
{
	// TODO: 로비 선택/해금 시스템이 생기면 그 값을 보낸다. 지금은 Config의 기본값을 사용한다.
	if (IsValid(Config) == false)
		return;

	RequestSetSelections(Config->DefaultSelections);
}

UNF_TrinketDataAsset* UNF_WeaponTrinketComponent::FindTrinketForWeaponType(ENF_WeaponType WeaponType) const
{
	if (WeaponType == ENF_WeaponType::None)
		return nullptr;

	const FNF_TrinketSelection* Found = Selections.FindByPredicate([WeaponType](const FNF_TrinketSelection& Selection)
	{
		return Selection.WeaponType == WeaponType;
	});
	return Found ? Found->Trinket.Get() : nullptr;
}

void UNF_WeaponTrinketComponent::HandleEquippedWeaponChanged(ANF_WeaponBase* NewWeapon)
{
	BindWeapon(NewWeapon);
	RefreshTrinket();
}

void UNF_WeaponTrinketComponent::HandleWeaponDataChanged()
{
	// 빌드 상점에서 데이터가 바뀌면 메시와 장착 위치가 달라질 수 있으므로 다시 붙인다.
	RefreshTrinket();
}

void UNF_WeaponTrinketComponent::BindWeapon(ANF_WeaponBase* NewWeapon)
{
	if (BoundWeapon.Get() == NewWeapon)
		return;

	if (BoundWeapon.IsValid())
	{
		BoundWeapon->OnWeaponDataChanged.Remove(WeaponDataChangedHandle);
	}
	WeaponDataChangedHandle.Reset();

	BoundWeapon = NewWeapon;
	if (IsValid(NewWeapon))
	{
		WeaponDataChangedHandle = NewWeapon->OnWeaponDataChanged.AddUObject(this, &ThisClass::HandleWeaponDataChanged);
	}
}

void UNF_WeaponTrinketComponent::RefreshTrinket()
{
	if (GetNetMode() == NM_DedicatedServer || IsValid(Config) == false)
		return;

	ANF_WeaponBase* Weapon = BoundWeapon.Get();
	UStaticMeshComponent* WeaponMesh = IsValid(Weapon) ? Weapon->GetWeaponMesh() : nullptr;
	const UNF_WeaponDataAsset* WeaponData = IsValid(Weapon) ? Weapon->GetWeaponData() : nullptr;
	const UNF_TrinketDataAsset* Trinket = IsValid(WeaponData) ? FindTrinketForWeaponType(WeaponData->WeaponType) : nullptr;

	// 클라이언트에서는 무기 데이터가 늦게 도착할 수 있다. 이후 OnWeaponDataChanged에서 다시 호출된다.
	const bool bUseSkeletal = IsValid(Trinket) && IsValid(Trinket->SkeletalMesh);
	if (IsValid(WeaponMesh) == false || IsValid(Trinket) == false || (bUseSkeletal == false && IsValid(Trinket->Mesh) == false))
	{
		DestroyTrinketMesh();
		return;
	}

	// 다른 무기에 붙어 있거나 메시 종류가 다르면 버리고 현재 무기 소유로 새로 만든다.
	UClass* MeshClass = bUseSkeletal ? USkeletalMeshComponent::StaticClass() : UStaticMeshComponent::StaticClass();
	if (TrinketMesh.IsValid() && (TrinketMesh->GetOwner() != Weapon || TrinketMesh->GetClass() != MeshClass))
	{
		DestroyTrinketMesh();
	}

	if (TrinketMesh.IsValid() == false)
	{
		UMeshComponent* NewMesh = NewObject<UMeshComponent>(Weapon, MeshClass, NAME_None, RF_Transient);
		NewMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		NewMesh->SetGenerateOverlapEvents(false);
		NewMesh->SetCanEverAffectNavigation(false);
		NewMesh->SetReceivesDecals(false);
		NewMesh->SetupAttachment(WeaponMesh);
		NewMesh->RegisterComponent();
		TrinketMesh = NewMesh;
	}

	const FNF_TrinketMount& Mount = Config->FindMount(WeaponData);
	if (Mount.SocketName.IsNone() == false && WeaponMesh->DoesSocketExist(Mount.SocketName) == false)
	{
		UE_LOG(LogProject_NF, Verbose, TEXT("[Trinket] %s 메시에 소켓 %s가 없어 메시 원점 기준으로 붙입니다."),
			*GetNameSafe(WeaponMesh->GetStaticMesh()), *Mount.SocketName.ToString());
	}

	TrinketMesh->AttachToComponent(WeaponMesh, FAttachmentTransformRules::KeepRelativeTransform, Mount.SocketName);
	// 메시 피벗 보정 → 무기별 장착 위치 순서로 적용한다.
	TrinketMesh->SetRelativeTransform(Trinket->MeshTransform * Mount.Offset);

	if (UStaticMeshComponent* StaticMesh = Cast<UStaticMeshComponent>(TrinketMesh.Get()))
	{
		StaticMesh->SetStaticMesh(Trinket->Mesh);
	}
	else if (USkeletalMeshComponent* SkeletalMesh = Cast<USkeletalMeshComponent>(TrinketMesh.Get()))
	{
		ApplySkeletalTrinket(SkeletalMesh, *Trinket);
	}
}

void UNF_WeaponTrinketComponent::ApplySkeletalTrinket(USkeletalMeshComponent* SkeletalMesh, const UNF_TrinketDataAsset& Trinket)
{
	if (SkeletalMesh->GetSkeletalMeshAsset() != Trinket.SkeletalMesh)
	{
		SkeletalMesh->SetSkeletalMeshAsset(Trinket.SkeletalMesh);
	}

	SkeletalMesh->SetAllBodiesSimulatePhysics(false);
	const bool bSimulate = Trinket.PhysicsRootBone.IsNone() == false &&
		IsValid(SkeletalMesh->GetPhysicsAsset()) &&
		SkeletalMesh->GetBoneIndex(Trinket.PhysicsRootBone) != INDEX_NONE;
	if (bSimulate == false)
	{
		SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return;
	}

	// 물리 바디는 시뮬레이션만 하고 월드·캐릭터와는 충돌하지 않는다.
	SkeletalMesh->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	SkeletalMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	SkeletalMesh->SetAllBodiesBelowSimulatePhysics(Trinket.PhysicsRootBone, true, true);
	SkeletalMesh->SetAllBodiesBelowPhysicsBlendWeight(Trinket.PhysicsRootBone, 1.f, false, true);
}

void UNF_WeaponTrinketComponent::DestroyTrinketMesh()
{
	if (TrinketMesh.IsValid())
	{
		TrinketMesh->DestroyComponent();
	}
	TrinketMesh.Reset();
}
