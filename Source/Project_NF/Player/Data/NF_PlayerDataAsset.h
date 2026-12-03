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

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_PlayerDataAsset : public UDataAsset
{
	GENERATED_BODY()
	
public:
	UNF_PlayerDataAsset();
	
	UPROPERTY(EditAnywhere, Category = "Test")
	bool bIsDevTest = false;
	
	UPROPERTY(EditAnywhere, Category = "Test")
	bool bIsDebugTest = false;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Spec" , DisplayName = "Efficiency (레벨 당 피해량 효율성, 높을 수록 저효율)")
	float Efficiency  = 100.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Spec" , DisplayName = "InteractionRange (상호작용 가능 범위)")
	float InteractionRange = 300.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Spec" , DisplayName = "InteractionDotAngle (실제 상호작용 범위 각)")
	float InteractionDotAngle = 200.0f;
	
	UPROPERTY(EditAnywhere, Category = "Player|Spec", DisplayName = "AdditionalPercentSwordATK(양수)")
	float AdditionalPercentSwordATK = 50.0f;
	
	UPROPERTY(EditAnywhere, Category = "Player|Spec", DisplayName = "SwordATK(양수)")
	float SwordATK = 30.0f;
	
	UPROPERTY(EditAnywhere, Category = "Player|Spec", DisplayName = "MeleeATK(양수)")
	float MeleeATK = 5.0f;
	
	UPROPERTY(EditAnywhere, Category = "Player|Spec", DisplayName = "MeleeTraceRadius (근접공격 폭 범위)")
	float MeleeTraceRadius = 20.0f;
	
	UPROPERTY(EditAnywhere, Category = "Player|Spec", DisplayName = "SwordMeleeTraceRadius (궁 근접공격 폭 범위)")
	float SwordMeleeTraceRadius = 25.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Spec", DisplayName = "DownedCrawlSpeed (기절 중 기어가기 최대 속도)", meta = (ClampMin = "0.0"))
	float DownedCrawlSpeed = 45.0f;
	
	UPROPERTY(EditAnywhere, Category = "Player|Spec", DisplayName = "ShieldRecoveryAmount(양수)")
	float ShieldRecoveryAmount = 0.05f;
	
	UPROPERTY(EditAnywhere, Category = "Player|Spec", DisplayName = "ShieldRecoveryBlockedDuration(양수)")
	float ShieldRecoveryBlockedDuration = 8.0f;
	
	UPROPERTY(EditAnywhere, Category = "Player|Spec", DisplayName = "DownedHealthDecreaseAmount(양수)")
	float DownedHPDecreaseAmount = 0.03f;
	
	UPROPERTY(EditAnywhere, Category = "Player|Spec", DisplayName = "ActiveSkillC_Limit")
	int32 ActiveSkillC_Limit = 8;
	
	UPROPERTY(EditAnywhere, Category = "Player|Spec", DisplayName = "ActiveSkillC_Limit")
	int32 PassiveSkillB_Limit = 3;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Spec", DisplayName = "HitStopTime")
	float HitStopTime = 0.02f;
	
	
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName SkillWeaponKeepSocket = "SkillWeaponKeepSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName GrenadeAttackSocket = "GrenadeAttackSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName StickyBombAttackSocket = "StickyBombAttackSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName LaserKeepSocket = "LaserKeepSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName LaserAttackSocket = "LaserAttackSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName GunKeepSocket = "GunKeepSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName SwordKeepSocket = "SwordKeepSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName SwordAttackSocket = "SwordAttackSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName MeleeKeepSocket = "MeleeKeepSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName MeleeAttackSocket = "MeleeAttackSocket";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName MeleeSocket_Start = "MeleeSocket_Start";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName MeleeSocket_End = "MeleeSocket_End";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Socket")
	FName HitStopSocket_GC = "HitStopSocket_GC";
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player|Socket", DisplayName = "LevelUpVFXSocket (레벨업 VFX·사운드 위치 소켓)")
	FName LevelUpVFXSocket = "LevelUpVFXSocket";
	
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage", DisplayName = "SlayerAttackComboMontage (슬레이어 콤보 몽타주, 0번부터 순서대로)")
	TArray<TObjectPtr<UAnimMontage>> SlayerAttackComboMontageArray;
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> MeleeAttackMontage;
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> DeathMontage;
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage", DisplayName = "DownedDeathMontage (기절 중 사망 몽타주)")
	TObjectPtr<UAnimMontage> DownedDeathMontage;
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> DownedMontage;
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> ReviveMontage;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> HitReact_01;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> HitReact_02;
	
	UPROPERTY(EditAnywhere, Category = "GAS|GA_Montage")
	TObjectPtr<UAnimMontage> SlayerMode; // TODO 이건 정준님이 다루는 데이터어셋등으로 이관해야함
	
	
	UPROPERTY(EditDefaultsOnly, Category = "PlayerState|GA_Class", DisplayName = "GameplayAbility (Play 전 적용 될 GA_Class)")
	TArray<TSubclassOf<UGameplayAbility>> NF_GameplayAbility_Array;
	
	UPROPERTY(EditDefaultsOnly, Category = "PlayerState|GA_Class", DisplayName = "BP_NFGA_HitStop (BP 적용 용도)")
	TSubclassOf<UGameplayAbility> BP_NFGA_HitStop;
	
	UPROPERTY(EditAnywhere, Category = "PlayerState|Player_Level")
	TObjectPtr<UDataTable> PlayerLevelDataTable;
	
	UPROPERTY(EditAnywhere, Category = "PlayerState|Player_Level", DisplayName = "AssistExpPercent (어시스트가 얻을 경험치 %)")
	float AssistExpPercent = 40.0f;
	
	UPROPERTY(EditAnywhere, Category = "PlayerState|Player_Level", DisplayName = "AssistDamagePercent (어시스트가 될 기준 가해량 %)")
	float AssistDamagePercent = 25.0f;
};
