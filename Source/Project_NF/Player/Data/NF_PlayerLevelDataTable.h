#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "NF_PlayerLevelDataTable.generated.h"

USTRUCT(BlueprintType)
struct FNF_PlayerLevelDataTable : public FTableRowBase 
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float TargetExp = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float DropExpOnDeath = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AdditionalDamageToBoss = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float AdditionalDefence = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaxCost = 0;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MaxHP = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float MaxShield = 0.0f;
	

	

};
