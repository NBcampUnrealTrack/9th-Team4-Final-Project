#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/NetSerialization.h"
#include "NF_PingComponent.generated.h"

class APlayerController;
class ANF_PlayerState;
class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
class UInputMappingContext;

// Owns local ping input, server validation, and owner-only delivery to teammates.
UCLASS(ClassGroup=(Player), meta=(BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_PingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_PingComponent();
	virtual void Deactivate() override;

	// Calculates the ping location internally and requests team sharing.
	// Returns false if the local request cannot be made; true does not confirm server acceptance.
	UFUNCTION(BlueprintCallable, Category = "NF|Ping")
	bool TryPing();

	UFUNCTION(BlueprintPure, Category = "NF|Ping|Minimap")
	bool GetActivePingLocation(FVector& OutLocation) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF|Ping|Minimap", meta = (ClampMin = "0.1", Units = "s"))
	float PingMarkerLifetime = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF|Ping", meta = (ClampMin = "1.0", Units = "cm"))
	float TraceDistance = 10000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF|Ping")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF|Ping|Debug", meta = (ClampMin = "0.1", Units = "s"))
	float DebugDuration = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF|Ping|Debug")
	bool bDrawDebugTrace = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "NF|Ping")
	FVector LastPingLocation = FVector::ZeroVector;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "NF|Ping")
	bool bHasLastPing = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "NF|Ping")
	bool bLastPingHit = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnUnregister() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION(Server, Reliable)
	void ServerRequestTeamPing(FVector_NetQuantize RequestedLocation);

	UFUNCTION(Client, Reliable)
	void ClientReceiveTeamPing(ANF_PlayerState* Sender, int32 TeamID, FVector_NetQuantize Location, float Lifetime);

	friend class FNF_TeamPingTest;
	double NextTeamPingTime = 0.0;

	APlayerController* GetLocalController() const;
	void RefreshInputBinding();
	void RemoveInputBinding();
	void HandlePingInput();

	TWeakObjectPtr<APlayerController> InputController;
	TWeakObjectPtr<APlayerController> LastPingController;
	double PingExpiresAt = 0.0;
	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSubsystem;
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> TemporaryMapping;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PingAction;
	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> PingInput;
};
