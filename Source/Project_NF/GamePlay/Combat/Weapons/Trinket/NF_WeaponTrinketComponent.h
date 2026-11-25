#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketTypes.h"
#include "NF_WeaponTrinketComponent.generated.h"

class ANF_WeaponBase;
class UNF_WeaponComponent;
class UNF_TrinketConfigDataAsset;
class UNF_TrinketDataAsset;
class UMeshComponent;
class APawn;
class AController;

// 장착 중인 총기의 소켓에 외형 전용 악세사리 메시를 매단다.
// 선택값만 복제하고, 메시는 각 클라이언트가 로컬로 만든다(데디 서버는 만들지 않음).
// 메시는 무기 액터 소유로 생성되므로 무기가 파괴되면 함께 정리되고, 스코프 숨김 대상에도 포함된다.
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_WeaponTrinketComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_WeaponTrinketComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// 로컬 소유 플레이어가 호출한다. 서버가 검증한 값만 반영된다.
	UFUNCTION(BlueprintCallable, Category="Trinket")
	void RequestSetSelections(const TArray<FNF_TrinketSelection>& NewSelections);

	UFUNCTION(BlueprintPure, Category="Trinket")
	const TArray<FNF_TrinketSelection>& GetSelections() const { return Selections; }

	UFUNCTION(BlueprintPure, Category="Trinket")
	UNF_TrinketDataAsset* FindTrinketForWeaponType(ENF_WeaponType WeaponType) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// 비워 두면 프로젝트 설정(NF Trinket)의 TrinketConfig를 쓴다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trinket")
	TObjectPtr<UNF_TrinketConfigDataAsset> Config;

	// BeginPlay에서 정해진 실제 사용 Config.
	UPROPERTY(Transient)
	TObjectPtr<UNF_TrinketConfigDataAsset> ActiveConfig;

	UPROPERTY(ReplicatedUsing=OnRep_Selections, VisibleInstanceOnly, BlueprintReadOnly, Category="Trinket")
	TArray<FNF_TrinketSelection> Selections;

private:
	UFUNCTION()
	void OnRep_Selections();

	UFUNCTION(Server, Reliable)
	void ServerSetSelections(const TArray<FNF_TrinketSelection>& NewSelections);

	UFUNCTION()
	void OnPawnControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

	// 새 Pawn(리스폰 포함)마다 로컬 선택값을 서버로 다시 보낸다.
	void SendLocalSelections();

	void HandleEquippedWeaponChanged(ANF_WeaponBase* NewWeapon);
	void HandleWeaponDataChanged();
	void BindWeapon(ANF_WeaponBase* NewWeapon);

	void RefreshTrinket();
	void DestroyTrinketMesh();

	TWeakObjectPtr<UNF_WeaponComponent> WeaponComponent;
	TWeakObjectPtr<ANF_WeaponBase> BoundWeapon;
	FDelegateHandle EquippedWeaponChangedHandle;
	FDelegateHandle WeaponDataChangedHandle;

	// 무기 액터 소유. 무기가 파괴되면 함께 무효화된다. 악세사리에 따라 스태틱/스켈레탈 메시 컴포넌트.
	TWeakObjectPtr<UMeshComponent> TrinketMesh;
};
