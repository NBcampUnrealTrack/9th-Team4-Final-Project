#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_WeaponUIDataAsset.generated.h"

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_WeaponUIDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ammo")
	FLinearColor NormalAmmoColor = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ammo")
	FLinearColor LowAmmoColor = FLinearColor(0.5f, 0.1f, 0.1f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LowAmmoThreshold = 0.1f;
};
