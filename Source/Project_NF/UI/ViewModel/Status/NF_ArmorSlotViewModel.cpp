#include "UI/ViewModel/Status/NF_ArmorSlotViewModel.h"

#include "Engine/Texture2D.h"
#include "GamePlay/Combat/Armor/NF_ArmorComponent.h"
#include "UI/Data/NF_ArmorUIDataAsset.h"

void UNF_ArmorSlotViewModel::SetUIData(UNF_ArmorUIDataAsset* NewData)
{
	if (!IsValid(NewData))
	{
		UE_LOG(LogTemp, Error, TEXT("[NF HUD] ArmorSlot SetUIData에 유효한 NF_ArmorUIDataAsset이 필요합니다."));
		return;
	}

	ArmorUIData = NewData;
	RefreshArmorSlots();
}

void UNF_ArmorSlotViewModel::OnInitializeViewModel()
{
	Super::OnInitializeViewModel();
	BindArmorComponent();
}

void UNF_ArmorSlotViewModel::OnViewModelContextChanged()
{
	Super::OnViewModelContextChanged();
	BindArmorComponent();
}

void UNF_ArmorSlotViewModel::OnDeinitializeViewModel()
{
	UnbindArmorComponent();
	Super::OnDeinitializeViewModel();
}

void UNF_ArmorSlotViewModel::BindArmorComponent()
{
	UNF_ArmorComponent* NewComponent = GetViewModelContext().ArmorComponent.Get();

	// 같은 유효한 컴포넌트면 기존 구독을 유지한다.
	if (IsValid(NewComponent) && BoundArmorComponent.Get() == NewComponent)
	{
		return;
	}

	UnbindArmorComponent();
	if (IsValid(NewComponent))
	{
		BoundArmorComponent = NewComponent;
		NewComponent->OnEquippedArmorChanged.AddUObject(this, &ThisClass::HandleEquippedArmorChanged);
	}

	// HUD 생성 전에 이미 장착된 방어구도 현재값으로 복원한다.
	RefreshArmorSlots();
}

void UNF_ArmorSlotViewModel::UnbindArmorComponent()
{
	if (UNF_ArmorComponent* Component = BoundArmorComponent.Get())
	{
		Component->OnEquippedArmorChanged.RemoveAll(this);
	}

	BoundArmorComponent.Reset();
}

void UNF_ArmorSlotViewModel::HandleEquippedArmorChanged()
{
	RefreshArmorSlots();
}

void UNF_ArmorSlotViewModel::RefreshArmorSlots()
{
	const UNF_ArmorComponent* Component = BoundArmorComponent.Get();
	const bool bNewHead = IsValid(Component) && Component->GetEquippedArmor(ENF_ArmorSlot::HeadArmor) != nullptr;
	const bool bNewBody = IsValid(Component) && Component->GetEquippedArmor(ENF_ArmorSlot::BodyArmor) != nullptr;
	const bool bNewLeg = IsValid(Component) && Component->GetEquippedArmor(ENF_ArmorSlot::LegArmor) != nullptr;

	UE_MVVM_SET_PROPERTY_VALUE(bHeadEquipped, bNewHead);
	UE_MVVM_SET_PROPERTY_VALUE(bBodyEquipped, bNewBody);
	UE_MVVM_SET_PROPERTY_VALUE(bLegEquipped, bNewLeg);

	UE_MVVM_SET_PROPERTY_VALUE(HeadSlotTexture, GetSlotTexture(bNewHead, ENF_ArmorSlot::HeadArmor));
	UE_MVVM_SET_PROPERTY_VALUE(BodySlotTexture, GetSlotTexture(bNewBody, ENF_ArmorSlot::BodyArmor));
	UE_MVVM_SET_PROPERTY_VALUE(LegSlotTexture, GetSlotTexture(bNewLeg, ENF_ArmorSlot::LegArmor));
}

UTexture2D* UNF_ArmorSlotViewModel::GetSlotTexture(bool bEquipped, ENF_ArmorSlot Slot) const
{
	if (!IsValid(ArmorUIData))
	{
		return nullptr;
	}

	if (bEquipped)
	{
		if (const TObjectPtr<UTexture2D>* Found = ArmorUIData->EquippedSlotTextures.Find(Slot))
		{
			if (IsValid(Found->Get()))
			{
				return Found->Get();
			}
		}
	}

	return ArmorUIData->EmptySlotTexture.Get();
}
