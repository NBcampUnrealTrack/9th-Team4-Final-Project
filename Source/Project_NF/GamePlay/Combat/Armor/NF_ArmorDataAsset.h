#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GamePlay/Combat/Armor/NF_ArmorTypes.h"
#include "Data/Enum/NF_ItemTypes.h"
#include "GamePlay/BuildSystem/Core/NF_BuildTypesInterface.h"
#include "NF_ArmorDataAsset.generated.h"

UCLASS()
class PROJECT_NF_API UNF_ArmorDataAsset : public UDataAsset, public INF_BuildItemSource
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Armor|Build")
	TSubclassOf<ANF_ArmorBase> ArmorClass;

	virtual bool GetBuildItemData_Implementation(FNF_BuildItemData& OutData) const override;
	
	// 빌드 상점 툴팁에 표시할 설명. 수치는 아래 값에서 자동으로 표시되므로 적지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI", meta=(MultiLine=true))
	FText Description;
	
	virtual FText GetBuildItemDescription() const override { return Description; }
	virtual void GetBuildItemStatLines(TArray<FText>& OutLines) const override;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	int32 Cost = 0;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	ENF_ItemType ItemType = ENF_ItemType::Armor;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Armor")
	ENF_ArmorSlot ArmorSlot = ENF_ArmorSlot::None;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Armor")
	float BaseDefence = 0.f;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Armor")
	float AdditionalDefence = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance")
	TObjectPtr<class UStaticMesh> ArmorMesh;
};
