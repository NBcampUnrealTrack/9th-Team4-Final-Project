#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_PreloadManifest.generated.h"

/**
 * 한 로딩 범위에서 미리 로드할 에셋 목록.
 * Soft 참조만 담으므로 매니페스트 자체는 가볍다. 범위별로 하나씩 만들어
 * Project Settings > NF Asset Loading 에 지정한다.
 */
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_PreloadManifest : public UDataAsset
{
	GENERATED_BODY()

public:
	// 메시, 텍스처, 사운드, DataTable, StateTree, Niagara 등 일반 에셋
	UPROPERTY(EditAnywhere, Category = "Preload", meta = (AllowAbstract = "true"))
	TArray<TSoftObjectPtr<UObject>> Assets;

	// 블루프린트 클래스(BP 액터, GA/GE, GameplayCue 노티파이 등)
	UPROPERTY(EditAnywhere, Category = "Preload", meta = (AllowAbstract = "true"))
	TArray<TSoftClassPtr<UObject>> Classes;

	void GatherPaths(TArray<FSoftObjectPath>& OutPaths) const
	{
		OutPaths.Reserve(OutPaths.Num() + Assets.Num() + Classes.Num());
		for (const TSoftObjectPtr<UObject>& Asset : Assets)
		{
			if (!Asset.IsNull())
			{
				OutPaths.AddUnique(Asset.ToSoftObjectPath());
			}
		}
		for (const TSoftClassPtr<UObject>& Class : Classes)
		{
			if (!Class.IsNull())
			{
				OutPaths.AddUnique(Class.ToSoftObjectPath());
			}
		}
	}
};
