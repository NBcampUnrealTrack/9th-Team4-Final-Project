#include "NF_GameHUDWidget.h"

#include "Engine/LocalPlayer.h"
#include "MVVMSubsystem.h"
#include "MVVMViewModelBase.h"
#include "UI/Widget/Status/NF_BloodScreenWidget.h"
#include "UI/Widget/Status/NF_BossStatusWidget.h"
#include "UI/Widget/Elements/NF_ConsumableSlotWidget.h"
#include "UI/Widget/Notify/NF_EscapeNoticeWidget.h"
#include "UI/Widget/Notify/NF_NotificationWidget.h"
#include "UI/Widget/CrossHair/NF_HitMarkerWidget.h"
#include "UI/Widget/Match/NF_MatchStatusWidget.h"
#include "UI/Widget/Notify/NF_PhaseNotifyWidget.h"
#include "UI/Widget/CrossHair/NF_ShotBlockedIndicator.h"
#include "View/MVVMView.h"
#include "Common/Data/Enum/NF_ItemTypes.h"
#include "UI/System/NF_ViewModelSubsystem.h"
#include "UI/Widget/Elements/NF_MinimapWidget.h"
#include "UI/Widget/Status/NF_PlayerStatusWidget.h"
#include "UI/Widget/Elements/NF_SkillSlotWidget.h"
#include "UI/Widget/Status/NF_TeamPanelWidget.h"
#include "UI/Widget/Status/NF_WeaponStatusWidget.h"
#include "UI/Widget/CrossHair/NF_CrosshairPanelWidget.h"
#include "UI/Widget/Status/NF_BuffDebuffWidget.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "UI/ViewModel/GamePlay/NF_GameFlowViewModel.h"
#include "UI/ViewModel/Combat/NF_CrosshairViewModel.h"
#include "UI/ViewModel/GamePlay/NF_HitFeedbackViewModel.h"
#include "UI/ViewModel/GamePlay/NF_KillFeedViewModel.h"
#include "UI/ViewModel/GamePlay/NF_MinimapViewModel.h"
#include "UI/ViewModel/Combat/NF_SkillSlotViewModel.h"
#include "UI/ViewModel/Status/NF_BuffDebuffViewModel.h"
#include "UI/ViewModel/Status/NF_PlayerStatusViewModel.h"
#include "UI/ViewModel/GamePlay/NF_MonsterStatusViewModel.h"
#include "UI/ViewModel/Status/NF_TeamPanelViewModel.h"
#include "UI/ViewModel/Combat/NF_WeaponStatusViewModel.h"
#include "UI/ViewModel/Combat/NF_ArmorSlotViewModel.h"
#include "UI/Data/DataAsset/NF_WeaponUIDataAsset.h"
#include "UI/Data/DataAsset/NF_ArmorUIDataAsset.h"
#include "UI/Data/DataAsset/NF_BossUIDataAsset.h"
#include "Common/Data/DataAsset/NF_NotificationDataAsset.h"
#include "UI/ViewModel/Combat/NF_ConsumableSlotViewModel.h"

namespace
{
	const FName HUDViewModelSlotName(TEXT("ViewModel"));
}

void UNF_GameHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	InitializeHUDViewModels();
}

void UNF_GameHUDWidget::NativeDestruct()
{
	ReleaseHUDViewModels();
	Super::NativeDestruct();
}

void UNF_GameHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	
	if (!IsValid(CrosshairVM.Get())) return;
	
	CrosshairVM->UpdatePresentation(InDeltaTime);
	CrosshairVM->RefreshShotBlockedIndicator(GetOwningPlayer());
	
}

void UNF_GameHUDWidget::InitializeHUDViewModels()
{
	if (bViewModelsInitialized)return;

	if (!IsValid(WeaponUIData))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[NF HUD] %s: WeaponUIData가 지정되지 않아 HUD ViewModel 초기화를 중단합니다. HUD BP의 Class Defaults에서 NF_WeaponUIDataAsset을 지정하세요."),
			*GetName());
		return;
	}

	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (!IsValid(LocalPlayer))return;

	UNF_ViewModelSubsystem* Subsystem = LocalPlayer->GetSubsystem<UNF_ViewModelSubsystem>();
	if (!IsValid(Subsystem))return;
	
	
	ViewModelSubsystem = Subsystem;
	Subsystem->RefreshViewModelContext();

	UNF_PlayerStatusViewModel* PlayerStatusVM = NewObject<UNF_PlayerStatusViewModel>(this);
	RegisterOwnedViewModel(PlayerStatusVM);

	UNF_SkillSlotViewModel* ActiveSkillOneVM = NewObject<UNF_SkillSlotViewModel>(this);
	ActiveSkillOneVM->ConfigureSlot(ENF_ItemType::ActiveSkill, 0);
	RegisterOwnedViewModel(ActiveSkillOneVM);

	UNF_SkillSlotViewModel* ActiveSkillTwoVM = NewObject<UNF_SkillSlotViewModel>(this);
	ActiveSkillTwoVM->ConfigureSlot(ENF_ItemType::ActiveSkill, 1);
	RegisterOwnedViewModel(ActiveSkillTwoVM);

	UNF_SkillSlotViewModel* ActiveSkillThreeVM = NewObject<UNF_SkillSlotViewModel>(this);
	ActiveSkillThreeVM->ConfigureSlot(ENF_ItemType::ActiveSkill, 2);
	RegisterOwnedViewModel(ActiveSkillThreeVM);

	UNF_SkillSlotViewModel* PassiveSkillVM = NewObject<UNF_SkillSlotViewModel>(this);
	PassiveSkillVM->ConfigureSlot(ENF_ItemType::PassiveSkill, 0);
	RegisterOwnedViewModel(PassiveSkillVM);

	UNF_SkillSlotViewModel* PassiveSkillTwoVM = NewObject<UNF_SkillSlotViewModel>(this);
	PassiveSkillTwoVM->ConfigureSlot(ENF_ItemType::PassiveSkill, 1);
	RegisterOwnedViewModel(PassiveSkillTwoVM);

	UNF_GameFlowViewModel* GameFlowVM = NewObject<UNF_GameFlowViewModel>(this);
	// 등록(Initialize) 직후 도착하는 알림도 문구를 찾을 수 있도록 먼저 지정한다.
	GameFlowVM->SetNotificationData(NotificationData.Get());
	RegisterOwnedViewModel(GameFlowVM);
	if (!IsValid(NotificationData))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[NF HUD] %s: NotificationData가 지정되지 않아 일반 알림을 표시할 수 없습니다. HUD BP의 Class Defaults에서 NF_NotificationDataAsset을 지정하세요."),
			*GetName());
	}

	// 킬로그 VM은 Subsystem 소유. HUD는 연결만 하고 해제하지 않는다.
	UNF_KillFeedViewModel* KillFeedVM = Subsystem->GetKillFeedViewModel();

	UNF_MinimapViewModel* MinimapVM = NewObject<UNF_MinimapViewModel>(this);
	RegisterOwnedViewModel(MinimapVM);
	
	UNF_BuffDebuffViewModel* BuffVM =NewObject<UNF_BuffDebuffViewModel>(this,BuffDebuffVM);
	RegisterOwnedViewModel(BuffVM);
	
	UNF_ConsumableSlotViewModel* ConsumableSlotVM =NewObject<UNF_ConsumableSlotViewModel>(this);
	RegisterOwnedViewModel(ConsumableSlotVM);
	
	// 개별 TeamMemberViewModel은 TeamPanelVM이 생성하고 해제한다.
	TeamPanelVM = NewObject<UNF_TeamPanelViewModel>(this);
	RegisterOwnedViewModel(TeamPanelVM.Get());

	WeaponStatusVM = NewObject<UNF_WeaponStatusViewModel>(this);
	WeaponStatusVM->SetUIData(WeaponUIData.Get());
	RegisterOwnedViewModel(WeaponStatusVM.Get());

	ArmorSlotVM = NewObject<UNF_ArmorSlotViewModel>(this);
	if (IsValid(ArmorUIData))
	{
		ArmorSlotVM->SetUIData(ArmorUIData.Get());
	}
	else
	{
		UE_LOG(LogTemp, Error,
			TEXT("[NF HUD] %s: ArmorUIData가 지정되지 않아 아머 슬롯 텍스처를 표시할 수 없습니다. HUD BP의 Class Defaults에서 NF_ArmorUIDataAsset을 지정하세요."),
			*GetName());
	}
	RegisterOwnedViewModel(ArmorSlotVM.Get());

	CrosshairVM = NewObject<UNF_CrosshairViewModel>(this);
	RegisterOwnedViewModel(CrosshairVM.Get());
	
	HitFeedbackVM = NewObject<UNF_HitFeedbackViewModel>(this);
	RegisterOwnedViewModel(HitFeedbackVM.Get());    
	
	// 각 자식 WBP에 이름이 ViewModel인 Manual MVVM 슬롯 필요
	bool bAllAssigned = true;

	if (!AssignViewModel(ConsumableSlotWidget.Get(), ConsumableSlotVM)){bAllAssigned = false;}
	if (UNF_MonsterStatusViewModel* BossVM = Subsystem->GetMonsterStatusViewModel())
	{
		BossVM->SetBossUIData(BossUIData.Get());
	}
	if (!AssignViewModel(BossStatusWidget.Get(), Subsystem->GetMonsterStatusViewModel())){bAllAssigned = false;}
	if (!AssignViewModel(PlayerStatusWidget.Get(), PlayerStatusVM)){bAllAssigned = false;}
	if (!AssignViewModel(PlayerTeamIdWidget.Get(), PlayerStatusVM)){bAllAssigned = false;}
	if (!AssignViewModel(ActiveSkillSlotOne.Get(), ActiveSkillOneVM)){bAllAssigned = false;}
	if (!AssignViewModel(ActiveSkillSlotTwo.Get(), ActiveSkillTwoVM)){bAllAssigned = false;}
	if (!AssignViewModel(ActiveSkillSlotThree.Get(), ActiveSkillThreeVM)){bAllAssigned = false;}
	if (!AssignViewModel(PassiveSkillSlot.Get(), PassiveSkillVM)){bAllAssigned = false;}
	if (!AssignViewModel(PassiveSkillSlotTwo.Get(), PassiveSkillTwoVM)){bAllAssigned = false;}
	if (!AssignViewModel(PhaseNotifyWidget.Get(), GameFlowVM)){bAllAssigned = false;}
	if (!AssignViewModel(MatchStatusWidget.Get(), GameFlowVM)){bAllAssigned = false;}
	
	if (IsValid(WaitingLoadingWidget.Get()))
	{
		if (!AssignViewModel(WaitingLoadingWidget.Get(), GameFlowVM)){bAllAssigned = false;}
	}
	
	if (!AssignViewModel(EscapeNoticeWidget.Get(), GameFlowVM)){bAllAssigned = false;}
	if (!AssignViewModel(NotificationWidget.Get(), GameFlowVM)){bAllAssigned = false;}
	if (!AssignViewModel(KillFeedWidget.Get(), KillFeedVM)){bAllAssigned = false;}
	if (!AssignViewModel(MinimapWidget.Get(), MinimapVM)){bAllAssigned = false;}
	if (!AssignViewModel(TeamPanelWidget.Get(), TeamPanelVM.Get())){bAllAssigned = false;}
	if (!AssignViewModel(CrosshairPanelWidget.Get(), CrosshairVM.Get())){bAllAssigned = false;}
	if (!AssignViewModel(ShotBlockedIndicator.Get(), CrosshairVM.Get())){bAllAssigned = false;}
	if (!AssignViewModel(WeaponStatusWidget.Get(), WeaponStatusVM.Get())){bAllAssigned = false;}
	if (!AssignViewModel(ArmorSlotWidget.Get(), ArmorSlotVM.Get())){bAllAssigned = false;}
	// 버프창은 MVVM 바인딩 없이 C++에서 ViewModel을 받는다.
	UNF_BuffDebuffWidget* BuffWidget = Cast<UNF_BuffDebuffWidget>(BuffDebuffWidget.Get());
	if (!IsValid(BuffWidget))
	{
		UE_LOG(LogTemp, Error, TEXT("[NF HUD] BuffDebuffWidget의 부모가 UNF_BuffDebuffWidget이어야 합니다."));
		bAllAssigned = false;
	}
	if (!IsValid(HitMarkerWidget.Get())) {bAllAssigned = false;}
	if (IsValid(BloodScreenWidget.Get()) == false) {bAllAssigned = false;}
	
	if (!bAllAssigned)
	{
		UE_LOG(LogTemp, Error, TEXT("[NF HUD] ViewModel 연결 실패. 자식 WBP의 슬롯 이름, 타입, Manual 설정을 확인하세요."));
		ReleaseHUDViewModels();
		return;
	}

	CrosshairPanelWidget->SetCrosshairViewModel(CrosshairVM.Get());
	HitMarkerWidget->SetHitFeedbackViewModel(HitFeedbackVM.Get());
	BloodScreenWidget->SetHitFeedbackViewModel(HitFeedbackVM.Get());
	BuffWidget->SetBuffDebuffViewModel(BuffVM);
	bViewModelsInitialized = true;
}

void UNF_GameHUDWidget::RegisterOwnedViewModel(UNF_ViewModelBase* ViewModel)
{
	UNF_ViewModelSubsystem* Subsystem = ViewModelSubsystem.Get();
	if (!IsValid(Subsystem))return;
	
	if (!IsValid(ViewModel))return;
	

	OwnedViewModels.Add(ViewModel);
	Subsystem->RegisterViewModel(ViewModel);
}

bool UNF_GameHUDWidget::AssignViewModel(UUserWidget* TargetWidget, UMVVMViewModelBase* ViewModel)
{
	if (!IsValid(TargetWidget))
	{
		UE_LOG(LogTemp, Error, TEXT("[NF HUD] 대상 자식 위젯이 없습니다."));
		return false;
	}

	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(TargetWidget);
	if (!IsValid(View))
	{
		// 해제 시에는 자식의 MVVM View가 이미 종료되었을 수 있다.
		if (IsValid(ViewModel))
		{
			UE_LOG(LogTemp, Error, TEXT("[NF HUD] %s에 MVVM View가 없습니다."), *TargetWidget->GetName());
		}
		return false;
	}

	TScriptInterface<INotifyFieldValueChanged> ViewModelInterface;
	if (IsValid(ViewModel))
	{
		ViewModelInterface.SetObject(ViewModel);
		ViewModelInterface.SetInterface(ViewModel);
	}

	const bool bAssigned = View->SetViewModel(HUDViewModelSlotName, ViewModelInterface);
	if (!bAssigned && IsValid(ViewModel))
	{
		UE_LOG(
			LogTemp, 
			Error, 
			TEXT("[NF HUD] %s의 ViewModel 슬롯에 %s 지정 실패."),
			*TargetWidget->GetName(), 
			*ViewModel->GetClass()->GetName());
	}
	return bAssigned;
}

void UNF_GameHUDWidget::ClearChildViewModels()
{
	if (IsValid(TeamPanelWidget.Get()))
	{
		TeamPanelWidget->SetMembers(TArray<UNF_TeamMemberViewModel*>());
	}
	if (IsValid(CrosshairPanelWidget.Get()))
	{
		CrosshairPanelWidget->SetCrosshairViewModel(nullptr);
	}
	if (IsValid(HitMarkerWidget.Get()))
	{
		HitMarkerWidget->SetHitFeedbackViewModel(nullptr);
	}
	if (IsValid(BloodScreenWidget.Get()))
	{
		BloodScreenWidget->SetHitFeedbackViewModel(nullptr);
	}
	if (UNF_BuffDebuffWidget* BuffWidget = Cast<UNF_BuffDebuffWidget>(BuffDebuffWidget.Get()))
	{
		BuffWidget->SetBuffDebuffViewModel(nullptr);
	}
	if (IsValid(WaitingLoadingWidget.Get()))
    {
        AssignViewModel(WaitingLoadingWidget.Get(), nullptr);
    }
	AssignViewModel(ConsumableSlotWidget.Get(), nullptr);
	AssignViewModel(PlayerStatusWidget.Get(), nullptr);
	AssignViewModel(PlayerTeamIdWidget.Get(), nullptr);
	AssignViewModel(ActiveSkillSlotOne.Get(), nullptr);
	AssignViewModel(ActiveSkillSlotTwo.Get(), nullptr);
	AssignViewModel(ActiveSkillSlotThree.Get(), nullptr);
	AssignViewModel(PassiveSkillSlot.Get(), nullptr);
	AssignViewModel(PassiveSkillSlotTwo.Get(), nullptr);
	AssignViewModel(MatchStatusWidget.Get(), nullptr);
	AssignViewModel(KillFeedWidget.Get(), nullptr);
	AssignViewModel(MinimapWidget.Get(), nullptr);
	AssignViewModel(TeamPanelWidget.Get(), nullptr);
	AssignViewModel(CrosshairPanelWidget.Get(), nullptr);
	AssignViewModel(ShotBlockedIndicator.Get(), nullptr);
	AssignViewModel(WeaponStatusWidget.Get(), nullptr);
	AssignViewModel(ArmorSlotWidget.Get(), nullptr);
	AssignViewModel(BossStatusWidget.Get(), nullptr);
}

void UNF_GameHUDWidget::ReleaseHUDViewModels()
{
	if (!OwnedViewModels.IsEmpty())
	{
		ClearChildViewModels();
	}

	UNF_ViewModelSubsystem* Subsystem = ViewModelSubsystem.Get();
	for (const TObjectPtr<UNF_ViewModelBase>& ViewModel : OwnedViewModels)
	{
		if (!IsValid(ViewModel.Get()))continue;
		
		if (IsValid(Subsystem))
		{
			Subsystem->UnregisterViewModel(ViewModel.Get());
		}
		else
		{
			ViewModel->DeinitializeViewModel();
		}
	}

	OwnedViewModels.Reset();
	TeamPanelVM = nullptr;
	WeaponStatusVM = nullptr;
	ArmorSlotVM = nullptr;
	CrosshairVM = nullptr;
	HitFeedbackVM = nullptr;
	ViewModelSubsystem.Reset();
	bViewModelsInitialized = false;
}

UNF_TeamPanelViewModel* UNF_GameHUDWidget::GetTeamPanelViewModel() const
{
	return TeamPanelVM.Get();
}

UNF_WeaponStatusViewModel* UNF_GameHUDWidget::GetWeaponStatusViewModel() const
{
	return WeaponStatusVM.Get();
}
