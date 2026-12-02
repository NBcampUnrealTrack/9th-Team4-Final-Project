#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Armor/NF_ArmorTypes.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_ArmorSlotViewModel.generated.h"

class UNF_ArmorComponent;
class UNF_ArmorUIDataAsset;
class UTexture2D;

// 로컬 Pawn의 방어구 장착 상태를 구독해 HUD 아머 슬롯(머리/상체/하체)에 제공한다.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_ArmorSlotViewModel : public UNF_ViewModelBase
{
	GENERATED_BODY()

public:
	void SetUIData(UNF_ArmorUIDataAsset* NewData);

protected:
	virtual void OnInitializeViewModel() override;
	virtual void OnViewModelContextChanged() override;
	virtual void OnDeinitializeViewModel() override;

private:
	void BindArmorComponent();
	void UnbindArmorComponent();
	void HandleEquippedArmorChanged();
	void RefreshArmorSlots();
	UTexture2D* GetSlotTexture(bool bEquipped, ENF_ArmorSlot Slot) const;

	TWeakObjectPtr<UNF_ArmorComponent> BoundArmorComponent;

	UPROPERTY(Transient)
	TObjectPtr<UNF_ArmorUIDataAsset> ArmorUIData;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Armor", meta = (AllowPrivateAccess = "true"))
	bool bHeadEquipped = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Armor", meta = (AllowPrivateAccess = "true"))
	bool bBodyEquipped = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Armor", meta = (AllowPrivateAccess = "true"))
	bool bLegEquipped = false;

	// 장착 여부에 따라 장착 텍스처 또는 빈 슬롯 텍스처
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Armor", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTexture2D> HeadSlotTexture;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Armor", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTexture2D> BodySlotTexture;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|Armor", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTexture2D> LegSlotTexture;
};
