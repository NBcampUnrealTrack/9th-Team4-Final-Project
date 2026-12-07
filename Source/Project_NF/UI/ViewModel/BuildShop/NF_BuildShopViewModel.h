// NF_BuildShopViewModel.h

#pragma once

#include "CoreMinimal.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "UI/Data/Struct/NF_BuildShopItemViewData.h"
#include "UI/Data/Struct/NF_BuildShopSlotViewData.h"
#include "NF_BuildShopViewModel.generated.h"

struct FNF_BuildShopViewData;
class UNF_BuildComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FNF_OnShopBuildSourceChanged, UNF_BuildComponent*);
DECLARE_MULTICAST_DELEGATE(FNF_OnShopBuildApplied);

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_BuildShopViewModel : public UNF_ViewModelBase
{
    GENERATED_BODY()

public:
    
    UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
    void RequestClose(); 
    UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
    void SelectCatalogItem(FName ItemId);
    UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
    void AssignSelectedActiveSkill(int32 SlotIndex);
    UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
    bool CancelPendingSkillSlot();
    UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
    void RemoveItem(FName ItemId);
    UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
    void ApplyBuild();
    UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
    void ClickLoadoutSlot(int32 LoadoutIndex);
    
    void SetBuildSource(UNF_BuildComponent* InBuild); 
    bool IsShopOpen() const { return bIsShopOpen; }
    const TArray<FNF_BuildShopSlotViewData>& GetLoadoutSlots() const { return LoadoutSlots; }
    const TArray<FNF_BuildShopItemViewData>& GetCatalogItems() const { return CatalogItems; }
    bool CanApplyBuild() const { return bCanApplyBuild; }
    bool IsCostExceeded() const { return bIsCostExceeded; }
    int32 GetCurrentCost() const { return CurrentCost; }
    int32 GetMaxCost() const { return MaxCost; }
    const FText& GetCostExceededMessage() const { return CostExceededMessage; }
    int32 GetRejectedCost() const { return RejectedCost; }
    const FText& GetRejectedMessage() const { return RejectedMessage;}
    const FText& GetRejectedDetail() const { return RejectedDetail; }
    FNF_OnShopBuildSourceChanged OnBuildSourceChanged;
    FNF_OnShopBuildApplied OnBuildApplied;
    
protected:
    virtual void OnDeinitializeViewModel() override;
    virtual void OnInitializeViewModel() override;
    virtual void OnViewModelContextChanged() override;
    
private:
    TWeakObjectPtr<UNF_BuildComponent> Build;
    
    void UnbindBuild();
    void ClearApplyResult();
    void BindContextPawn();
    
    UFUNCTION()
    void RefreshFromModel();
    UFUNCTION()
    void HandleShopStateChanged(ENF_BuildShopUIState State);
    UFUNCTION()
    void HandleBuildResult(const FNF_BuildValidation& Validation);
    UFUNCTION()
    void HandleSelectionRejected(const FNF_BuildValidation& Reason);

    // 빌드 시스템의 상태가 바뀔 때 UI용 결과를 전달받는 함수
    void UpdateShop(const FNF_BuildShopViewData& NewData);
    FText GetCostMessage(bool IsExceeded);

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop", meta = (AllowPrivateAccess = "true"))
    FText ApplyResultMessage;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop", meta = (AllowPrivateAccess = "true"))
    bool bIsAwaitingBuildResult = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop", meta = (AllowPrivateAccess = "true"))
    bool bIsChoosingActiveSkillSlot = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    TArray<FNF_BuildShopSlotViewData> SkillSlots;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    TArray<FNF_BuildShopSlotViewData> WeaponSlots;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    TArray<FNF_BuildShopSlotViewData> EquipmentSlots;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    TArray<FNF_BuildShopItemViewData> CatalogItems;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    TArray<FNF_BuildShopSlotViewData> LoadoutSlots;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    int32 CurrentCost = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    int32 MaxCost = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    bool bCanApplyBuild = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    FText ValidationMessage;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    bool bIsCostExceeded = false;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    FText CostExceededMessage;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    bool bIsShopOpen = false;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    int32 RejectedCost = 0;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    FText RejectedMessage;
    
    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    int32 CostWarningSerial = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuildShop",meta = (AllowPrivateAccess = "true"))
    FText RejectedDetail;
};
