#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_TeamSpectatorComponent.generated.h"

class ANF_GameState;
class ANF_PlayerState;
class APawn;
class APlayerController;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;

UCLASS(ClassGroup = (NF), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_TeamSpectatorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_TeamSpectatorComponent();
	void BindSpectatorInput(UEnhancedInputComponent* EnhancedInput);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "NF|Spectator|Input")
	TObjectPtr<UInputMappingContext> SpectatorMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Spectator|Input")
	TObjectPtr<UInputAction> NextSpectatorAction;

	UPROPERTY(ReplicatedUsing = OnRep_CanCycleOpponents)
	bool bCanCycleOpponents = false;

	bool bWasDeadViewer = false;
	FTimerHandle RefreshTimer;

	void RefreshSpectatorView();
	void UpdateSpectatorView(bool bRequestNext);
	void SetCanCycleOpponents(bool bEnabled);
	void ApplyLocalInputContext();
	void HandleNextSpectatorInput();

	UFUNCTION()
	void OnRep_CanCycleOpponents();

	UFUNCTION(Server, Reliable)
	void ServerRequestNextSpectator();

	static APawn* GetAlivePawn(const ANF_GameState* GameState, const ANF_PlayerState* PlayerState);
	static void SetCameraTarget(APlayerController* Controller, APawn* Target);
};
