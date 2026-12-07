#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "NF_AbilitySystemComponent.generated.h"

struct FOnAttributeChangeData;
class UNFGA_ActiveSkillBase;
class UNF_DetonationComponent;

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_AbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UNF_AbilitySystemComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	// 발사가 끝난 Instant GA도 투사체가 살아 있는 동안 재입력을 받을 수 있다.
	void RegisterRemoteDetonation(FGameplayAbilitySpecHandle Handle, UNF_DetonationComponent* Detonation);
	void UnregisterRemoteDetonation(UNF_DetonationComponent* Detonation);
	virtual void AbilityLocalInputPressed(int32 InputID) override;
	virtual void AbilityLocalInputReleased(int32 InputID) override;
	// Input routing only: callers do not need to know whether a skill needs targeting.
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Input")
	bool PressSkillInput(int32 InputID);
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Input")
	void ReleaseSkillInputByInputID(int32 InputID);
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Input")
	void CancelSkillInput(int32 InputID);
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Input")
	void CancelAllSkillInputs();
	// true means a pending aim consumed this click, even if target confirmation failed.
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Input")
	bool ConfirmPendingSkillInput();
	UFUNCTION(BlueprintCallable, Category = "NF|Skill|Input")
	bool CancelPendingSkillInput();
	virtual void InitAbilityActorInfo(AActor* InOwnerActor, AActor* InAvatarActor) override;
	virtual void ClearActorInfo() override;
	// 기존 호출부 호환: GA 입력 처리로 전달한다. 두 번째 키로 확정하지 않는다.
	bool HandleSkillConfirmPress(FGameplayAbilitySpecHandle Handle);

	// @Owner: 스킬 담당 (구현: Codex) | 2026-10-13
	// ServerOnly 스킬: 소유 클라이언트가 확정한 목표를 서버 검증 후 발동한다.
	UFUNCTION(BlueprintCallable, Category = "NF|Skill")
	bool RequestSkillActivationWithTarget(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityTargetDataHandle& TargetData);
	UFUNCTION(BlueprintCallable, Category = "NF|Skill")
	void ReleaseSkillInput(FGameplayAbilitySpecHandle Handle);

private:
	friend class FNF_RemoteDetonationTest;
	struct FRemoteDetonationEntry
	{
		FGameplayAbilitySpecHandle Handle;
		TWeakObjectPtr<UNF_DetonationComponent> Detonation;
		TWeakObjectPtr<AActor> Avatar;
	};
	TArray<FRemoteDetonationEntry> RemoteDetonations;
	UPROPERTY(Replicated)
	TArray<FGameplayAbilitySpecHandle> RemoteDetonationHandles;
	void RefreshRemoteDetonationHandles();
	bool TryRemoteDetonation(FGameplayAbilitySpecHandle Handle);
	UFUNCTION(Server, Reliable)
	void ServerRemoteDetonate(FGameplayAbilitySpecHandle Handle);
	struct FSkillInputState
	{
		FGameplayAbilitySpecHandle Handle;
		TWeakObjectPtr<UNFGA_ActiveSkillBase> Ability;
		TWeakObjectPtr<AActor> Avatar;
	};
	TMap<int32, FSkillInputState> SkillInputs;
	FGameplayAbilitySpecHandle FindSkillInputHandle(int32 InputID) const;
	bool IsSkillInputCurrent(int32 InputID, const FSkillInputState& State) const;
	bool ActivateSkillInputTarget(const FSkillInputState& State, const FGameplayAbilityTargetDataHandle& TargetData);
	bool ConfirmSkillInput(int32 InputID);
	virtual void OnRemoveAbility(FGameplayAbilitySpec& AbilitySpec) override;
	UFUNCTION(Server, Reliable)
	void ServerReleaseSkillInput(FGameplayAbilitySpecHandle Handle);
	UFUNCTION(Server, Reliable)
	void ServerActivateSkillWithTarget(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityTargetDataHandle& TargetData);
	bool ActivateSkillWithTarget(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityTargetDataHandle& TargetData);
	
	// @Owner: 지우 | 2026-10-23
	void OnGameplayEffectAdded(
		UAbilitySystemComponent* TargetASC,
		const FGameplayEffectSpec& EffectSpec,
		FActiveGameplayEffectHandle ActiveHandle);
	
	void OnCooldownReductionRateChanged(const FOnAttributeChangeData& Data);

protected:
	virtual void BeginPlay() override;

public:
};
