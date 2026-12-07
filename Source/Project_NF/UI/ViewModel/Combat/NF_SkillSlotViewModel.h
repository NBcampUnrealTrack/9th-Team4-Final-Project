
#pragma once

#include "CoreMinimal.h"
#include "Components/SlateWrapperTypes.h"
#include "Common/Data/Enum/NF_ItemTypes.h"
#include "TimerManager.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "UI/ViewModel/Base/NF_GASViewModelBase.h"
#include "NF_SkillSlotViewModel.generated.h"

class UNF_BuildComponent;
class UNF_KeyBindingSubsystem;
class UNF_PlayerLevelAttribute;
class UTexture2D;
class UWorld;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_SkillSlotViewModel : public UNF_GASViewModelBase
{
    GENERATED_BODY()

public:
    // ActiveSkill: 슬롯 0~2, PassiveSkill: 슬롯 0~1
    bool ConfigureSlot(ENF_ItemType InSlotType,int32 InSlotIndex);
    
    // 아이콘 데이터 소스가 정해지면 장착된 SkillId에 맞춰 호출.
    void SetSkillIcon(FName InSkillId, UTexture2D* InIcon);

    // 0 = 쿨다운 없음, 1 = 쿨다운 시작.
    UFUNCTION(BlueprintPure, FieldNotify, Category = "SkillSlot")
    float GetCooldownPercent() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "SkillSlot")
    FText GetCooldownText() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "SkillSlot")
    ESlateVisibility GetSkillIconVisibility() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "SkillSlot")
    ESlateVisibility GetLockVisibility() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "SkillSlot")
    ESlateVisibility GetShortcutVisibility() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "SkillSlot")
    ESlateVisibility GetCooldownVisibility() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "SkillSlot")
    float GetSkillIconOpacity() const;

    // 슬롯 프레임. 잠김 또는 미장착=Locked, 장착=Default, 사용 중=Activated.
    UFUNCTION(BlueprintPure, FieldNotify, Category = "SkillSlot|Frame")
    ESlateVisibility GetLockedFrameVisibility() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "SkillSlot|Frame")
    ESlateVisibility GetDefaultFrameVisibility() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "SkillSlot|Frame")
    ESlateVisibility GetActivatedFrameVisibility() const;

protected:
    virtual void OnInitializeViewModel() override;
    virtual void OnViewModelContextChanged() override;
    virtual void OnDeinitializeViewModel() override;
    virtual void RefreshFromAbilitySystem() override;

private:
    UFUNCTION()
    void RefreshSlot();

    void BindSources();
    bool IsLevelLockedSlot() const;
    void RefreshUnlockState();
    void UnbindSources();
    void StartRefreshTimer();
    void StopRefreshTimer();
    bool ShouldShowCooldown() const;
    bool IsFrameLocked() const;
    void BroadcastFrameState();
    void BindKeyBinding();
    void UnbindKeyBinding();
    void RefreshShortcutText();
    
    UPROPERTY(BlueprintReadOnly, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    ENF_ItemType SlotType = ENF_ItemType::ActiveSkill;

    UPROPERTY(BlueprintReadOnly, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    int32 SlotIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    bool bIsPassive = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    bool bIsEquipped = false;

    // 액티브: 어빌리티 실행 중. 패시브: 데이터의 ActiveCueTag가 켜져 있는 동안.
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    bool bIsSkillActive = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    FName SkillId = NAME_None;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    FText SkillName;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UTexture2D> SkillIcon;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    FText ShortcutText;

    // 액티브 스킬의 수동 사용 가능 여부.
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    bool bCanUse = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    float CooldownRemainingSeconds = 0.0f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "SkillSlot",meta = (AllowPrivateAccess = "true"))
    float CooldownDurationSeconds = 0.0f;

    TWeakObjectPtr<UNF_BuildComponent> BuildComponent;
    TWeakObjectPtr<UNF_PlayerLevelAttribute> BoundLevelAttribute;
    FDelegateHandle UnlockChangedHandle;
    TWeakObjectPtr<UNF_KeyBindingSubsystem> BoundKeyBinding;
    FDelegateHandle KeyBindingChangedHandle;
    bool bIsUnlocked = false;
    TWeakObjectPtr<UWorld> TimerWorld;
    FTimerHandle RefreshTimerHandle;
    
};
