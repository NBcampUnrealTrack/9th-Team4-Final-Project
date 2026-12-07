#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "Common/Data/Interface/NF_InteractionUIPopUpInterface.h"
#include "Player/Data/NF_MeleeAttackInterface.h"
#include "GameFramework/Character.h"
#include "GamePlay/Weapons/Data/NF_WeaponDataAsset.h"
#include "Player/Data/Enum/NF_PlayerActionType.h"
#include "NF_Player.generated.h"

class UNF_TeamSignWidgetComponent;
class UNF_PlayerStatusAttribute;
class UNF_WeaponTrinketComponent;
class UNF_PingComponent;
class UNF_InteractionComponent;
struct FGameplayTag;
class UNF_DownedStatusComponent;
class UNF_PlayerCameraCosmeticComponent;
class UNF_PlayerVisualMeshCustomizedComponent;
enum class ENF_CustomVisualMeshType : uint8;
class UNF_ConsumableComponent;
class UNF_PlayerDataAsset;
class UNF_PlayerLifeComponent;
enum class ENF_WeaponType : uint8;
enum class ENF_BuildShopUIState : uint8;
enum class ENF_PlayerActionType : uint8;
class UNF_EnemyStatusWidgetComponent;
class UNF_ArmorComponent;
class UNF_WeaponComponent;
class UNF_BuildComponent;
class UNF_GASFunctionLibraryComponent;
class ANF_PlayerState;
class UMotionMatchingComponent;
class USpringArmComponent;
class UCameraComponent;

UCLASS()
class PROJECT_NF_API ANF_Player : public ACharacter, 
	public IAbilitySystemInterface, 
	public INF_MeleeAttackInterface, 
	public INF_InteractionUIPopUpInterface
{
	GENERATED_BODY()

public:
	ANF_Player(const FObjectInitializer& ObjectInitializer);
	
	virtual class UAbilitySystemComponent* GetAbilitySystemComponent() const override; 
	
	virtual UMeshComponent* NF_GetMeleeAttackMesh() override {return MeleeAttackMeshComponent;}
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	
	void OnTryAction(APlayerController* SendController, ENF_PlayerActionType ActionType);
	void OnSkillBind(APlayerController* SendController, ENF_PlayerActionType ActionType);
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF_Player|Camera")
	TObjectPtr<USpringArmComponent> SpringArmComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Player|Camera")
	TObjectPtr<UCameraComponent> CameraComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Player|Mesh")
	TObjectPtr<USkeletalMeshComponent> VisualMesh;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Player|Mesh")
	TObjectPtr<UStaticMeshComponent> MeleeAttackMeshComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Player|Mesh")
	TObjectPtr<UStaticMeshComponent> SwordMeshComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Player|Mesh")
	TObjectPtr<UStaticMeshComponent> LaserMeshComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Player|Mesh")
	TObjectPtr<UStaticMeshComponent> GrenadeMeshComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Player|Mesh")
	TObjectPtr<UStaticMeshComponent> StickyBombMeshComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Player|Cosmetic")
	TObjectPtr<UNF_PlayerVisualMeshCustomizedComponent> NF_PlayerVisualMeshCustomizedComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF_Player|Cosmetic")
	TObjectPtr<UNF_WeaponTrinketComponent > NF_WeaponTrinketComponent; 
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF_Player|Interaction")
	TObjectPtr<UNF_InteractionComponent> NF_InteractionComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF_Player|Interaction")
	TObjectPtr<UNF_PingComponent> NF_PingComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Player|UI")
	TObjectPtr<USceneComponent>  InteractionPopUpUISceneComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF_Player|UI")
	TObjectPtr<USceneComponent>  DownedHPPopUpUISceneComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF_Player|UI")
	TObjectPtr<UNF_InteractionPopUpComponent> NF_InteractionPopUpComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF_Player|Build")
	TObjectPtr<UNF_BuildComponent> NF_BuildComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF_Player|Equipment")
	TObjectPtr<UNF_WeaponComponent> NF_WeaponComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF_Player|Equipment")
	TObjectPtr<UNF_ArmorComponent> NF_ArmorComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF_Player|Item")
	TObjectPtr<UNF_ConsumableComponent> NF_ConsumableComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF_Player|Life")
	TObjectPtr<UNF_PlayerLifeComponent> NF_PlayerLifeComponent;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF_Player|Life")
	TObjectPtr<UNF_DownedStatusComponent> NF_DownedStatusComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF_Player|UI", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNF_TeamSignWidgetComponent> NF_TeamSignWidgetComponent;
	//민웅 추가
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF_Player|UI", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNF_EnemyStatusWidgetComponent> NF_EnemyStatusWidgetComponent;
	//민웅 추가 끝
	UPROPERTY(EditAnywhere, BlueprintReadWrite,ReplicatedUsing = OnRep_NF_WeaponType)
	ENF_WeaponType NF_WeaponType = ENF_WeaponType::Dagger;
	
	UFUNCTION(BlueprintCallable)
	ENF_WeaponType GetNF_WeaponType() { return NF_WeaponType; }
	void SetNF_WeaponType(ENF_WeaponType NewWeaponType) { NF_WeaponType = NewWeaponType; }
	
	UFUNCTION(BlueprintCallable)
	FName GetPreviousWeaponSocketName() { return PreviousWeaponSocketName; }
	void SetPreviousWeaponSocketName(FName WeaponSocketName) { PreviousWeaponSocketName = WeaponSocketName; }
	
	void SetPreviousWeaponMesh(UStaticMeshComponent* CurrentEquippedWeaponMesh) { PreviousWeaponMesh = CurrentEquippedWeaponMesh; }
	
	void SetPreviousWeaponType(ENF_WeaponType WeaponType) { PreviousWeaponType = WeaponType; }
	
	//외부에서 쓸 무기 교체 함수
	UFUNCTION(BlueprintCallable)
	void SwitchToSubWeapon(ENF_WeaponType SubWeaponType);
	UFUNCTION(BlueprintCallable)
	void RestorePreviousWeapon();
	
protected:
	virtual void PostInitializeComponents() override;
	
	virtual void BeginPlay() override;
	
	virtual void PossessedBy(AController* NewController) override;
	
	virtual void OnRep_PlayerState() override;
	
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF_Player|MotionMatching")
	TObjectPtr<UMotionMatchingComponent> MotionMatchingComponent;
	
	UPROPERTY(EditDefaultsOnly, Category = "NF_Player|Cosmetic")
	TObjectPtr<UNF_PlayerCameraCosmeticComponent> NF_PlayerCameraCosmeticComponent;

	
private:
	UFUNCTION()
	void OnRep_NF_WeaponType();
	
	void TryChangeVisualMesh(int32 Index);
	
	void ConfigBindDelegate();
	void ConfigData();
	
	void ConfigStatusAttribute();
	void ConfigLevelAttribute();
	
	void GainExp();
	void GainExpToKiller(ANF_PlayerState* KillerPlayerState, ANF_PlayerState* VictimPlayerState, TSubclassOf<UGameplayEffect> GE_Class, float GE_Magnitude);
	void GainExpToAssist(ANF_PlayerState* KillerPlayerState, ANF_PlayerState* VictimPlayerState, TSubclassOf<UGameplayEffect> GE_Class, float GE_Magnitude);
	
	void OnEquippedWeaponChanged(ANF_WeaponBase* NewWeapon);
	
	bool IsEquippedToMainWeapon();
	
	void RestoreSavedBuildOnPossesed();
	
	bool IsMainWeaponLocked();
	
	void ApplyTeamBaseBlockingIgnore();
	
	UPROPERTY(Replicated)
	UStaticMeshComponent* PreviousWeaponMesh;
	
	UPROPERTY(Replicated)
	FName PreviousWeaponSocketName;
	
	UPROPERTY(Replicated)
	ENF_WeaponType PreviousWeaponType = ENF_WeaponType::None;
	
	int32 TestCustomizedIndex = 0;
	int32 SkillC_Limit = 0;
	
	int32 SlayerComboIndex = 0;
	// 슬레이어 공격 중 콤보윈도우 밖에서 누른 클릭을 기억
	bool bIsSlayerComboInputBuffered = false;
	
	FName SkillWeaponKeepSocket = "SkillWeaponKeepSocket";
	FName GrenadeAttackSocket = "GrenadeAttackSocket";
	FName StickyBombAttackSocket = "StickyBombAttackSocket";
	FName LaserKeepSocket = "LaserKeepSocket";
	FName LaserAttackSocket = "LaserAttackSocket";
	FName GunKeepSocket = "GunKeepSocket";
	FName SwordKeepSocket = "SwordKeepSocket";
	FName SwordAttackSocket = "SwordAttackSocket";
	FName MeleeKeepSocket = "MeleeKeepSocket";
	FName MeleeAttackSocket = "MeleeAttackSocket";
	

	bool bIsDevTest = false;
	
#pragma region TryAction
private:
	void TryMeleeAttack();
	bool IsCanSlayerAttack();
	void TryStartFire();
	void TryStopFire();
	void TryZoom(ENF_PlayerActionType ActionType);
	void TryReload();
	void TrySkillActionWithInputID(int32 InputID);
	void TryInteraction(APlayerController* SendController);
	void TryUseItem();
	void TryPing();
	
	bool IsReadyToFire();
	
	static constexpr int32 SkillButtonA_InputID = 0;
	static constexpr int32 SkillButtonB_InputID = 1;
	static constexpr int32 SkillButtonC_InputID = 2;
#pragma endregion
	
	
#pragma region AbilitySystem
	UFUNCTION()
	void OnOutOfHealthCpp();
	
	UFUNCTION()
	void OnOutOfShieldCpp();
	
	UFUNCTION()
	void OnLevelUpCpp(int32 NewLevel);
	
	void OnBindTagEvent();
	
	void OnDownedTagChanged(const FGameplayTag CallbackTag, int32 NewCount);
	void OnReloadTagChanged(const FGameplayTag CallbackTag, int32 NewCount);
	void OnSlayerModeTagChanged(const FGameplayTag CallbackTag, int32 NewCount);
	void OnPlayerInTeamBaseTagChanged(const FGameplayTag CallbackTag, int32 NewCount);
	
	// 콤보윈도우가 열리는 순간 기억해 둔 클릭이 있으면 다음 타 전송
	void OnComboWindowTagChanged(const FGameplayTag CallbackTag, int32 NewCount);
	// 슬레이어 공격이 끝나는 순간 기억해 둔 클릭이 있으면 다음 타 전송 (3타 뒤면 지움)
	void OnSlayerAttackTagChanged(const FGameplayTag CallbackTag, int32 NewCount);
	// 기억해 둔 클릭으로 다음 콤보 번호 전송 (다음 프레임에 실행)
	void SendBufferedSlayerComboInput();
	
	
	void InitAbilitySystem();
	
	void CancelAbilities();
#pragma endregion
};
