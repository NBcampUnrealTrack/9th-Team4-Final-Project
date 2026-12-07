#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "Engine/TimerHandle.h"
#include "NF_PlayerLevelAttribute.generated.h"

struct FNF_PlayerLevelDataTable;
DECLARE_MULTICAST_DELEGATE_OneParam(FOnLevelUp, int32);

DECLARE_MULTICAST_DELEGATE(FOnActiveSkillCUnLocked);
DECLARE_MULTICAST_DELEGATE(FOnPassiveSkillCUnLocked);

UCLASS()
class PROJECT_NF_API UNF_PlayerLevelAttribute : public UAttributeSet
{
	GENERATED_BODY()
	
public:
	UNF_PlayerLevelAttribute();
	
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, MaxLevel);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, CurrentLevel);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, CurrentExp);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, TargetExp);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, IncomingExp);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, CurrentCost);
	
	mutable FOnLevelUp OnLevelUp;
	
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_MaxLevel, Category = "Player|Attribute")
	FGameplayAttributeData MaxLevel = 0.0f;	
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentLevel, Category = "Player|Attribute")
	FGameplayAttributeData CurrentLevel = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentExp, Category = "Player|Attribute")
	FGameplayAttributeData CurrentExp = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_TargetExp, Category = "Player|Attribute")
	FGameplayAttributeData TargetExp = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_IncomingExp, Category = "Player|Attribute")
	FGameplayAttributeData IncomingExp = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentCost, Category = "Player|Attribute")
	FGameplayAttributeData CurrentCost = 0.0f;
	
	UFUNCTION()
	void OnRep_MaxLevel(const FGameplayAttributeData& OldMaxLevel);
	
	UFUNCTION()
	void OnRep_CurrentLevel(const FGameplayAttributeData& OldCurrentLevel);
	
	UFUNCTION()
	void OnRep_CurrentExp(const FGameplayAttributeData& OldCurrentExp);
	
	UFUNCTION()
	void OnRep_TargetExp(const FGameplayAttributeData& OldTargetExp);
	
	UFUNCTION()
	void OnRep_IncomingExp(const FGameplayAttributeData& OldIncomingExp);
	
	UFUNCTION()
	void OnRep_CurrentCost(const FGameplayAttributeData& OldCurrentCost);
	
	FNF_PlayerLevelDataTable GetDatatableFromPlayerLevel() const;
	int32 GetDatatableSizeFromPlayerLevel() const;
	
	
#pragma region Skill_UnLocked
	FOnActiveSkillCUnLocked OnActiveSkillCUnLocked;
	FOnPassiveSkillCUnLocked OnPassiveSkillCUnLocked;
	
	UPROPERTY(ReplicatedUsing = OnRep_ActiveSkillCUnLocked)
	bool bIsActiveSkillC_UnLocked = false;
	
	UPROPERTY(ReplicatedUsing = OnRep_PassiveSkillCUnLocked)
	bool bIsPassiveSkillB_UnLocked = false;
	
	UFUNCTION()
	void OnRep_ActiveSkillCUnLocked();
	
	UFUNCTION()
	void OnRep_PassiveSkillCUnLocked();
#pragma endregion 
	
	
private:
	void IsLevelUpCondition();
	void OnSkillUnlockIfLimitReached();
	
	void LevelUpVFX();
};
