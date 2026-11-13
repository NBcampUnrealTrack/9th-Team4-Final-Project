
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_PlayerVisualMeshCustomizedComponent.generated.h"


enum class ENF_CustomVisualMeshType : uint8;
class UNF_CustomVisualMeshDataAsset;
class UNF_PlayerCosmeticDataAsset;
enum class ENF_PlayerDataType : uint8;
class ANF_PlayerState;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_PlayerVisualMeshCustomizedComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_PlayerVisualMeshCustomizedComponent();
	
	void TryChangeVisualMesh(int32 Index);
	
	void ApplyTeamColor();
	
	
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
	
	FName ClothesSlotName = "MAT_CLOTHES";
	FName TeamColorParameterName = "TeamColor";

};
