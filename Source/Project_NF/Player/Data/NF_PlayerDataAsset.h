#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_PlayerDataAsset.generated.h"

enum class ENF_CustomVisualMeshType : uint8;
class UNF_CustomVisualMeshDataAsset;
class UGameplayAbility;
class UGameplayEffect;
class UAnimMontage; 
class UDataTable;
/**
 * 
 */
UCLASS()
class PROJECT_NF_API UNF_PlayerDataAsset : public UDataAsset
{
	GENERATED_BODY()
	
public:
	UNF_PlayerDataAsset();
	
	UPROPERTY(EditAnywhere, Category = "Test")
	bool bIsTest = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Interact" , DisplayName = "InteractionRange (상호작용 범위)")
	float InteractionRange = 300.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Downed", DisplayName = "DownedCrawlSpeed (기절 중 기어가기 최대 속도)", meta = (ClampMin = "0.0"))
	float DownedCrawlSpeed = 100.0f;
	
	
	UPROPERTY(EditAnywhere, Category = "Weapon|Spec", DisplayName = "MeleeTraceRadius (근접공격 폭 범위)")
	float MeleeTraceRadius = 20.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName GunKeepSocket = "GunKeepSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName MeleeKeepSocket = "MeleeKeepSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName MeleeAttackSocket = "MeleeAttackSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName MeleeSocket_Start = "MeleeSocket_Start";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName MeleeSocket_End = "MeleeSocket_End";
	
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> MeleeAttackMontage;
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> DeathMontage;
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> DownedMontage;
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> HitReact_01;
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> HitReact_02;
	
	
	UPROPERTY(EditAnywhere, Category = "GAS|PayLoad", DisplayName = "MeleeAttackDamage(양수)")
	float MeleeAttackDamage = 10.0f;
	
	UPROPERTY(EditAnywhere, Category = "GAS|PayLoad", DisplayName = "InComingEXPAmount(양수)")
	float ExpByPlayerKill = 80.0f;
	
	UPROPERTY(EditAnywhere, Category = "GAS|PayLoad", DisplayName = "ShieldRecoveryAmount(양수)")
	float ShieldRecoveryAmount = 0.05f;
	
	UPROPERTY(EditAnywhere, Category = "GAS|PayLoad", DisplayName = "ShieldRecoveryBlockedDuration(양수)")
	float ShieldRecoveryBlockedDuration = 5.0f;
	
	UPROPERTY(EditAnywhere, Category = "GAS|PayLoad", DisplayName = "DownedHealthDecreaseAmount(양수)")
	float DownedHPDecreaseAmount = 0.03f;
	
	
	UPROPERTY(EditDefaultsOnly, Category = "PlayerState|GA_Class", DisplayName = "GameplayAbility (Play 전 적용 될 GA_Class)")
	TArray<TSubclassOf<UGameplayAbility>> NF_GameplayAbility_Array;
	
	UPROPERTY(EditAnywhere, Category = "PlayerState|Player_Level")
	TObjectPtr<UDataTable> PlayerLevelDataTable;
};
