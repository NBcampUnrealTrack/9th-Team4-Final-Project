#include "UI/ViewModel/Status/NF_TeamDiamondViewModel.h"

#include "Player/Data/DataAsset/NF_PlayerCosmeticDataAsset.h"
#include "Player/State/NF_PlayerState.h"
#include "GamePlay/Minimap/NF_MinimapSettings.h"

void UNF_TeamDiamondViewModel::SetTargetPlayerState(ANF_PlayerState* NewPlayerState)
{
	// 이전 PlayerState가 파괴된 경우에도 기존 색을 투명하게 되돌린다.
	if (TargetPlayerState.Get() == NewPlayerState && !TargetPlayerState.IsStale()) return;

	if (ANF_PlayerState* PreviousState = TargetPlayerState.Get())
	{
		PreviousState->OnTeamIDChanged.RemoveAll(this);
	}

	TargetPlayerState = NewPlayerState;

	if (IsValid(NewPlayerState))
	{
		if (!IsValid(ColorDataAsset))
		{
			const UNF_MinimapSettings* Settings = GetDefault<UNF_MinimapSettings>();
			ColorDataAsset = Settings->TeamColorDataAsset.LoadSynchronous();
		}

		NewPlayerState->OnTeamIDChanged.AddUObject(this, &ThisClass::RefreshColor);
	}

	RefreshColor();
}

void UNF_TeamDiamondViewModel::SetTeamId(int32 InTeamId)
{
	SetTargetPlayerState(nullptr);
	if (!IsValid(ColorDataAsset))
	{
		ColorDataAsset = GetDefault<UNF_MinimapSettings>()->TeamColorDataAsset.LoadSynchronous();
	}

	const FLinearColor* TeamColor = IsValid(ColorDataAsset) ? ColorDataAsset->TeamColorMap.Find(InTeamId) : nullptr;
	UE_MVVM_SET_PROPERTY_VALUE(DiamondColor, TeamColor ? *TeamColor : FLinearColor::Transparent);
}

void UNF_TeamDiamondViewModel::RefreshColor()
{
	FLinearColor NewColor = FLinearColor::Transparent;
	const ANF_PlayerState* PlayerState = TargetPlayerState.Get();

	if (IsValid(PlayerState) && IsValid(ColorDataAsset))
	{
		const int32 TeamID = PlayerState->GetNFTeamID();

		if (TeamID >= 1)
		{
			if (const FLinearColor* TeamColor = ColorDataAsset->TeamColorMap.Find(TeamID)) {NewColor = *TeamColor;}
		}
	}

	UE_MVVM_SET_PROPERTY_VALUE(DiamondColor, NewColor);
}