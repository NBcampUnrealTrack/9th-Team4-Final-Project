#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Common/Data/Interface/NF_InteractionInterface.h"
#include "Common/Data/Interface/NF_InteractionUIPopUpInterface.h"
#include "Common/Data/Struct/NF_EscapeState.h"
#include "NF_EscapeZone.generated.h"

class APawn;
class USphereComponent;
class UStaticMeshComponent;
class UPrimitiveComponent;
class UNF_GameModeDataAsset;

UCLASS()
class PROJECT_NF_API ANF_EscapeZone : public AActor, public INF_InteractionInterface, public INF_InteractionUIPopUpInterface
{
	GENERATED_BODY()

public:
	ANF_EscapeZone();

	virtual void NF_Interaction(const APlayerController* InteractedController) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool ContainsPawn(const APawn* Pawn) const;
	void AuthoritySetZoneRadius(float NewRadius);
	float GetTeamEscapeDuration() const;
	float GetSoloEscapeDuration() const;
	void AuthoritySetProgress(const FNF_EscapeProgress& NewProgress);

	UFUNCTION(BlueprintPure, Category = "NF|Escape")
	FNF_EscapeProgress GetEscapeProgress() const;
	
	//명현 추가
	float GetZoneRadius() const { return ZoneRadius; }

protected:
	virtual void BeginPlay() override;
#if WITH_EDITOR
	virtual void PostRegisterAllComponents() override;
	virtual void OnConstruction(const FTransform& Transform) override;
#endif

	// 클라이언트 UI와 문 연출용이며 서버 판정은 여기서 처리하지 않는다.
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Escape")
	void OnEscapeProgressChanged(const FNF_EscapeProgress& NewProgress);

private:
	UPROPERTY(VisibleAnywhere, Category = "NF|Escape")
	TObjectPtr<USphereComponent> EscapeRange;

	UPROPERTY(VisibleAnywhere, Category = "NF|Escape")
	TObjectPtr<UStaticMeshComponent> RangeIndicator;

	UPROPERTY(Transient, ReplicatedUsing = OnRep_ZoneRadius)
	float ZoneRadius = 300.0f;

	UFUNCTION()
	void OnRep_ZoneRadius();

	void ApplyZoneRadius(float Radius);

#if WITH_EDITOR
	void RefreshEditorRadius();
	void HandleEditorPropertyChanged(UObject* Object, FPropertyChangedEvent& Event);
	TWeakObjectPtr<const UNF_GameModeDataAsset> PreviewSettings;
#endif

	UPROPERTY(VisibleAnywhere, Category = "NF|Escape")
	TObjectPtr<UNF_InteractionPopUpComponent> NF_InteractionPopUpComponent;
	
	UPROPERTY(EditAnywhere, Category = "NF|Escape", meta = (ClampMin = "0.1"))
	float TeamEscapeDuration = 10.0f;

	UPROPERTY(EditAnywhere, Category = "NF|Escape", meta = (ClampMin = "0.1"))
	float SoloEscapeDuration = 20.0f;

	UPROPERTY(ReplicatedUsing = OnRep_EscapeProgress)
	FNF_EscapeProgress EscapeProgress;

	UFUNCTION()
	void OnRep_EscapeProgress();

	UFUNCTION()
	void HandleRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);
};
