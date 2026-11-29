
#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "NF_PlayerStatusAttribute.generated.h"

class ANF_PlayerState;
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnOutOfHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnOutOfShield);
//누가(InstigatorActor) 얼마나(Damage) 피해를 줬는지 알림 (킬러 갱신용)
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnDamagedByInstigator, AActor* /*InstigatorActor*/, float /*Damage*/);
//DownedHealth가 0 이하가 됐음을 알림 (어시스트 판정용)
DECLARE_MULTICAST_DELEGATE(FOnOutOfDownedHealth);

UCLASS()
class PROJECT_NF_API UNF_PlayerStatusAttribute : public UAttributeSet
{
	GENERATED_BODY()
	
public:
	UNF_PlayerStatusAttribute();
	
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, MaxHealth);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, Health);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, MaxDownedHealth);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, DownedHealth);
	
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, ReviveDuration);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, ReviveProgress);
	
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, InComingDamage)
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, AdditionalDamageToBoss)
	
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, Defence);
	
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, AdditionalDefence);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, AdditionalDefence_Head);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, AdditionalDefence_Body);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, AdditionalDefence_Leg);
	
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, MaxShield);
	ATTRIBUTE_ACCESSORS_BASIC(ThisClass, Shield);
	
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;
	
	APlayerState* GetLethalDamageInstigatorPlayerState() const;
	
	//Health 변경 델리게이트에 연결해서 저체력 비네트 큐 켜기/끄기 (서버, NF_PlayerState::InitAbilitySystem에서 연결)
	void UpdateLowHealthVignetteCue(const FOnAttributeChangeData& Data);
	
	UPROPERTY(BlueprintAssignable)
	mutable FOnOutOfHealth OnOutOfHealth;	
	
	UPROPERTY(BlueprintAssignable)
	mutable FOnOutOfShield OnOutOfShield;
	
	//PlayerState가 받아서 RecordKillerPlayerState 실행
	FOnDamagedByInstigator OnDamagedByInstigator;
	
	//PlayerState가 받아서 SelectAssistPlayerState 실행
	FOnOutOfDownedHealth OnOutOfDownedHealth;
	
	
protected:
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Player|Attribute")
	FGameplayAttributeData MaxHealth = 100.0f;	
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Player|Attribute")
	FGameplayAttributeData Health;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_MaxDownedHealth, Category = "Player|Attribute")
	FGameplayAttributeData MaxDownedHealth = 100.0f;	
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_DownedHealth, Category = "Player|Attribute")
	FGameplayAttributeData DownedHealth;	
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_ReviveDuration, Category = "Player|Attribute")
	FGameplayAttributeData ReviveDuration;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_ReviveProgress, Category = "Player|Attribute")
	FGameplayAttributeData ReviveProgress;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_InComingDamage, Category = "Player|Attribute")
	FGameplayAttributeData InComingDamage = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_AdditionalDamageToBoss, Category = "Player|Attribute")
	FGameplayAttributeData AdditionalDamageToBoss = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_Defence, Category = "Player|Attribute")
	FGameplayAttributeData Defence = 0.0f;
	
	
	//방어구 담당이 만질 어트리뷰트 단락
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_AdditionalDefence, Category = "Player|Attribute")
	FGameplayAttributeData AdditionalDefence = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_AdditionalDefence_Head, Category = "Player|Attribute")
	FGameplayAttributeData AdditionalDefence_Head = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_AdditionalDefence_Body, Category = "Player|Attribute")
	FGameplayAttributeData AdditionalDefence_Body = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_AdditionalDefence_Leg, Category = "Player|Attribute")
	FGameplayAttributeData AdditionalDefence_Leg = 0.0f;
	
	
	UPROPERTY(BlueprintReadOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_MaxShield, Category = "Player|Attribute")
	FGameplayAttributeData MaxShield = 100.0f;	
	
	UPROPERTY(BlueprintReadOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_Shield, Category = "Player|Attribute")
	FGameplayAttributeData Shield;
	
	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth);
	
	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldHealth);
	
	UFUNCTION()
	void OnRep_MaxDownedHealth(const FGameplayAttributeData& OldMaxDownedHealth);
	
	UFUNCTION()
	void OnRep_DownedHealth(const FGameplayAttributeData& OldDownedHealth);
	
	UFUNCTION()
	void OnRep_ReviveDuration(const FGameplayAttributeData& OldReviveDuration);
	
	UFUNCTION()
	void OnRep_ReviveProgress(const FGameplayAttributeData& OldReviveProgress);
	
	UFUNCTION()
	void OnRep_InComingDamage(const FGameplayAttributeData& OldInComingDamage);
	
	UFUNCTION()
	void OnRep_AdditionalDamageToBoss(const FGameplayAttributeData& OldAdditionalDamageToBoss);
	
	UFUNCTION()
	void OnRep_Defence(const FGameplayAttributeData& OldDefence);
	
	
	UFUNCTION()
	void OnRep_AdditionalDefence(const FGameplayAttributeData& OldDefence);
	UFUNCTION()
	void OnRep_AdditionalDefence_Head(const FGameplayAttributeData& OldDefence);
	UFUNCTION()
	void OnRep_AdditionalDefence_Body(const FGameplayAttributeData& OldDefence);
	UFUNCTION()
	void OnRep_AdditionalDefence_Leg(const FGameplayAttributeData& OldDefence);
	
	
	UFUNCTION()
	void OnRep_MaxShield(const FGameplayAttributeData& OldMaxShield);
	
	UFUNCTION()
	void OnRep_Shield(const FGameplayAttributeData& OldShield);


private:
	//bool bIsOutOfHealth = false;
	bool bIsOutOfShield = false;
	
	//기절치명타를 입힌 플레이어를 의미
	TWeakObjectPtr<APlayerState> LethalDamageInstigatorPlayerState;
	
	void ApplyDamageAfterDefence(const FGameplayEffectModCallbackData& Data);
	
	float GetTotalAdditionalDefence(const FGameplayEffectModCallbackData& Data);
	
	bool IsPlayerDead();
	bool IsPlayerInTeamBase();
	bool IsDamagedByTeam(const FGameplayEffectModCallbackData& Data);
	
	void BlockShieldRecovery(const FGameplayEffectModCallbackData& Data);
	
	float GetDamageReductionIfHasKey();
	
	void IsOutOfHealth(const FGameplayEffectModCallbackData& Data);
	void IsOutOfShield(const FGameplayEffectModCallbackData& Data);
	
	void NotifyAttackerTeam(const FGameplayEffectModCallbackData& Data);
	void NotifyWeaponHitConfirmed(const FGameplayEffectModCallbackData& Data);
	void NotifyVictimDamageReceived(const FGameplayEffectModCallbackData& Data);
	
	
	void EffectToDownedState(const FGameplayEffectModCallbackData& Data);
	void EffectToNormalState(const FGameplayEffectModCallbackData& Data);
};



