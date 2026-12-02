#include "UI/Widget/Status/NF_TeamSignWidget.h"

#include "INotifyFieldValueChanged.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "UI/ViewModel/Status/NF_TeamDiamondViewModel.h"

namespace
{
	const FName TeamSignViewModelName(TEXT("NF_TeamDiamondViewModel"));
}

void UNF_TeamSignWidget::SetTeamDiamondViewModel(UNF_TeamDiamondViewModel* NewViewModel)
{
	AssignedTeamViewModel = NewViewModel;
	ApplyViewModel(NewViewModel);
}

void UNF_TeamSignWidget::NativeConstruct()
{
	Super::NativeConstruct();
	ApplyViewModel(AssignedTeamViewModel.Get());
}

void UNF_TeamSignWidget::NativeDestruct()
{
	ApplyViewModel(nullptr);
	Super::NativeDestruct();
}

void UNF_TeamSignWidget::ApplyViewModel(UNF_TeamDiamondViewModel* InViewModel)
{
	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
	if (!IsValid(View)) return;

	TScriptInterface<INotifyFieldValueChanged> Source;
	if (IsValid(InViewModel))
	{
		Source.SetObject(InViewModel);
		Source.SetInterface(InViewModel);
	}

	if (!View->SetViewModel(TeamSignViewModelName, Source) && IsValid(InViewModel))
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[TeamSign] %s: Manual ViewModel 슬롯 '%s' 연결 실패"),
			*GetNameSafe(this),
			*TeamSignViewModelName.ToString());
	}
}