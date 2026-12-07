#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_GameHUDWidget.generated.h"

class UNF_ConsumableSlotWidget;
class UNF_ShotBlockedIndicator;
class UNF_WeaponUIDataAsset;
class UNF_ArmorUIDataAsset;
class UNF_BossUIDataAsset;
class UNF_NotificationDataAsset;

class UNF_ViewModelSubsystem;
class UMVVMViewModelBase;
class UNF_ViewModelBase;

class UNF_HitFeedbackViewModel;
class UNF_HitMarkerWidget;
class UNF_BuffDebuffViewModel;
class UNF_TeamPanelViewModel;
class UNF_WeaponStatusViewModel;
class UNF_ArmorSlotViewModel;
class UNF_CrosshairViewModel;

class UNF_PlayerStatusWidget;
class UNF_SkillSlotWidget;
class UNF_MinimapWidget;
class UNF_TeamPanelWidget;
class UNF_WeaponStatusWidget;
class UNF_CrosshairPanelWidget;
class UNF_BossStatusWidget;
class UNF_PhaseNotifyWidget;
class UNF_MatchStatusWidget;
class UNF_EscapeNoticeWidget;
class UNF_NotificationWidget;
class UNF_BloodScreenWidget;


// 인게임 HUD 구성과 자식 위젯의 ViewModel 연결을 담당
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_GameHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "NF|UI|HUD")
	UNF_TeamPanelViewModel* GetTeamPanelViewModel() const;

	UFUNCTION(BlueprintPure, Category = "NF|UI|HUD")
	UNF_WeaponStatusViewModel* GetWeaponStatusViewModel() const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	
protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUserWidget> BuffDebuffWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUserWidget> KillFeedWidget;
		
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UUserWidget> WaitingLoadingWidget;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUserWidget> PlayerTeamIdWidget;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_PlayerStatusWidget> PlayerStatusWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_SkillSlotWidget> ActiveSkillSlotOne;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_SkillSlotWidget> ActiveSkillSlotTwo;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_SkillSlotWidget> ActiveSkillSlotThree;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_SkillSlotWidget> PassiveSkillSlot;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_SkillSlotWidget> PassiveSkillSlotTwo;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_MinimapWidget> MinimapWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_TeamPanelWidget> TeamPanelWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_WeaponStatusWidget> WeaponStatusWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUserWidget> ArmorSlotWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_CrosshairPanelWidget> CrosshairPanelWidget;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_ShotBlockedIndicator> ShotBlockedIndicator;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_BossStatusWidget> BossStatusWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_PhaseNotifyWidget> PhaseNotifyWidget;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_MatchStatusWidget> MatchStatusWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_EscapeNoticeWidget> EscapeNoticeWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_NotificationWidget> NotificationWidget;
	
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_HitMarkerWidget> HitMarkerWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_BloodScreenWidget> BloodScreenWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_ConsumableSlotWidget> ConsumableSlotWidget;
private:
	void InitializeHUDViewModels();
	void ReleaseHUDViewModels();
	void RegisterOwnedViewModel(UNF_ViewModelBase* ViewModel);
	bool AssignViewModel(UUserWidget* TargetWidget, UMVVMViewModelBase* ViewModel);
	void ClearChildViewModels();

	UPROPERTY(Transient)
	TObjectPtr<UNF_CrosshairViewModel> CrosshairVM;

	UPROPERTY(Transient)
	TObjectPtr<UNF_TeamPanelViewModel> TeamPanelVM;

	UPROPERTY(Transient)
	TObjectPtr<UNF_WeaponStatusViewModel> WeaponStatusVM;

	UPROPERTY(Transient)
	TObjectPtr<UNF_ArmorSlotViewModel> ArmorSlotVM;

	UPROPERTY(EditDefaultsOnly, Category = "NF|UI")
	TSubclassOf<UNF_BuffDebuffViewModel> BuffDebuffVM;
	
	UPROPERTY(Transient)
	TObjectPtr<UNF_HitFeedbackViewModel> HitFeedbackVM;
	
private:
	TWeakObjectPtr<UNF_ViewModelSubsystem> ViewModelSubsystem;
	bool bViewModelsInitialized = false;
	
	// HUD가 생성한 VM만 등록 해제
	UPROPERTY(Transient)
	TArray<TObjectPtr<UNF_ViewModelBase>> OwnedViewModels;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|UI|Weapon", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNF_WeaponUIDataAsset> WeaponUIData;

	// 아머 슬롯(머리/상체/하체) 텍스처
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|UI|Armor", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNF_ArmorUIDataAsset> ArmorUIData;

	// 보스 아이콘 매핑. 비어 있으면 보스 아이콘을 숨긴다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|UI|Boss", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNF_BossUIDataAsset> BossUIData;

	// NotificationWidget 문구와 표시 시간. 비어 있으면 일반 알림이 표시되지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|UI|Notification", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UNF_NotificationDataAsset> NotificationData;
};
