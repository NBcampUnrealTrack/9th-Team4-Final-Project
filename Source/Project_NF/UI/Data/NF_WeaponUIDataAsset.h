#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GamePlay/Combat/Weapons/NF_WeaponTypes.h"
#include "NF_WeaponUIDataAsset.generated.h"

class UTexture2D;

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
	float LowAmmoThreshold = 0.3f;

	// 무기 종류별 HUD 실루엣. 등록되지 않은 종류는 실루엣을 숨긴다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Silhouette")
	TMap<ENF_WeaponType, TObjectPtr<UTexture2D>> WeaponSilhouettes;
};
