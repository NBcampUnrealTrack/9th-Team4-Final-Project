#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketLoadoutSubsystem.h"

#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketDataAsset.h"
#include "Kismet/GameplayStatics.h"

void UNF_TrinketLoadoutSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		SaveData = Cast<UNF_TrinketSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	}
	if (SaveData == nullptr)
	{
		SaveData = Cast<UNF_TrinketSaveGame>(UGameplayStatics::CreateSaveGameObject(UNF_TrinketSaveGame::StaticClass()));
	}
}

bool UNF_TrinketLoadoutSubsystem::HasSavedLoadout() const
{
	return SaveData != nullptr && SaveData->Selections.Num() > 0;
}

UNF_TrinketDataAsset* UNF_TrinketLoadoutSubsystem::GetTrinket(const ENF_WeaponType WeaponType) const
{
	if (SaveData == nullptr)
		return nullptr;

	const TSoftObjectPtr<UNF_TrinketDataAsset>* Found = SaveData->Selections.Find(WeaponType);
	return Found ? Found->LoadSynchronous() : nullptr;
}

void UNF_TrinketLoadoutSubsystem::SetTrinket(const ENF_WeaponType WeaponType, UNF_TrinketDataAsset* Trinket)
{
	if (SaveData == nullptr || WeaponType == ENF_WeaponType::None)
		return;

	SaveData->Selections.Add(WeaponType, Trinket);
	Save();
	OnLoadoutChanged.Broadcast(WeaponType, Trinket);
}

void UNF_TrinketLoadoutSubsystem::GetSelections(TArray<FNF_TrinketSelection>& OutSelections) const
{
	OutSelections.Reset();
	if (SaveData == nullptr)
		return;

	for (const TPair<ENF_WeaponType, TSoftObjectPtr<UNF_TrinketDataAsset>>& Pair : SaveData->Selections)
	{
		UNF_TrinketDataAsset* Trinket = Pair.Value.LoadSynchronous();
		if (IsValid(Trinket) == false)
			continue;

		FNF_TrinketSelection& Selection = OutSelections.AddDefaulted_GetRef();
		Selection.WeaponType = Pair.Key;
		Selection.Trinket = Trinket;
	}
}

bool UNF_TrinketLoadoutSubsystem::IsUnlocked(const UNF_TrinketDataAsset* Trinket) const
{
	// 도전 과제가 아직 없으므로 모두 해금 상태로 본다.
	return IsValid(Trinket);
}

void UNF_TrinketLoadoutSubsystem::Save()
{
	if (SaveData)
	{
		UGameplayStatics::SaveGameToSlot(SaveData, SlotName, 0);
	}
}
