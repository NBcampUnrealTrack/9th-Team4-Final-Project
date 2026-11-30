// NF_BuildCostWarningPopupWidget.cpp

#include "GamePlay/BuildSystem/UI/NF_BuildCostWarningPopupWidget.h"

#include "Components/TextBlock.h"
#include "UI/ViewModel/BuildShop/NF_BuildShopViewModel.h"

void UNF_BuildCostWarningPopupWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Refresh(false);
}

void UNF_BuildCostWarningPopupWidget::NativeDestruct()
{
	UnbindViewModel();
	Super::NativeDestruct();
}

void UNF_BuildCostWarningPopupWidget::SetShopViewModel(UNF_BuildShopViewModel* InViewModel)
{
	if (ViewModel == InViewModel) return;

	UnbindViewModel();
	ViewModel = InViewModel;

	if (IsValid(ViewModel))
	{
		static const TCHAR* const Fields[] = {
			TEXT("bIsCostExceeded"), TEXT("CostExceededMessage"), TEXT("CurrentCost"), TEXT("MaxCost"),
			TEXT("CostWarningSerial")
		};
		WarningSerialField = ViewModel->GetFieldNotificationDescriptor().GetField(
			ViewModel->GetClass(), TEXT("CostWarningSerial"));
		for (const TCHAR* FieldName : Fields)
		{
			const UE::FieldNotification::FFieldId Field = ViewModel->GetFieldNotificationDescriptor().GetField(
				ViewModel->GetClass(), FieldName);
			if (ensure(Field.IsValid()))
			{
				ViewModel->AddFieldValueChangedDelegate(Field,
					INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleFieldChanged));
			}
		}
	}

	// 상점을 열자마자 이미 초과 상태라면 연출 없이 바로 보여준다.
	RejectedRemaining = 0.f;
	Refresh(false);
}

void UNF_BuildCostWarningPopupWidget::UnbindViewModel()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UNF_BuildCostWarningPopupWidget::HandleFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
	if (FieldId == WarningSerialField)
	{
		// 새 거절: 잠시 보여준다. 이미 떠 있으면 다시 튀어나오게 해서 눌렀다는 반응을 준다.
		RejectedRemaining = RejectedHoldDuration;
		if (bShown)
		{
			Fade = FMath::Min(Fade, 0.4f);
		}
	}
	Refresh(true);
}

void UNF_BuildCostWarningPopupWidget::Refresh(bool bAnimate)
{
	const bool bExceeded = IsValid(ViewModel) && ViewModel->IsCostExceeded();
	const bool bRejected = IsValid(ViewModel) && RejectedRemaining > 0.f;
	const bool bShouldShow = bExceeded || bRejected;
	// @Owner: 황준현 | 2026-11-30. 슬롯 가득 참처럼 코스트와 무관한 거절은 코스트 초과 표시보다 우선해서 안내한다.
	const bool bRejectedOther = bRejected && !ViewModel->GetRejectedDetail().IsEmpty();

	if (bRejectedOther)
	{
		if (Text_Message && !ViewModel->GetRejectedMessage().IsEmpty())
		{
			Text_Message->SetText(ViewModel->GetRejectedMessage());
		}
		if (Text_Detail)
		{
			Text_Detail->SetText(ViewModel->GetRejectedDetail());
		}
	}
	else if (bRejected && !bExceeded)
	{
		// Draft는 상한 안이지만 방금 고른 항목이 거절된 경우: 그 항목을 넣었을 때의 코스트를 보여준다.
		if (Text_Message && !ViewModel->GetRejectedMessage().IsEmpty())
		{
			Text_Message->SetText(ViewModel->GetRejectedMessage());
		}
		if (Text_Detail)
		{
			const int32 Rejected = ViewModel->GetRejectedCost();
			const int32 Max = ViewModel->GetMaxCost();
			Text_Detail->SetText(FText::Format(RejectedDetailFormat,
				FText::AsNumber(Rejected), FText::AsNumber(Max), FText::AsNumber(FMath::Max(0, Rejected - Max))));
		}
	}
	else if (bExceeded)
	{
		if (Text_Message)
		{
			const FText& Message = ViewModel->GetCostExceededMessage();
			if (!Message.IsEmpty())
			{
				Text_Message->SetText(Message);
			}
		}
		if (Text_Detail)
		{
			const int32 Current = ViewModel->GetCurrentCost();
			const int32 Max = ViewModel->GetMaxCost();
			Text_Detail->SetText(FText::Format(DetailFormat,
				FText::AsNumber(Current), FText::AsNumber(Max), FText::AsNumber(FMath::Max(0, Current - Max))));
		}
	}

	if (bShouldShow == bShown)
	{
		if (!bAnimate)
		{
			Fade = bShown ? 1.f : 0.f;
			ApplyFade();
		}
		return;
	}

	bShown = bShouldShow;
	if (!bAnimate)
	{
		Fade = bShown ? 1.f : 0.f;
	}
	ApplyFade();

	if (bShown)
	{
		OnCostWarningShown();
	}
	else
	{
		OnCostWarningHidden();
	}
}

void UNF_BuildCostWarningPopupWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (RejectedRemaining > 0.f)
	{
		RejectedRemaining = FMath::Max(0.f, RejectedRemaining - InDeltaTime);
		if (RejectedRemaining <= 0.f)
		{
			Refresh(true);
		}
	}

	const float Target = bShown ? 1.f : 0.f;
	if (FMath::IsNearlyEqual(Fade, Target)) return;

	const float Duration = bShown ? FadeInDuration : FadeOutDuration;
	const float Step = Duration > KINDA_SMALL_NUMBER ? InDeltaTime / Duration : 1.f;
	Fade = bShown ? FMath::Min(1.f, Fade + Step) : FMath::Max(0.f, Fade - Step);
	ApplyFade();
}

void UNF_BuildCostWarningPopupWidget::ApplyFade()
{
	// 숨김 상태에서는 Collapsed로 두고, 보일 때도 클릭은 아래 상점 화면으로 통과시킨다.
	SetVisibility(Fade > 0.f || bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SetRenderOpacity(Fade);

	const float Scale = FMath::Lerp(PopScale, 1.f, Fade);
	SetRenderScale(FVector2D(Scale, Scale));
}
