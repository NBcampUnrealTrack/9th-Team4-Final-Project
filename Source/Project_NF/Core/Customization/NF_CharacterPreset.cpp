#include "Core/Customization/NF_CharacterPreset.h"

#include "Core/Customization/NF_CharacterPresetSettings.h"
#include "Player/Data/NF_CustomVisualMeshDataAsset.h"
#include "Player/Data/NF_CustomVisualMeshType.h"
#include "Player/Data/NF_PlayerCosmeticDataAsset.h"

int32 NF_CharacterPreset::Wrap(const int32 Index)
{
	return ((Index % Count) + Count) % Count;
}

ENF_CustomVisualMeshType NF_CharacterPreset::GetVisualMeshType(const int32 Index)
{
	// UNF_PlayerVisualMeshCustomizedComponent::TryChangeVisualMesh와 같은 대응.
	switch (Index)
	{
	case 1: return ENF_CustomVisualMeshType::Girl_02;
	case 2: return ENF_CustomVisualMeshType::Girl_03;
	case 3: return ENF_CustomVisualMeshType::Girl_04;
	case 4: return ENF_CustomVisualMeshType::Boy_01;
	case 5: return ENF_CustomVisualMeshType::Boy_02;
	case 6: return ENF_CustomVisualMeshType::Boy_03;
	case 7: return ENF_CustomVisualMeshType::Boy_04;
	case 0:
	default: return ENF_CustomVisualMeshType::Girl_01;
	}
}

UNF_CustomVisualMeshDataAsset* NF_CharacterPreset::FindVisualMeshData(const int32 Index)
{
	const UNF_CharacterPresetSettings* Settings = GetDefault<UNF_CharacterPresetSettings>();
	const UNF_PlayerCosmeticDataAsset* Cosmetic = Settings ? Settings->CosmeticDataAsset.LoadSynchronous() : nullptr;
	return IsValid(Cosmetic) ? Cosmetic->CustomVisualMeshMap.FindRef(GetVisualMeshType(Index)) : nullptr;
}
