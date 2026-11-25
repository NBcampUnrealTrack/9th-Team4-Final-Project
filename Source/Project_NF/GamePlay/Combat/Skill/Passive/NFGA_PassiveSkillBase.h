#pragma once

#include "GamePlay/Combat/Skill/NFGA_SkillBase.h"
#include "UI/Buff/NF_BuffStatusTypes.h"
#include "NFGA_PassiveSkillBase.generated.h"

UCLASS(Blueprintable, HideCategories = ("NF|Skill|Input", "NF|Skill|Targeting"))
class PROJECT_NF_API UNFGA_PassiveSkillBase : public UNFGA_SkillBase
{
	GENERATED_BODY()
public:
	UNFGA_PassiveSkillBase();
	// 서버 상태 수집용 공통 조회. 클라이언트 UI는 BuffStatusComponent를 조회한다.
	UFUNCTION(BlueprintPure, Category = "NF|Buff Status")
	virtual bool GetBuffStatus(FNF_BuffStatusEntry& Status) const;
	virtual bool CanContinueSkillExecution() const override;
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	UFUNCTION(BlueprintPure, Category = "NF|Skill|Definition")
	const UNF_PassiveSkillDataAsset* GetPassiveData() const;
	virtual void OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	virtual void OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) override;
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Skill|Passive")
	void TrackPassiveEffect(FActiveGameplayEffectHandle EffectHandle);
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Skill|Passive|Visual")
	void NotifyPassiveTriggered(AActor* AffectedActor, FVector Location, float Magnitude);
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Skill|Passive|Visual")
	void StartPassiveActiveCue();
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Skill|Passive|Visual")
	void StopPassiveActiveCue();
protected:
	virtual TArray<TSubclassOf<UGameplayEffect>> GetPassiveEffectClasses() const;
	const UNF_PassiveSkillDataAsset& GetPassiveSettings() const;
	UNF_PassiveSkillDataAsset& GetMutablePassiveDefaults();
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Skill|Passive")
	void PassiveEquipped();
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Skill|Passive")
	void PassiveUnequipped();
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Skill|Passive")
	void PassiveGameplayEvent(FGameplayTag EventTag, const FGameplayEventData& Payload);
private:
	friend class FNF_BerserkerTest;
	void InitializePassive();
	void CleanupPassive();
	void HandlePassiveGameplayEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);
	bool bPassiveInitialized = false;
	FDelegateHandle PassiveEventDelegate;
	FGameplayTagContainer RegisteredPassiveEventTags;
	TWeakObjectPtr<UAbilitySystemComponent> PassiveASC;
	TWeakObjectPtr<AActor> PassiveAvatar;
	TArray<FActiveGameplayEffectHandle> PassiveEffectHandles;
	TWeakObjectPtr<UAbilitySystemComponent> PassiveCueASC;
	FGameplayTag RegisteredActiveCueTag;
};
