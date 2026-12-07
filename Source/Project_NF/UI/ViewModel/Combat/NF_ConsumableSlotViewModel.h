
#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "TimerManager.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_ConsumableSlotViewModel.generated.h"

class UTexture2D;
class UNF_ConsumableComponent;
class UNF_KeyBindingSubsystem;
class UWorld;

// 소모품 시스템이 뷰모델에 전달할 UI용 데이터.
USTRUCT(BlueprintType)
struct FNF_ConsumableSlotViewData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite)
	FName ItemId = NAME_None;

	UPROPERTY(BlueprintReadWrite)
	FText DisplayName;

	UPROPERTY(BlueprintReadWrite)
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(BlueprintReadWrite)
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadWrite)
	FText ShortcutText;
	
	// 쿨타임, 사용 불가 상태 태그, 사용 조건 등을 소모품 담당 시스템에서 판단 후전달.
	UPROPERTY(BlueprintReadWrite)
	bool bUsageAllowed = false;

	// 재사용 대기 남은 시간(초). 0이면 대기 없음.
	UPROPERTY(BlueprintReadWrite)
	float CooldownRemainingSeconds = 0.0f;

	// 재사용 대기 전체 시간(초). 원본 DA의 CooldownDuration.
	UPROPERTY(BlueprintReadWrite)
	float CooldownDurationSeconds = 0.0f;
};

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_ConsumableSlotViewModel : public UNF_ViewModelBase
{
	GENERATED_BODY()
	
protected:
	virtual void OnInitializeViewModel() override;
	virtual void OnViewModelContextChanged() override;
	virtual void OnDeinitializeViewModel() override;

private:
	void BindConsumableComponent(UNF_ConsumableComponent* NewComponent);
	void BindKeyBinding(UNF_KeyBindingSubsystem* NewKeyBinding);
	FText ResolveShortcutText() const;

	UFUNCTION()
	void RefreshSlot();

	// 쿨타임이 남아 있는 동안만 0.1초 갱신 타이머를 돌린다.
	void UpdateCooldownTimer();
	void StopCooldownTimer();
	UWorld* ResolveTimerWorld() const;

	TWeakObjectPtr<UNF_ConsumableComponent> ConsumableComponent;
	TWeakObjectPtr<UNF_KeyBindingSubsystem> BoundKeyBinding;
	FDelegateHandle KeyBindingChangedHandle;
	TWeakObjectPtr<UWorld> TimerWorld;
	FTimerHandle CooldownTimerHandle;
	
public:
	void UpdateSlot(const FNF_ConsumableSlotViewData& NewData);

	// 0 = 쿨다운 없음, 1 = 쿨다운 시작. 원형 쿨다운 머티리얼의 Percent에 바인딩한다.
	UFUNCTION(BlueprintPure, FieldNotify, Category = "Consumable|Cooldown")
	float GetCooldownPercent() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "Consumable|Cooldown")
	FText GetCooldownText() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "Consumable|Cooldown")
	ESlateVisibility GetCooldownVisibility() const;

	UFUNCTION(BlueprintPure, FieldNotify, Category = "Consumable|Cooldown")
	bool IsOnCooldown() const;

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Consumable",meta = (AllowPrivateAccess = "true"))
	FName SelectedItemId;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Consumable",meta = (AllowPrivateAccess = "true"))
	FText SelectedItemName;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Consumable",meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTexture2D> SelectedItemIcon;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Consumable",meta = (AllowPrivateAccess = "true"))
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Consumable",meta = (AllowPrivateAccess = "true"))
	FText ShortcutText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Consumable",meta = (AllowPrivateAccess = "true"))
	bool bCanUse = false;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Consumable|Cooldown",meta = (AllowPrivateAccess = "true"))
	float CooldownRemainingSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Consumable|Cooldown",meta = (AllowPrivateAccess = "true"))
	float CooldownDurationSeconds = 0.0f;
};