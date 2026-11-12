#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"

#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"

bool UNF_WeaponDataAsset::GetBuildItemData_Implementation(FNF_BuildItemData& OutData) const
{
	OutData = FNF_BuildItemData();
	if (ItemType != ENF_ItemType::Weapon || Cost < 0 || !WeaponClass ||
		WeaponClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return false;
	}

	OutData.ItemType = ItemType;
	OutData.Cost = Cost;
	OutData.WeaponClass = WeaponClass;
	return true;
}

void UNF_WeaponDataAsset::GetBuildItemStatLines(TArray<FText>& OutLines) const
{
	const FText DamageText = FText::AsNumber(Damage);
	OutLines.Add(ProjectilesPerShot > 1
		? FText::Format(FText::FromString(TEXT("피해량 {0} x {1}")), DamageText, FText::AsNumber(ProjectilesPerShot))
		: FText::Format(FText::FromString(TEXT("피해량 {0}")), DamageText));
	FNumberFormattingOptions Rounded;
	Rounded.SetMaximumFractionalDigits(0);
	OutLines.Add(FText::Format(FText::FromString(TEXT("연사 속도 분당 {0}발")), FText::AsNumber(RoundsPerMinute, &Rounded)));
	OutLines.Add(FText::Format(FText::FromString(TEXT("탄창 {0}발")), FText::AsNumber(MagazineSize)));
	if (FireMode == ENF_FireMode::Automatic)
	{
		OutLines.Add(FText::FromString(TEXT("자동 사격")));
	}
	else if (FireMode == ENF_FireMode::SemiAutomatic)
	{
		OutLines.Add(FText::FromString(TEXT("단발 사격")));
	}
}

void UNF_WeaponDataAsset::GetBuildItemStatLines(TArray<FText>& OutLines) const
{
	const FText DamageText = FText::AsNumber(Damage);
	OutLines.Add(ProjectilesPerShot > 1
		? FText::Format(FText::FromString(TEXT("피해량 {0} x {1}")), DamageText, FText::AsNumber(ProjectilesPerShot))
		: FText::Format(FText::FromString(TEXT("피해량 {0}")), DamageText));

	FNumberFormattingOptions Rounded;
	Rounded.SetMaximumFractionalDigits(0);
	OutLines.Add(FText::Format(FText::FromString(TEXT("연사 속도 분당 {0}발")), FText::AsNumber(RoundsPerMinute, &Rounded)));
	OutLines.Add(FText::Format(FText::FromString(TEXT("탄창 {0}발")), FText::AsNumber(MagazineSize)));

	if (FireMode == ENF_FireMode::Automatic)
	{
		OutLines.Add(FText::FromString(TEXT("자동 사격")));
	}
	else if (FireMode == ENF_FireMode::SemiAutomatic)
	{
		OutLines.Add(FText::FromString(TEXT("단발 사격")));
	}
}
