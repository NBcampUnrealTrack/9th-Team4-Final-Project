#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "Common/GAS/Foundation/NF_SkillTargetData.h"
#include "GamePlay/Skill/Data/NF_SkillDataAsset.h"
#include "NFGA_SkillBase.generated.h"

// 공통 책임: DA, 상태 제한, 부여/아바타/제거 수명. 실행 상태는 유형별 자식이 소유한다.
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNFGA_SkillBase : public UGameplayAbility
{
	GENERATED_BODY()
public:
	UNFGA_SkillBase();
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Definition")
	const UNF_SkillDataAsset* GetSkillData() const;
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Definition")
	ENF_SkillType GetSkillType() const;
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Definition")
	ENF_SkillCategory GetSkillCategory() const;
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Definition")
	ENF_SkillActivationMethod GetSkillActivationMethod() const;
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Definition")
	int32 GetBuildCost() const;
	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual UGameplayEffect* GetCooldownGameplayEffect() const override;
	virtual bool CheckCooldown(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCooldown(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual void GetCooldownTimeRemainingAndDuration(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		float& TimeRemaining, float& CooldownDuration) const override;
	// 이 함수는 구형 GE 기본값만 읽는다. 생성자/CDO에서 Manager를 조회하지 않는다.
	bool ReadLegacyCooldown(float Level, float& Duration, FGameplayTag& Tag) const;
	UFUNCTION(BlueprintPure, Category = "NF|Skill")
	virtual bool CanContinueSkillExecution() const;
	virtual bool IsAffectedByEMP() const { return false; }
	virtual bool IsBlockedByEMP() const { return false; }
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;

	// 기존 ASC/BP 입력 호출용 호환 프로토콜. 공통 클래스는 실행 상태를 소유하지 않는다.
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Input")
	virtual bool BeginLocalInput() { return false; }
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Input")
	virtual bool ConfirmLocalInput(FGameplayAbilityTargetDataHandle& OutTargetData);
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Input")
	virtual void CancelLocalInput() {}
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Input")
	virtual bool IsLocalInputHolding() const { return false; }
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Input")
	virtual bool ShouldActivateOnInputRelease() const { return false; }
	// 위치 지정 후 같은 스킬 버튼을 다시 눌러 확정하는 스킬만 사용한다.
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Input")
	virtual bool ShouldActivateOnSecondPress() const { return false; }
	virtual bool ShouldEndOnInputRelease() const { return false; }
	virtual void ReleaseSkillInput() {}
	virtual bool PrepareConfirmedTargetData(const FGameplayAbilityTargetDataHandle& TargetData) { return false; }
	virtual void ClearConfirmedTargetData() {}
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Targeting")
	virtual FGameplayAbilityTargetDataHandle GetConfirmedTargetData() const { return {}; }
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Targeting")
	static FGameplayAbilityTargetDataHandle MakeSkillTargetData(ENF_SkillTargetKind Kind, FVector Location, FVector AimDirection);
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Targeting")
	static bool ReadSkillTargetData(const FGameplayAbilityTargetDataHandle& TargetData, ENF_SkillTargetKind& Kind, FVector& Location, FVector& AimDirection);
	UFUNCTION(BlueprintPure, Category = "NF|Skill")
	virtual ENF_SkillExecutionMode GetSkillExecutionMode() const { return ENF_SkillExecutionMode::Instant; }
	UFUNCTION(BlueprintPure, Category = "NF|Skill")
	virtual float GetCastTime() const { return 0.f; }
	UFUNCTION(BlueprintPure, Category = "NF|Skill")
	virtual float GetExecutionDuration() const { return 0.f; }
protected:
	virtual void PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
		const FGameplayEventData* TriggerEventData = nullptr) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	// 직접 지정하면 기존 빌드 부여 경로도 DA 설정을 사용할 수 있다. Spec의 DA가 우선한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Definition")
	TObjectPtr<UNF_SkillDataAsset> SkillDefinition;
	UNF_SkillDataAsset& GetMutableSkillDefaults();
	void InitializeNativeSkillDefaults(UNF_SkillDataAsset* Data);
	const UNF_SkillDataAsset* GetNativeSkillDefaults() const { return NativeSkillDefaults; }
	const UNF_SkillDataAsset* ResolveSkillData(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo) const;
	virtual void CollectStateRestrictionTags(FGameplayTagContainer& Tags) const {}
	virtual void HandleStateRestrictionChanged(FGameplayTag Tag, int32 Count) {}
private:
	friend class FNF_ActiveSlotUITagTest;
	// 이번 실행에서 추가한 태그와 ASC를 기억해 종료·제거 시 한 번만 복구한다.
	void ClearActiveSlotUITag();
	FGameplayTag ActiveSlotUITag;
	TWeakObjectPtr<UAbilitySystemComponent> ActiveSlotUIASC;
	friend class FNF_SharedSkillCooldownTest;
	TSubclassOf<UGameplayEffect> ResolveSharedCooldownEffect(const UObject* WorldContext) const;
	mutable FGameplayTagContainer CachedCooldownTags;
	friend class FNF_EMPTest;
	friend class FNF_SkillDeathBlockTest;
	void BindSkillDefinition(const FGameplayAbilitySpec& Spec);
	bool HasBlockingStateRule(const UAbilitySystemComponent* ASC) const;
	void BindCancellationTags();
	void UnbindCancellationTags();
	void OnCancellationTagChanged(FGameplayTag Tag, int32 NewCount);
	// 네이티브 기본 분류도 GA scalar 대신 DA 객체에 보관한다. 외부 DA 미연결 시 사용.
	UPROPERTY(Transient, Instanced)
	TObjectPtr<UNF_SkillDataAsset> NativeSkillDefaults;
	UPROPERTY(Transient)
	TObjectPtr<UNF_SkillDataAsset> SkillData;
	TMap<FGameplayTag, FDelegateHandle> CancellationDelegates;
	TWeakObjectPtr<UAbilitySystemComponent> RegisteredASC;
	TWeakObjectPtr<AActor> RegisteredAvatar;
};
