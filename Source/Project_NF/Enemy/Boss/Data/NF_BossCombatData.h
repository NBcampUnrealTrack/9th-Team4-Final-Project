#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "NF_BossCombatData.generated.h"

/**
 * One row per boss in the boss combat tuning DataTable (select it with ANF_BossBase::BossCombatDataRowName).
 * Damage values are per hit/tick and keyed by the damage tag each pattern GA exposes (DamageDataTag),
 * so every boss lists only the damage sources its own patterns use.
 */
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_BossCombatDataRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combat")
	float MaxHealth = 10000.0f;

	/** Damage per damage tag. Missing tags fall back to the GA's own Damage value (a warning is logged). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss|Combat|Damage", meta = (Categories = "Boss.Damage"))
	TMap<FGameplayTag, float> PatternDamage;
};
