#pragma once

#include "CoreMinimal.h"
#include "Engine/AssetManager.h"
#include "Common/Data/Enum/NF_MatchPhase.h"
#include "NF_AssetManager.generated.h"

class UNF_PhaseAssetSetDataAsset;

DECLARE_DELEGATE_OneParam(FNF_OnPhaseAssetsLoaded, const FString&);

UCLASS()
class PROJECT_NF_API UNF_AssetManager : public UAssetManager
{
	GENERATED_BODY()

public:
	static UNF_AssetManager& Get();

	void LoadServerPhaseAssets(ENF_MatchPhase Phase,FNF_OnPhaseAssetsLoaded OnComplete);
	
	const UNF_PhaseAssetSetDataAsset* GetLoadedPhaseAssetSetDataAsset(ENF_MatchPhase Phase) const;
	
private:
	static FPrimaryAssetId GetPhaseAssetId(ENF_MatchPhase Phase);

	void HandlePhaseAssetsLoaded(FPrimaryAssetId AssetId,FNF_OnPhaseAssetsLoaded OnComplete);
};