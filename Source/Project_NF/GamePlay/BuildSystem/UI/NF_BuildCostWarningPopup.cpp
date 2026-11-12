// NF_BuildCostWarningPopup.cpp

#include "GamePlay/BuildSystem/UI/NF_BuildCostWarningPopup.h"

#include "Components/TextBlock.h"
#include "UI/ViewModel/BuildShop/NF_BuildShopViewModel.h"

void UNF_BuildCostWarningPopup::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Refresh(false);
}

void UNF_BuildCostWarningPopup::NativeDestruct()
{
	UnbindViewModel();
	Super::NativeDestruct();
}

void UNF_BuildCostWarningPopup::SetShopViewModel(UNF_BuildShopViewModel* InViewModel)
{
	if (ViewModel == InViewModel) return;

	UnbindViewModel();
	ViewModel = InViewModel;

	if (IsValid(ViewModel))
	{
		static const TCHAR* const Fields[] = {
			TEXT("bIsCostExceeded"), TEXT("CostExceededMessage"), TEXT("CurrentCost"), TEXT("MaxCost")
		};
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
	Refresh(false);
}

void UNF_BuildCostWarningPopup::UnbindViewModel()
{
	if (IsValid(ViewModel))
	{
		ViewModel->RemoveAllFieldValueChangedDelegates(this);
	}
	ViewModel = nullptr;
}

void UNF_BuildCostWarningPopup::HandleFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
	Refresh(true);
}

void UNF_BuildCostWarningPopup::Refresh(bool bAnimate)
{
	const bool bExceeded = IsValid(ViewModel) && ViewModel->IsCostExceeded();

	if (bExceeded)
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

	if (bExceeded == bShown)
	{
		if (!bAnimate)
		{
			Fade = bShown ? 1.f : 0.f;
			ApplyFade();
		}
		return;
	}

	bShown = bExceeded;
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

void UNF_BuildCostWarningPopup::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const float Target = bShown ? 1.f : 0.f;
	if (FMath::IsNearlyEqual(Fade, Target)) return;

	const float Duration = bShown ? FadeInDuration : FadeOutDuration;
	const float Step = Duration > KINDA_SMALL_NUMBER ? InDeltaTime / Duration : 1.f;
	Fade = bShown ? FMath::Min(1.f, Fade + Step) : FMath::Max(0.f, Fade - Step);
	ApplyFade();
}

void UNF_BuildCostWarningPopup::ApplyFade()
{
	// 숨김 상태에서는 Collapsed로 두고, 보일 때도 클릭은 아래 상점 화면으로 통과시킨다.
	SetVisibility(Fade > 0.f || bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	SetRenderOpacity(Fade);

	const float Scale = FMath::Lerp(PopScale, 1.f, Fade);
	SetRenderScale(FVector2D(Scale, Scale));
}
