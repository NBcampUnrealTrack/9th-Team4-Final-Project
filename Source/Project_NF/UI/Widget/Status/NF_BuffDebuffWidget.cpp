#include "UI/Widget/Status/NF_BuffDebuffWidget.h"

#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "GameFramework/PlayerController.h"
#include "UI/Data/DataAsset/NF_BuffIconDataAsset.h"
#include "UI/ViewModel/Status/NF_BuffDebuffViewModel.h"
#include "UI/Widget/Status/NF_BuffIconWidget.h"

void UNF_BuffDebuffWidget::SetBuffDebuffViewModel(UNF_BuffDebuffViewModel* NewViewModel)
{
	if (BuffViewModel.Get() == NewViewModel)
	{
		RefreshIcons();
		return;
	}

	if (IsValid(BuffViewModel.Get()) && StatusesChangedHandle.IsValid())
	{
		BuffViewModel->RemoveFieldValueChangedDelegate(StatusesFieldId, StatusesChangedHandle);
	}
	StatusesChangedHandle.Reset();
	StatusesFieldId = UE::FieldNotification::FFieldId();
	BuffViewModel = NewViewModel;

	if (IsValid(NewViewModel))
	{
		const auto& Descriptor = NewViewModel->GetFieldNotificationDescriptor();
		StatusesFieldId = Descriptor.GetField(NewViewModel->GetClass(), TEXT("Statuses"));
		if (StatusesFieldId.IsValid())
		{
			StatusesChangedHandle = NewViewModel->AddFieldValueChangedDelegate(StatusesFieldId,
				INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleStatusesChanged));
		}
	}

	RefreshIcons();
}

void UNF_BuffDebuffWidget::HandleStatusesChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
	if (Object == BuffViewModel.Get())
	{
		RefreshIcons();
	}
}

void UNF_BuffDebuffWidget::RefreshIcons()
{
	if (!IsValid(HB_Buffs.Get())) { return; }

	struct FIconItem
	{
		const FNF_BuffIconRow* Row = nullptr;
		UTexture2D* Icon = nullptr;
		FNF_BuffStatusEntry Status;
	};

	TArray<FIconItem> Items;
	if (IsValid(BuffViewModel.Get()) && IsValid(IconData.Get()))
	{
		for (const FNF_BuffStatusEntry& Status : BuffViewModel->GetStatuses())
		{
			const FNF_BuffIconRow* Row = IconData->FindRow(Status.EffectTag);
			if (!Row) { continue; }
			for (UTexture2D* Icon : Row->Icons)
			{
				if (Icon) { Items.Add({ Row, Icon, Status }); }
			}
		}
	}
	else if (IsValid(BuffViewModel.Get()))
	{
		UE_LOG(LogTemp, Error, TEXT("[NF Buff UI] %s의 IconData를 지정하세요."), *GetClass()->GetName());
	}

	Items.StableSort([](const FIconItem& A, const FIconItem& B) { return A.Row->SortOrder < B.Row->SortOrder; });

	// 만든 아이콘 위젯은 재사용하고, 남는 칸은 숨긴다.
	int32 Shown = 0;
	for (const FIconItem& Item : Items)
	{
		UNF_BuffIconWidget* Widget = IconWidgets.IsValidIndex(Shown) ? IconWidgets[Shown].Get() : CreateIconWidget();
		if (!IsValid(Widget)) { break; }

		Widget->SetBuffStatus(Item.Icon, Item.Status);
		Widget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		++Shown;
	}

	for (int32 Index = Shown; Index < IconWidgets.Num(); ++Index)
	{
		if (IsValid(IconWidgets[Index].Get()))
		{
			IconWidgets[Index]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

UNF_BuffIconWidget* UNF_BuffDebuffWidget::CreateIconWidget()
{
	if (!IconWidgetClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[NF Buff UI] %s의 IconWidgetClass를 지정하세요."), *GetClass()->GetName());
		return nullptr;
	}

	APlayerController* Controller = GetOwningPlayer();
	if (!IsValid(Controller)) { return nullptr; }

	UNF_BuffIconWidget* Widget = CreateWidget<UNF_BuffIconWidget>(Controller, IconWidgetClass);
	if (!IsValid(Widget)) { return nullptr; }

	if (UHorizontalBoxSlot* BoxSlot = HB_Buffs->AddChildToHorizontalBox(Widget))
	{
		BoxSlot->SetPadding(IconPadding);
		BoxSlot->SetVerticalAlignment(VAlign_Center);
	}
	IconWidgets.Add(Widget);
	return Widget;
}

void UNF_BuffDebuffWidget::NativeDestruct()
{
	SetBuffDebuffViewModel(nullptr);
	for (const TObjectPtr<UNF_BuffIconWidget>& Widget : IconWidgets)
	{
		if (IsValid(Widget.Get()))
		{
			Widget->RemoveFromParent();
		}
	}
	IconWidgets.Reset();
	Super::NativeDestruct();
}
