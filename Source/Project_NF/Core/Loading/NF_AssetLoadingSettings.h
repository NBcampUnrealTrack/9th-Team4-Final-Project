#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NF_AssetLoadingSettings.generated.h"

class UNF_PreloadManifest;
class UUserWidget;

/** Project Settings > Game > NF Asset Loading */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "NF Asset Loading"))
class PROJECT_NF_API UNF_AssetLoadingSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// 비어 있으면 해당 범위는 즉시 완료로 처리된다.
	UPROPERTY(Config, EditAnywhere, Category = "Manifests")
	TSoftObjectPtr<UNF_PreloadManifest> GlobalManifest;

	UPROPERTY(Config, EditAnywhere, Category = "Manifests")
	TSoftObjectPtr<UNF_PreloadManifest> MatchManifest;

	UPROPERTY(Config, EditAnywhere, Category = "Manifests")
	TSoftObjectPtr<UNF_PreloadManifest> BossManifest;

	// 매치 맵에서 서버 Waiting 페이즈가 클라이언트 로딩 완료 보고를 기다릴지 여부.
	UPROPERTY(Config, EditAnywhere, Category = "Match")
	bool bRequireClientLoadComplete = true;

	// 맵 로드 이후 로딩 화면에 사용할 위젯. 비어 있으면 기본 Slate 화면 사용.
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen")
	TSoftClassPtr<UUserWidget> LoadingScreenWidgetClass;

	// 로딩 화면이 어떤 이유로든 닫히지 않을 때 강제로 닫는 시간(초).
	UPROPERTY(Config, EditAnywhere, Category = "Loading Screen", meta = (ClampMin = "5.0"))
	float LoadingScreenSafetyTimeout = 120.0f;

	TSoftObjectPtr<UNF_PreloadManifest> GetManifestForScope(FName ScopeName) const;
};
