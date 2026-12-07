#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NF_MinimapSettings.generated.h"

class UNF_MinimapRevealDataAsset;
class UNF_PlayerCosmeticDataAsset;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Minimap"))
class PROJECT_NF_API UNF_MinimapSettings : public UDeveloperSettings
{
	GENERATED_BODY()
public:
	UNF_MinimapSettings();
	// A single project-wide asset, read by server registries when initialized.
	// Leaving it empty preserves the native defaults: proximity 2000 cm + camera detection.
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Detection")
	TSoftObjectPtr<UNF_MinimapRevealDataAsset> RevealDataAsset;
	// Uses the same TeamColorMap as character clothes. Unassigned teams retain widget colors.
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Appearance")
	TSoftObjectPtr<UNF_PlayerCosmeticDataAsset> TeamColorDataAsset;
};
