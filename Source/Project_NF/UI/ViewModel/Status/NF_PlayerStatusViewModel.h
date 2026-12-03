// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/ViewModel/Base/NF_GASViewModelBase.h"
#include "NF_PlayerStatusViewModel.generated.h"

struct FOnAttributeChangeData;
class ANF_PlayerState;

UCLASS()
class PROJECT_NF_API UNF_PlayerStatusViewModel : public UNF_GASViewModelBase
{
	GENERATED_BODY()
	
	public:
    // 각 데이터 시스템이 완성되면 변경 알림을 받아 호출
    void UpdateProgression(int32 NewLevel,float NewExperience,float NewRequiredExperience);

    void UpdateCost(int32 NewUsedCost, int32 NewMaxCost);

    UFUNCTION(BlueprintPure, FieldNotify)
    float GetHealthPercent() const;

    UFUNCTION(BlueprintPure, FieldNotify)
    float GetShieldPercent() const;

    UFUNCTION(BlueprintPure, FieldNotify)
    float GetExperiencePercent() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "Player|UI")
    FText GetHealthText() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "Player|UI")
    FText GetShieldText() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "Player|UI")
    FText GetLevelText() const;

    UFUNCTION(BlueprintPure, FieldNotify, Category = "Player|UI")
    FText GetExperienceText() const;

    // 레벨에 따른 최대 코스트(NF_PlayerLevelAttribute::CurrentCost) 표시용
    UFUNCTION(BlueprintPure, FieldNotify, Category = "Player|UI")
    FText GetCostText() const;

protected:
    virtual void OnInitializeViewModel() override;
    virtual void OnViewModelContextChanged() override;
    virtual void OnDeinitializeViewModel() override;
    virtual void BindAbilitySystemDelegates() override;
    virtual void RefreshFromAbilitySystem() override;

private:
    void HandleVitalAttributeChanged(const FOnAttributeChangeData& Data);

    void HandleProgressionAttributeChanged(const FOnAttributeChangeData& Data);
    void RefreshProgressionFromAbilitySystem();
    void RefreshCostFromAbilitySystem();

    void RefreshPlayerName();

    // PlayerState의 TeamID 변경(서버 SetNFTeamID / 클라 OnRep) 구독
    void BindPlayerStateDelegates();
    void UnbindPlayerStateDelegates();
    void HandleTeamIDChanged();

    TWeakObjectPtr<ANF_PlayerState> BoundPlayerState;

    void UpdateVitals(float NewHealth,float NewMaxHealth,float NewShield,float NewMaxShield);

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
    FText PlayerName;
	
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
	FText PlayerTeamId;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
    float Health = 0.0f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
    float MaxHealth = 0.0f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
    float Shield = 0.0f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
    float MaxShield = 0.0f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
    int32 Level = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
    float Experience = 0.0f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
    float RequiredExperience = 0.0f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
    int32 UsedCost = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category="Player|UI",meta=(AllowPrivateAccess="true"))
    int32 MaxCost = 0;
};
