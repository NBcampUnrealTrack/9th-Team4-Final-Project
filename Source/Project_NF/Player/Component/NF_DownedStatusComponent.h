#pragma once

#include "CoreMinimal.h"
#include "Components/WidgetComponent.h"
#include "NF_DownedStatusComponent.generated.h"

class ANF_PlayerState;
class UNF_DownedStatusDataAsset;
class UNF_DownedStatusViewModel;
class UNF_DownedStatusWidget;

UCLASS(ClassGroup = (UI), HideCategories = (UserInterface, Rendering, Transform),
    meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_DownedStatusComponent : public UWidgetComponent
{
    GENERATED_BODY()

public:
    UNF_DownedStatusComponent();

    // 해당 클라이언트의 표시 정책만 변경한다. 공유 DA는 수정하지 않는다.
    UFUNCTION(BlueprintCallable, Category = "UI|Downed")
    void SetOnlyShowDownedHealthToTeam(bool bNewValue);

protected:
    virtual void OnRegister() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void ApplyDataAssetSettings();
    void RefreshPresentation();
    bool CanLocalPlayerSee(const ANF_PlayerState* LocalPlayerState,
        const ANF_PlayerState* TargetPlayerState) const;

    // 위젯과 표시 설정은 이 DA에서 일괄 적용한다.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI|Downed",
        meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UNF_DownedStatusDataAsset> DownedStatusDataAsset;

    // DA의 정책으로 초기화한 뒤 런타임 Setter로 변경할 수 있다.
    bool bOnlyShowDownedHealthToTeam = true;

    UPROPERTY(Transient)
    TObjectPtr<UNF_DownedStatusViewModel> ViewModel;

    TWeakObjectPtr<UNF_DownedStatusWidget> BoundWidget;
    FTimerHandle RefreshTimerHandle;
};
