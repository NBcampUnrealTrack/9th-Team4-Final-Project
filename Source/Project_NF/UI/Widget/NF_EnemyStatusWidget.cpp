#include "UI/Widget/NF_EnemyStatusWidget.h"

#include "INotifyFieldValueChanged.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "UI/ViewModel/Status/NF_EnemyStatusViewModel.h"

namespace
{
	const FName EnemyStatusViewModelSlotName(TEXT("EnemyStatus"));
}

void UNF_EnemyStatusWidget::NativeConstruct()
{
	Super::NativeConstruct();
	UpdateViewModelBinding(ViewModel.Get());
}

void UNF_EnemyStatusWidget::NativeDestruct()
{
	// 재구성에 대비해 보관 중인 인스턴스는 유지하고 MVVM 연결만 해제한다.
	UpdateViewModelBinding(nullptr);
	Super::NativeDestruct();
}

void UNF_EnemyStatusWidget::AssignViewModel(UNF_EnemyStatusViewModel* InViewModel)
{
	ViewModel = InViewModel;
	UpdateViewModelBinding(InViewModel);
}

void UNF_EnemyStatusWidget::UpdateViewModelBinding(UNF_EnemyStatusViewModel* InViewModel)
{
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
	if (!IsValid(View))
	{
		// 구성 전 호출은 NativeConstruct에서 재연결한다.
		// 해제 시에는 MVVM View가 이미 종료되었을 수 있다.
		return;
	}

	TScriptInterface<INotifyFieldValueChanged> ViewModelInterface;
	if (IsValid(InViewModel))
	{
		ViewModelInterface.SetObject(InViewModel);
		ViewModelInterface.SetInterface(InViewModel);
	}

	const bool bAssigned = View->SetViewModel(EnemyStatusViewModelSlotName, ViewModelInterface);
	if (!bAssigned && IsValid(InViewModel))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[NF EnemyStatus] %s: Manual NF_EnemyStatusViewModel 슬롯 EnemyStatus를 확인하세요."),
			*GetName());
	}
}
