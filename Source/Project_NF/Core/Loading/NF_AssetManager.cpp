#include "Core/Loading/NF_AssetManager.h"

#include "Common/Data/DataAsset/NF_PhaseAssetSetDataAsset.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Actor.h"

UNF_AssetManager& UNF_AssetManager::Get()
{
    return *CastChecked<UNF_AssetManager>(&UAssetManager::Get());
}

FPrimaryAssetId UNF_AssetManager::GetPhaseAssetId(ENF_MatchPhase Phase)
{
    if (Phase == ENF_MatchPhase::Boss)
    {
        return FPrimaryAssetId(FPrimaryAssetType(TEXT("NF_PhaseAssetSet")),FName(TEXT("DA_BossAssetSetDataAsset")));
    }
    if (Phase == ENF_MatchPhase::Farming)
    {
        return FPrimaryAssetId(FPrimaryAssetType(TEXT("NF_PhaseAssetSet")),FName(TEXT("DA_FarmingAssetSetDataAsset")));
    }
    return FPrimaryAssetId();
}

void UNF_AssetManager::LoadServerPhaseAssets(ENF_MatchPhase Phase,FNF_OnPhaseAssetsLoaded OnComplete)
{
    const FPrimaryAssetId AssetId = GetPhaseAssetId(Phase);

    if (!AssetId.IsValid())
    {
        OnComplete.ExecuteIfBound(TEXT("해당 페이즈에 연결된 DA가 없습니다."));
        return;
    }

    if (!GetPrimaryAssetPath(AssetId).IsValid())
    {
        OnComplete.ExecuteIfBound(FString::Printf(TEXT("Asset Manager에 등록되지 않은 DA입니다. %s"),*AssetId.ToString()));
        return;
    }

    const TArray<FName> Bundles = { FName(TEXT("Server")) };

    LoadPrimaryAsset(
        AssetId,Bundles,FStreamableDelegate::CreateUObject(
            this,&ThisClass::HandlePhaseAssetsLoaded,AssetId,OnComplete));
}

const UNF_PhaseAssetSetDataAsset* UNF_AssetManager::GetLoadedPhaseAssetSetDataAsset(ENF_MatchPhase Phase) const
{
    const FPrimaryAssetId AssetId = GetPhaseAssetId(Phase);
    if (!AssetId.IsValid()){return nullptr;}

    return Cast<UNF_PhaseAssetSetDataAsset>(GetPrimaryAssetObject(AssetId));
}

void UNF_AssetManager::HandlePhaseAssetsLoaded(FPrimaryAssetId AssetId,FNF_OnPhaseAssetsLoaded OnComplete)
{
    const auto* AssetSet = Cast<UNF_PhaseAssetSetDataAsset>(GetPrimaryAssetObject(AssetId));

    if (!::IsValid(AssetSet))
    {
        OnComplete.ExecuteIfBound(FString::Printf(TEXT("페이즈 DA 로드 실패. %s"), *AssetId.ToString()));
        return;
    }

    for (const TSoftObjectPtr<UObject>& Asset : AssetSet->RequiredServerAssets)
    {
        if (!Asset.IsValid())
        {
            OnComplete.ExecuteIfBound(
                FString::Printf(
                    TEXT("%s의 서버 에셋 로드 실패. %s"),*AssetId.ToString(),*Asset.ToSoftObjectPath().ToString()));
            return;
        }
    }

    for (const TSoftClassPtr<AActor>& ActorClass : AssetSet->RequiredServerActorClasses)
    {
        if (!ActorClass.IsValid())
        {
            OnComplete.ExecuteIfBound(
                FString::Printf(
                TEXT("%s의 액터 클래스 로드 실패. %s"),*AssetId.ToString(),*ActorClass.ToSoftObjectPath().ToString()));
            return;
        }
    }

    OnComplete.ExecuteIfBound(FString());
}
