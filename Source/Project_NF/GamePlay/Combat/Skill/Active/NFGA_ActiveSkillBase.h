#pragma once

#include "GamePlay/Combat/Skill/NFGA_SkillBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponTypes.h"
#include "NFGA_ActiveSkillBase.generated.h"

class UAnimMontage;
class ANF_SkillPreviewActor;
class ANF_SkillExecutionActor;
class ANF_SkillCastVisual;
class ANF_SkillCameraActor;
class ANF_SkillVisualActor;
class UEnhancedInputComponent;
class UInputMappingContext;
class UInputAction;
class UEnhancedInputLocalPlayerSubsystem;
class APlayerController;
class ANF_Player;

UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_ActiveSkillBase : public UNFGA_SkillBase
{
	GENERATED_BODY()
public:
	UNFGA_ActiveSkillBase();
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Definition")
	const UNF_ActiveSkillDataAsset* GetActiveData() const;
	virtual bool BeginLocalInput() override;
	virtual bool ConfirmLocalInput(FGameplayAbilityTargetDataHandle& OutTargetData) override;
	virtual void CancelLocalInput() override;
	virtual bool IsLocalInputHolding() const override { return bLocalInputHolding; }
	virtual bool ShouldActivateOnInputRelease() const override { return false; }
	bool HandleLocalSkillPressed();
	bool ConfirmLocalSkillClick();
	bool RequiresMouseConfirmation() const { return GetActiveSettings().bActivateOnInputRelease; }
	virtual bool ShouldEndOnInputRelease() const override;
	virtual void ReleaseSkillInput() override;
	virtual bool PrepareConfirmedTargetData(const FGameplayAbilityTargetDataHandle& TargetData) override;
	virtual void ClearConfirmedTargetData() override;
	virtual FGameplayAbilityTargetDataHandle GetConfirmedTargetData() const override { return ConfirmedTargetData; }
	virtual ENF_SkillExecutionMode GetSkillExecutionMode() const override { return GetActiveSettings().ExecutionMode; }
	virtual float GetCastTime() const override { return GetActiveSettings().CastTime; }
	virtual float GetExecutionDuration() const override { return RuntimeExecutionDuration >= 0.f ? RuntimeExecutionDuration : GetActiveSettings().ExecutionDuration; }
	virtual bool CanContinueSkillExecution() const override;
	virtual bool IsAffectedByEMP() const override;
	virtual bool IsBlockedByEMP() const override;
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Preview")
	bool BeginLocalPreview();
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Preview")
	void EndLocalPreview();
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "NF|Skill|Preview")
	bool GetSkillPreviewData(AActor* SourceAvatar, FNF_SkillPreviewData& OutData) const;
	virtual bool GetSkillPreviewData_Implementation(AActor* SourceAvatar, FNF_SkillPreviewData& OutData) const;
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "NF|Skill|Targeting")
	bool BuildConfirmedTargetData(FGameplayAbilityTargetDataHandle& OutTargetData) const;
	virtual bool BuildConfirmedTargetData_Implementation(FGameplayAbilityTargetDataHandle& OutTargetData) const;
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Skill|Targeting")
	bool ValidateConfirmedTargetData(const FGameplayAbilityTargetDataHandle& TargetData) const;
	virtual bool ValidateConfirmedTargetData_Implementation(const FGameplayAbilityTargetDataHandle& TargetData) const;
protected:
	// None이면 기존 무기를 유지한다. 지원 타입: Sword/Laser/Grenade/StickyBomb.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Weapon",
		meta = (ValidEnumValues = "None,Sword,Laser,Grenade,StickyBomb"))
	ENF_WeaponType SkillWeaponType = ENF_WeaponType::None;
	virtual void PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
		const FGameplayEventData* TriggerEventData = nullptr) override;
	// Returns true when execution was deferred or canceled; callers must return immediately.
	bool DeferExecutionForCastMontage(FSimpleDelegate Execution);
	bool DeferActivationForCastMontage(const FGameplayEventData* TriggerEventData);
	const UNF_ActiveSkillDataAsset& GetActiveSettings() const;
	UNF_ActiveSkillDataAsset& GetMutableActiveDefaults();
	void SetRuntimeExecutionDuration(float Duration);
	// 개별 BP GA가 자체 시전 대기를 구현할 때도 호출 가능하다. 공통/네이티브 스킬은 자동 호출.
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Charge")
	void StartChargeVisual();
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Charge")
	void StopChargeVisual(bool bKeepMaterialActor = false);
	// 보통 CommitAbility가 자동 호출한다. 자체 Commit 경로를 쓰는 BP도 호출 가능하다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Skill|Visual")
	void StartSkillVisual();
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Skill|Visual")
	void StopSkillVisual();
	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	virtual void CommitExecute(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo) override;
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Skill|Input")
	void LocalInputCanceled();
private:
	void EquipSkillWeapon();
	void RestoreSkillWeapon();
	TWeakObjectPtr<ANF_Player> SkillWeaponPlayer;
	ENF_WeaponType EquippedSkillWeaponType = ENF_WeaponType::None;
	bool RequestLocalSkillExecution(const FGameplayAbilityTargetDataHandle& TargetData);
	bool InstallMouseConfirmationInput();
	void RemoveMouseConfirmationInput();
	void OnConfirmMouseInput();
	void OnCancelMouseInput();
	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> ConfirmationInput;
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> ConfirmationMapping;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ConfirmMouseAction;
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CancelMouseAction;
	TWeakObjectPtr<APlayerController> ConfirmationController;
	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> ConfirmationSubsystem;
	friend class FNF_SkillCastMontageTest;
	friend class FNF_SkillChargeVisualTest;
	friend class FNF_EMPTest;
	friend class FNF_SkillDeathBlockTest;
	friend class FNF_SkillMontageCompletionTest;
	friend class FNF_JumpPreparationTest;
	void HandleCastMontageFinished(bool bInterrupted);
	void HandleCastExecutionNotify();
	void CancelCastMontageWait();
	FSimpleDelegate PendingMontageExecution;
	bool bCastMontageCompleted = false;
	bool bWaitingForCastMontage = false;
	bool bWaitingForCastRecovery = false;
	bool bEndAfterCastRecovery = false;
	UPROPERTY(Transient)
	FGameplayEventData DeferredActivationEvent;
	void PlayCastMontage(const FGameplayAbilityActorInfo* ActorInfo);
	void StartCastCamera();
	void StopSkillCamera(bool bAllowCastToFinish);
	void CheckLocalInputValidity();
	bool UsesProjectileExecution() const;
	void StartAutomaticExecution();
	void FinishAutomaticExecution();
	float RuntimeExecutionDuration = -1.f;
	bool bCastMontageRequested = false;
	bool bCastCameraRequested = false;
	bool bActivationSoundRequested = false;
	bool bSkillVisualRequested = false;
	bool bSkillVisualInstant = false;
	bool bLocalInputHolding = false;
	FTimerHandle LocalInputTimer;
	FTimerHandle AutomaticCastTimer;
	FTimerHandle AutomaticEndTimer;
	UPROPERTY(Transient)
	TObjectPtr<ANF_SkillExecutionActor> ActiveExecutionActor;
	UPROPERTY(Transient)
	TObjectPtr<ANF_SkillCastVisual> ActiveChargeVisual;
	UPROPERTY(Transient)
	TObjectPtr<ANF_SkillVisualActor> ActiveChargeVisualActor;
	UPROPERTY(Transient)
	TObjectPtr<ANF_SkillCameraActor> ActiveSkillCamera;
	UPROPERTY(Transient)
	TObjectPtr<class ANF_SkillSoundActor> ActiveChargeSound;
	UPROPERTY(Transient)
	TObjectPtr<ANF_SkillSoundActor> ActiveActivationSound;
	UPROPERTY(Transient)
	TObjectPtr<ANF_SkillCastVisual> ActiveChargeMontageVisual;
	UPROPERTY(Transient)
	TObjectPtr<ANF_SkillCastVisual> ActiveCastMontageVisual;
	UPROPERTY(Transient)
	TObjectPtr<ANF_SkillVisualActor> ActiveSkillVisual;
	UPROPERTY(Transient)
	FGameplayAbilityTargetDataHandle ConfirmedTargetData;
	UPROPERTY(Transient)
	TObjectPtr<ANF_SkillPreviewActor> LocalPreviewActor;
};
