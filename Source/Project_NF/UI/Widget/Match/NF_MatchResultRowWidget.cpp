#include "UI/Widget/Match/NF_MatchResultRowWidget.h"

#include "INotifyFieldValueChanged.h"
#include "Components/Image.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "UI/ViewModel/GamePlay/Match/NF_MatchResultEntryViewModel.h"

namespace
{
	const FName ResultEntrySlot(TEXT("ViewModel"));
}

void UNF_MatchResultRowWidget::NativeOnListItemObjectSet(UObject* ListItemObject)
{
	UNF_MatchResultEntryViewModel* Entry =Cast<UNF_MatchResultEntryViewModel>(ListItemObject);

	UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this);
	TScriptInterface<INotifyFieldValueChanged> Source;
	Source.SetObject(Entry);
	Source.SetInterface(Cast<INotifyFieldValueChanged>(Entry));

	if (!IsValid(Entry))
	{
		UE_LOG(LogTemp, Error,
			TEXT("%s에 잘못된 매치 결과 아이템이 전달되었습니다. Item=%s"),*GetName(), *GetNameSafe(ListItemObject));
	}

	if (!IsValid(View) || !View->SetViewModel(ResultEntrySlot, Source))
	{
		UE_LOG(LogTemp, Error,
			TEXT("%s의 Manual ViewModel 슬롯 설정을 확인하세요. 슬롯 이름은 ViewModel입니다."),*GetName());
	}

	if (IsValid(LocalPlayerStar))
	{
		const bool bIsLocal = IsValid(Entry) && Entry->bIsLocalPlayer;
		LocalPlayerStar->SetVisibility(bIsLocal ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);
}

void UNF_MatchResultRowWidget::NativeOnEntryReleased()
{
	if (UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(this))
	{
		View->SetViewModel(ResultEntrySlot,TScriptInterface<INotifyFieldValueChanged>());
	}

	if (IsValid(LocalPlayerStar))
	{
		LocalPlayerStar->SetVisibility(ESlateVisibility::Collapsed);
	}

	IUserListEntry::NativeOnEntryReleased();
}