#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_EliteAuraTransfer.generated.h"

class APawn;
class UNiagaraComponent;
class UNiagaraSystem;

UCLASS()
class PROJECT_NF_API ANF_EliteAuraTransfer : public AActor
{
	GENERATED_BODY()

public:
	ANF_EliteAuraTransfer();
	void StartTransfer(APawn& Target, UNiagaraSystem& System);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TObjectPtr<UNiagaraComponent> NiagaraComponent;

	TWeakObjectPtr<APawn> TargetPawn;
	FVector StartLocation = FVector::ZeroVector;
	FName FadeParameter;
	float InitialFadeValue = 1.0f;
	float ElapsedSeconds = 0.0f;
};
