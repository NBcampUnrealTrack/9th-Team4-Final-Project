#pragma once

#include "CoreMinimal.h"
#include "Common/Data/Interface/NF_InteractionInterface.h"
#include "Common/Data/Interface/NF_InteractionUIPopUpInterface.h"
#include "GameFramework/Actor.h"
#include "Common/Data/Enum/NF_BuildShopType.h"
#include "NF_BuildShopZone.generated.h"

class UBoxComponent;
class UNF_InteractionPopUpComponent;
class UNF_BuildRulesDataAsset;
//민웅 추가
class UUserWidget;
class UWidgetComponent;
class UNF_BaseMarkerDataAsset;
//민웅 추가 끝


/** Place at spawn/base or field shops. Area eligibility is checked again on the server. */
UCLASS()
class PROJECT_NF_API ANF_BuildShopZone : public AActor, public INF_InteractionInterface, public INF_InteractionUIPopUpInterface
{
	GENERATED_BODY()

public:
	ANF_BuildShopZone();

	UFUNCTION(BlueprintPure, Category = "NF|BuildShop")
	UNF_BuildRulesDataAsset* GetRules() const { return Rules; }

	/** 최초 빌드 기본 적용: 거리와 세션 없이 팀·페이즈 접근 정책을 확인한다. */
	bool CanProvideFallbackBuild(AActor* PlayerActor) const;

	/** 서버 초기 설정용. 이미 지정된 규칙 교체는 허용하지 않는다. */
	bool ConfigureRules(UNF_BuildRulesDataAsset* InRules);
	virtual void NF_Interaction(const APlayerController* InteractedController) override;
	virtual void ShowInteractionPopUp(APlayerController* ViewingController, bool bShow) override;

	UFUNCTION(BlueprintPure, Category = "NF|BuildShop")
	bool CanBuild(AActor* PlayerActor) const;

	/** @Owner: 황준현 | 2026-10-15. 사용 권한과 별개로 실제 거리 범위만 검사한다. */
	UFUNCTION(BlueprintPure, Category = "NF|BuildShop")
	bool IsActorInRange(AActor* PlayerActor) const;

	/** Team ownership and match phase restrictions belong to their respective systems. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|BuildShop")
	bool IsPlayerAllowed(AActor* PlayerActor) const;
	virtual bool IsPlayerAllowed_Implementation(AActor* PlayerActor) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|BuildShop")
	void SetShopEnabled(bool bEnabled);

protected:
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Rules, Category = "NF|BuildShop")
	TObjectPtr<UNF_BuildRulesDataAsset> Rules;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BuildShop")
	TObjectPtr<UBoxComponent> BuildArea;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|InteractionPopUp")
	TObjectPtr<UNF_InteractionPopUpComponent> NF_InteractionPopUpComponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "NF|BuildShop")
	bool bShopEnabled = true;

	/** Measured from the player to this actor. Interaction trace collision is separate from authorization. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|BuildShop", meta = (ClampMin = "0"))
	float InteractionDistance = 300.f;

	// @Owner: 황준현 | 2026-10-19
	// Core의 페이즈별 상점 접근 정책에 전달할 상점 종류.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|BuildShop")
	ENF_BuildShopType ShopType = ENF_BuildShopType::None;

	// @Owner: 황준현 | 2026-10-19
	// TeamBase 상점 소유 팀. INDEX_NONE이면 사용을 허용하지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|BuildShop")
	int32 OwnerTeamId = INDEX_NONE;

private:
	UFUNCTION()
	void OnRep_Rules();

	bool HasBuildAccess(AActor* PlayerActor) const;
	
	
	//민웅 추가
#pragma region BaseMarker

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|BuildShop|Marker")
	TObjectPtr<UWidgetComponent> BaseMarkerComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|BuildShop|Marker")
	TObjectPtr<UNF_BaseMarkerDataAsset> BaseMarkerDataAsset;

	UFUNCTION(BlueprintImplementableEvent, Category = "NF|BuildShop|Marker")
	void InitializeBaseMarkerView(UUserWidget* MarkerWidget, int32 TeamId);

private:
	void InitializeBaseMarker();
	
#pragma endregion
	//민웅 추가 끝
};
