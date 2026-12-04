#pragma once

#include "CoreMinimal.h"
#include "NF_ConsumableUseVisual.generated.h"

class UNiagaraSystem;

USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_ConsumableUseVisual
{
	GENERATED_BODY()
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Consumable|Visual")
	TObjectPtr<UNiagaraSystem> NiagaraSystem;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Consumable|Visual")
	FName MeshName = TEXT("VisualMesh");
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Consumable|Visual")
	FName SocketName = NAME_None;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Consumable|Visual", meta = (Units = "cm"))
	FVector LocationOffset = FVector::ZeroVector;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Consumable|Visual")
	FRotator RotationOffset = FRotator::ZeroRotator;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Consumable|Visual")
	FVector Scale = FVector::OneVector;
	// Once 이펙트는 완료되면 자동 제거. 반복형도 이 시간 뒤에는 강제로 제거한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Consumable|Visual", meta = (ClampMin = "0.1", Units = "s"))
	float MaxLifetime = 5.f;
};
