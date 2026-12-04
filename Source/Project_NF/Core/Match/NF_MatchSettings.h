#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NF_MatchSettings.generated.h"

class UNF_MatchmakingWidget;
class UNF_LobbyStartMatchWidget;
class UNF_TrinketCustomizeWidget;

/**
 * Project Settings > Game > NF Match.
 * The dedicated match server loads MatchMap on startup (unless a map is given on its command line).
 * Steam-matched clients connect to that server, so this is the map players arrive in after matchmaking.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "NF Match"))
class PROJECT_NF_API UNF_MatchSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UNF_MatchSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Map the dedicated match server opens. Must be in Project Settings > Packaging > List of maps to include. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Match|Travel")
	TSoftObjectPtr<UWorld> MatchMap;

	/** 매칭 화면 WBP(UNF_MatchmakingWidget 자식). 비우면 C++ 기본 화면을 쓴다. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Match|UI")
	TSoftClassPtr<UNF_MatchmakingWidget> MatchmakingWidgetClass;

	/** 로비 연출 후 나오는 매칭 시작/커스터마이징 버튼 WBP(UNF_LobbyStartMatchWidget 자식). 비우면 C++ 기본 화면. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Match|UI")
	TSoftClassPtr<UNF_LobbyStartMatchWidget> LobbyStartWidgetClass;

	/** 로비 커스터마이징 화면 WBP(UNF_TrinketCustomizeWidget 자식). 비우면 C++ 기본 화면. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Match|UI")
	TSoftClassPtr<UNF_TrinketCustomizeWidget> CustomizeWidgetClass;

	/** Returns MatchMap's package name, or DevLevel (with a warning) when MatchMap is empty or the package does not exist. */
	UFUNCTION(BlueprintPure, Category = "Match|Travel")
	static FString ResolveMatchMapPackageName();

	static constexpr const TCHAR* DefaultMatchMapPackage = TEXT("/Game/ProjectNF/Dev/Level/DevLevel");
};
