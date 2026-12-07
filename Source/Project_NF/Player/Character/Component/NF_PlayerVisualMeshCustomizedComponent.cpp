#include "NF_PlayerVisualMeshCustomizedComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Player/Character/NF_Player.h"
#include "Player/Data/Enum/NF_PlayerDataType.h"
#include "Player/Data/DataAsset/NF_CustomVisualMeshDataAsset.h"
#include "Player/Data/Enum/NF_CustomVisualMeshType.h"
#include "Player/Data/DataAsset/NF_PlayerCosmeticDataAsset.h"
#include "Player/Data/DataAsset/NF_PlayerDataAsset.h"
#include "Player/Data/DataAsset/NF_WeaponTeamColorDataAsset.h"
#include "Player/State/NF_PlayerState.h"


UNF_PlayerVisualMeshCustomizedComponent::UNF_PlayerVisualMeshCustomizedComponent()
{
	SetIsReplicatedByDefault(true);
}


void UNF_PlayerVisualMeshCustomizedComponent::BeginPlay()
{
	Super::BeginPlay();
	
	checkf(IsValid(NF_PlayerCosmeticDataAsset) == true, TEXT("[%s]의 [NF_PlayerVisualMeshCustomizedComponent]의 [NF_PlayerCosmeticDataAsset]가 삽입되어있지않습니다."), *GetNameSafe(GetOwner()));
}


void UNF_PlayerVisualMeshCustomizedComponent::TryChangeVisualMesh(int32 Index)
{
	ENF_CustomVisualMeshType NF_CustomVisualMeshType = ENF_CustomVisualMeshType::None;

	switch (Index)
	{
		default:
			NF_CustomVisualMeshType = ENF_CustomVisualMeshType::Girl_01;
		break;
		
		case 0:
			NF_CustomVisualMeshType = ENF_CustomVisualMeshType::Girl_01;
		break;
		
		case 1:
			NF_CustomVisualMeshType = ENF_CustomVisualMeshType::Girl_02;
		break;
		
		case 2:
			NF_CustomVisualMeshType = ENF_CustomVisualMeshType::Girl_03;
		break;
		
		case 3:
			NF_CustomVisualMeshType = ENF_CustomVisualMeshType::Girl_04;
		break;
		
		case 4:
			NF_CustomVisualMeshType = ENF_CustomVisualMeshType::Boy_01;
		break;
		
		case 5:
			NF_CustomVisualMeshType = ENF_CustomVisualMeshType::Boy_02;
		break;
		
		case 6:
			NF_CustomVisualMeshType = ENF_CustomVisualMeshType::Boy_03;
		break;
		
		case 7:
			NF_CustomVisualMeshType = ENF_CustomVisualMeshType::Boy_04;
		break;
	}
		
	ServerRPC_TryChangeVisualMesh(NF_CustomVisualMeshType);
}

void UNF_PlayerVisualMeshCustomizedComponent::GetLifetimeReplicatedProps(
	TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME(ThisClass, CurrentCustomVisualMeshDataAsset);
}


void UNF_PlayerVisualMeshCustomizedComponent::ServerRPC_TryChangeVisualMesh_Implementation(ENF_CustomVisualMeshType VisualMeshType)
{
	if (IsValid(NF_PlayerCosmeticDataAsset) == false) return;
	
	UNF_CustomVisualMeshDataAsset* CustomVisualMeshDataAsset = NF_PlayerCosmeticDataAsset->CustomVisualMeshMap.FindRef(VisualMeshType);
	if (IsValid(CustomVisualMeshDataAsset) == false) return;
	
	CurrentCustomVisualMeshDataAsset = CustomVisualMeshDataAsset;
	
	ApplyCustomVisualMesh();
}

void UNF_PlayerVisualMeshCustomizedComponent::OnRep_CurrentCustomVisualMeshDataAsset()
{
	ApplyCustomVisualMesh();
}

void UNF_PlayerVisualMeshCustomizedComponent::ApplyCustomVisualMesh()
{
	if (IsValid(CurrentCustomVisualMeshDataAsset) == false) return;
	
	auto* NF_Player = GetOwner<ANF_Player>();
	if (IsValid(NF_Player) == false) return;
	
	auto& VisualMesh = NF_Player->VisualMesh;
	if (IsValid(VisualMesh) == false) return;
		
	VisualMesh->SetSkeletalMeshAsset(CurrentCustomVisualMeshDataAsset->VisualSkeletalMesh);
	VisualMesh->SetAnimInstanceClass(CurrentCustomVisualMeshDataAsset->VisualAnimClass);
	VisualMesh->SetPhysicsAsset(CurrentCustomVisualMeshDataAsset->VisualPhysicsAsset);
	VisualMesh->SetRelativeScale3D(CurrentCustomVisualMeshDataAsset->VisualMeshScale);
	
	//추가: SetSkeletalMeshAsset으로 머티리얼이 초기화되므로 팀 색을 다시 칠함
	ApplyTeamColor();
}

void UNF_PlayerVisualMeshCustomizedComponent::ApplyTeamColor()
{
	//추가: 옷 슬롯·옷 색이 없어도 용검은 따로 칠하도록 먼저 호출
	ApplySwordTeamColor();
	
	if (IsValid(NF_PlayerCosmeticDataAsset) == false) return;
	
	auto* NF_Player = GetOwner<ANF_Player>();
	if (IsValid(NF_Player) == false) return;
	
	auto* NF_PlayerState = NF_Player->GetPlayerState<ANF_PlayerState>();
	if (IsValid(NF_PlayerState) == false) return;
	
	auto& VisualMesh = NF_Player->VisualMesh;
	if (IsValid(VisualMesh) == false) return;
	
	const FLinearColor* TeamColor = NF_PlayerCosmeticDataAsset->TeamColorMap.Find(NF_PlayerState->GetNFTeamID());
	if (TeamColor == nullptr) return;
	
	const int32 ClothesSlotIndex = VisualMesh->GetMaterialIndex(ClothesSlotName);
	if (ClothesSlotIndex == INDEX_NONE) return;
	
	auto* ClothesMaterialInstanceDynamic = VisualMesh->CreateAndSetMaterialInstanceDynamic(ClothesSlotIndex);
	if (IsValid(ClothesMaterialInstanceDynamic) == false) return;
	
	ClothesMaterialInstanceDynamic->SetVectorParameterValue(TeamColorParameterName, *TeamColor);
}


//추가
bool UNF_PlayerVisualMeshCustomizedComponent::GetSwordTeamColor(FLinearColor& OutSwordTeamColor) const
{
	OutSwordTeamColor = FLinearColor::White;
	if (IsValid(NF_PlayerCosmeticDataAsset) == false) return false;
	
	return GetWeaponTeamColor(NF_PlayerCosmeticDataAsset->SwordTeamColorData, OutSwordTeamColor);
}


//추가
bool UNF_PlayerVisualMeshCustomizedComponent::GetWeaponTeamColor(const UNF_WeaponTeamColorDataAsset* WeaponTeamColorData, FLinearColor& OutWeaponTeamColor) const
{
	OutWeaponTeamColor = FLinearColor::White;
	
	if (IsValid(NF_PlayerCosmeticDataAsset) == false) return false;
	
	auto* NF_Player = GetOwner<ANF_Player>();
	if (IsValid(NF_Player) == false) return false;
	
	auto* NF_PlayerState = NF_Player->GetPlayerState<ANF_PlayerState>();
	if (IsValid(NF_PlayerState) == false) return false;
	
	const int32 TeamID = NF_PlayerState->GetNFTeamID();
	
	const FLinearColor* WeaponTeamColor = nullptr;
	if (IsValid(WeaponTeamColorData) == true)
	{
		WeaponTeamColor = WeaponTeamColorData->TeamColorMap.Find(TeamID);
	}
	if (WeaponTeamColor == nullptr)
	{
		WeaponTeamColor = NF_PlayerCosmeticDataAsset->TeamColorMap.Find(TeamID);
	}
	if (WeaponTeamColor == nullptr) return false;
	
	OutWeaponTeamColor = *WeaponTeamColor;
	return true;
}


//추가
void UNF_PlayerVisualMeshCustomizedComponent::ApplySwordTeamColor()
{
	if (IsValid(NF_PlayerCosmeticDataAsset) == false) return;
	
	auto* NF_Player = GetOwner<ANF_Player>();
	if (IsValid(NF_Player) == false) return;
	
	ApplyWeaponTeamColor(NF_Player->SwordMeshComponent, NF_PlayerCosmeticDataAsset->SwordTeamColorData);
}


//추가
void UNF_PlayerVisualMeshCustomizedComponent::ApplyWeaponTeamColor(UStaticMeshComponent* WeaponMeshComponent, const UNF_WeaponTeamColorDataAsset* WeaponTeamColorData)
{
	if (IsValid(WeaponMeshComponent) == false) return;
	if (IsValid(WeaponTeamColorData) == false) return;
	
	if (IsValid(WeaponTeamColorData->WeaponMesh) == true && WeaponMeshComponent->GetStaticMesh() != WeaponTeamColorData->WeaponMesh)
	{
		WeaponMeshComponent->SetStaticMesh(WeaponTeamColorData->WeaponMesh);
	}
	
	FLinearColor WeaponTeamColor = FLinearColor::White;
	if (GetWeaponTeamColor(WeaponTeamColorData, WeaponTeamColor) == false) return;
	
	for (const FNF_TeamColorMaterialTarget& MaterialTarget : WeaponTeamColorData->MaterialTargets)
	{
		const FLinearColor TargetColor = WeaponTeamColor * MaterialTarget.ColorIntensity;
		
		// 슬롯 이름을 비우면 모든 슬롯에 적용
		if (MaterialTarget.MaterialSlotName.IsNone() == true)
		{
			for (int32 SlotIndex = 0; SlotIndex < WeaponMeshComponent->GetNumMaterials(); ++SlotIndex)
			{
				SetWeaponMaterialColor(WeaponMeshComponent, SlotIndex, MaterialTarget.ColorParameterName, TargetColor);
			}
			continue;
		}
		
		const int32 SlotIndex = WeaponMeshComponent->GetMaterialIndex(MaterialTarget.MaterialSlotName);
		if (SlotIndex == INDEX_NONE) continue;
		
		SetWeaponMaterialColor(WeaponMeshComponent, SlotIndex, MaterialTarget.ColorParameterName, TargetColor);
	}
}


//추가
void UNF_PlayerVisualMeshCustomizedComponent::SetWeaponMaterialColor(UStaticMeshComponent* WeaponMeshComponent, int32 SlotIndex, FName ColorParameterName, const FLinearColor& Color)
{
	UMaterialInstanceDynamic* WeaponMaterialInstanceDynamic = WeaponMeshComponent->CreateAndSetMaterialInstanceDynamic(SlotIndex);
	if (IsValid(WeaponMaterialInstanceDynamic) == false) return;
	
	WeaponMaterialInstanceDynamic->SetVectorParameterValue(ColorParameterName, Color);
}

UObject* UNF_PlayerVisualMeshCustomizedComponent::GetNF_PlayerData(ENF_PlayerDataType DataType)
{
	auto* NF_Player = GetOwner<ANF_Player>();
	if (IsValid(NF_Player) == false) return nullptr;
	
	auto* NF_PlayerState = NF_Player->GetPlayerState<ANF_PlayerState>();
	if (IsValid(NF_PlayerState) == false) return nullptr;
	
	if (DataType == ENF_PlayerDataType::NF_Player) return NF_Player;
	
	if (DataType == ENF_PlayerDataType::NF_PlayerState) return NF_PlayerState;
	
	if (DataType == ENF_PlayerDataType::NF_PlayerDataAsset) return NF_PlayerState->NF_PlayerDataAsset;
	
	return nullptr;
}
