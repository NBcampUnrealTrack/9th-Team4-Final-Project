#pragma once

#include "CoreMinimal.h"
#include "UI/ViewModel/Base/NF_GASViewModelBase.h"
#include "NF_DownedStatusViewModel.generated.h"

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_DownedStatusViewModel : public UNF_GASViewModelBase
{
    GENERATED_BODY()

public:
    void SetViewerAllowed(bool bInViewerAllowed);

    float GetHealthPercent() const { return HealthPercent; }
    bool GetShowDownedHealth() const { return bShowDownedHealth; }

    float GetRevivePercent() const { return RevivePercent; }
    bool GetShowReviveProgress() const { return bShowReviveProgress; }
    
protected:
    virtual void BindAbilitySystemDelegates() override;
    virtual void RefreshFromAbilitySystem() override;
    virtual void OnViewModelContextChanged() override;
    virtual void OnDeinitializeViewModel() override;

private:
    void HandleAttributeChanged(const FOnAttributeChangeData& Data);
    void HandleLifeTagChanged(FGameplayTag Tag, int32 NewCount);

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Downed", meta = (AllowPrivateAccess = "true"))
    float HealthPercent = 0.0f;
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Downed", meta = (AllowPrivateAccess = "true"))
    bool bShowDownedHealth = false;

    UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "Revive",meta = (AllowPrivateAccess = "true"))
    float RevivePercent = 0.0f;
    UPROPERTY(BlueprintReadOnly,FieldNotify,Category = "Revive",meta = (AllowPrivateAccess = "true"))
    bool bShowReviveProgress = false;
    
    bool bViewerAllowed = false;
};
