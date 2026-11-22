
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_PlayerVisualMeshCustomizedComponent.generated.h"


enum class ENF_CustomVisualMeshType : uint8;
class UNF_CustomVisualMeshDataAsset;
class UNF_PlayerCosmeticDataAsset;
enum class ENF_PlayerDataType : uint8;
class ANF_PlayerState;
class UNF_WeaponTeamColorDataAsset;
class UStaticMeshComponent;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_PlayerVisualMeshCustomizedComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_PlayerVisualMeshCustomizedComponent();
	
	void TryChangeVisualMesh(int32 Index);
	
	void ApplyTeamColor();
	
	//추가: 용검·검 VFX 팀 색 (SwordTeamColorData의 TeamColorMap → 없으면 옷 TeamColorMap). 색이 없으면 false → VFX는 원래 색 유지
	UFUNCTION(BlueprintPure, Category = "NF_Cosmetic")
	bool GetSwordTeamColor(FLinearColor& OutSwordTeamColor) const;
	
	
protected:
	virtual void BeginPlay() override;
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF_Cosmetic")
	TObjectPtr<UNF_PlayerCosmeticDataAsset> NF_PlayerCosmeticDataAsset;
	
	UPROPERTY(ReplicatedUsing = OnRep_CurrentCustomVisualMeshDataAsset)
	TObjectPtr<UNF_CustomVisualMeshDataAsset> CurrentCustomVisualMeshDataAsset;
	
	UFUNCTION(Server, Reliable)
	void ServerRPC_TryChangeVisualMesh(ENF_CustomVisualMeshType VisualMeshType);
	
	UFUNCTION()
	void OnRep_CurrentCustomVisualMeshDataAsset();
	
	void ApplyCustomVisualMesh();
	
private:
	UObject* GetNF_PlayerData(ENF_PlayerDataType DataType);
	
	//추가: 용검에 SwordTeamColorData 적용
	void ApplySwordTeamColor();
	
	//추가: 무기 데이터대로 메쉬 교체 + 지정한 슬롯·파라미터에 팀 색 적용 (단도 등 다른 무기도 같은 함수 사용)
	void ApplyWeaponTeamColor(UStaticMeshComponent* WeaponMeshComponent, const UNF_WeaponTeamColorDataAsset* WeaponTeamColorData);
	
	//추가: 무기 데이터의 팀 색 → 없으면 옷 팀 색. 둘 다 없으면 false
	bool GetWeaponTeamColor(const UNF_WeaponTeamColorDataAsset* WeaponTeamColorData, FLinearColor& OutWeaponTeamColor) const;
	
	//추가: 한 슬롯의 MID에 색 설정
	void SetWeaponMaterialColor(UStaticMeshComponent* WeaponMeshComponent, int32 SlotIndex, FName ColorParameterName, const FLinearColor& Color);
	
	FName ClothesSlotName = "MAT_CLOTHES";
	FName TeamColorParameterName = "TeamColor";

};
