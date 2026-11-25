#include "GamePlay/Combat/Weapons/Trinket/NF_WeaponTrinketComponent.h"

#include "Project_NF.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketAttachLibrary.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketConfigDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketDataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketLoadoutSubsystem.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketSettings.h"
#include "Net/UnrealNetwork.h"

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

	// 컴포넌트에 직접 지정한 Config가 없으면 프로젝트 설정(NF Trinket)의 Config를 쓴다.
	ActiveConfig = IsValid(Config) ? Config.Get() : UNF_TrinketSettings::LoadTrinketConfig();
	if (IsValid(ActiveConfig) == false)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[Trinket] %s: Config가 없어 악세사리를 표시하지 않습니다."), *GetNameSafe(GetOwner()));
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
	if (IsValid(ActiveConfig) == false)
		return;

	// 무기 종류당 하나만, 등록된 악세사리만 받는다.
	TArray<FNF_TrinketSelection> Validated;
	for (const FNF_TrinketSelection& Selection : NewSelections)
	{
		if (Selection.WeaponType == ENF_WeaponType::None || ActiveConfig->IsRegisteredTrinket(Selection.Trinket) == false)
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
	if (IsValid(ActiveConfig) == false)
		return;

	// 로비 커스터마이징에서 고른 값이 있으면 그것을, 없으면 Config의 기본값을 보낸다.
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UNF_TrinketLoadoutSubsystem* Loadout = GameInstance ? GameInstance->GetSubsystem<UNF_TrinketLoadoutSubsystem>() : nullptr;
	if (Loadout && Loadout->HasSavedLoadout())
	{
		TArray<FNF_TrinketSelection> Saved;
		Loadout->GetSelections(Saved);
		RequestSetSelections(Saved);
		return;
	}

	RequestSetSelections(ActiveConfig->DefaultSelections);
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
	if (GetNetMode() == NM_DedicatedServer || IsValid(ActiveConfig) == false)
		return;

	ANF_WeaponBase* Weapon = BoundWeapon.Get();
	UStaticMeshComponent* WeaponMesh = IsValid(Weapon) ? Weapon->GetWeaponMesh() : nullptr;
	const UNF_WeaponDataAsset* WeaponData = IsValid(Weapon) ? Weapon->GetWeaponData() : nullptr;
	// 클라이언트에서는 무기 데이터가 늦게 도착할 수 있다. 이후 OnWeaponDataChanged에서 다시 호출된다.
	const UNF_TrinketDataAsset* Trinket = IsValid(WeaponData) ? FindTrinketForWeaponType(WeaponData->WeaponType) : nullptr;

	TrinketMesh = FNF_TrinketAttachLibrary::Apply(TrinketMesh.Get(), WeaponMesh, Trinket, ActiveConfig->FindMount(WeaponData));
}

void UNF_WeaponTrinketComponent::DestroyTrinketMesh()
{
	FNF_TrinketAttachLibrary::Destroy(TrinketMesh.Get());
	TrinketMesh.Reset();
}
