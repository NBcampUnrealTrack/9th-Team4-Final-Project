#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_PhaseAssetSetDataAsset.generated.h"

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_PhaseAssetSetDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		static const FPrimaryAssetType AssetType(TEXT("NF_PhaseAssetSet"));
		return FPrimaryAssetId(AssetType, GetFName());
	}

	UPROPERTY(EditDefaultsOnly, Category = "Phase|Server", meta = (AssetBundles = "Server"))
	TArray<TSoftObjectPtr<UObject>> RequiredServerAssets;

	UPROPERTY(EditDefaultsOnly, Category = "Phase|Server", meta = (AssetBundles = "Server"))
	TArray<TSoftClassPtr<AActor>> RequiredServerActorClasses;
};