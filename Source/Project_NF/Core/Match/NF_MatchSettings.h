#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NF_MatchSettings.generated.h"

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

	/** Returns MatchMap's package name, or DevLevel (with a warning) when MatchMap is empty or the package does not exist. */
	UFUNCTION(BlueprintPure, Category = "Match|Travel")
	static FString ResolveMatchMapPackageName();

	static constexpr const TCHAR* DefaultMatchMapPackage = TEXT("/Game/ProjectNF/Dev/Level/DevLevel");
};
