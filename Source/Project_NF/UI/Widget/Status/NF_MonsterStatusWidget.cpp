#include "NF_MonsterStatusWidget.h"

#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "INotifyFieldValueChanged.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "UI/ViewModel/GamePlay/NF_MonsterStatusViewModel.h"

TSharedRef<SWidget> UNF_MonsterStatusWidget::RebuildWidget()
{
	EnsureNativeLayout();
	return Super::RebuildWidget();
}

void UNF_MonsterStatusWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnsureNativeLayout();
	if (!IsValid(ViewModel) && ObservedMonster.IsValid()) BindObservedMonster();
	RefreshDisplay();
}

void UNF_MonsterStatusWidget::NativeDestruct()
{
	UnbindViewModel();
	Super::NativeDestruct();
}

void UNF_MonsterStatusWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	UpdateDistanceScale();
}

void UNF_MonsterStatusWidget::UpdateDistanceScale()
{
	const ANF_Monster* Monster = ObservedMonster.Get();
	if (!IsValid(Monster)) return;

	const APlayerController* Controller = GetOwningPlayer();
	if (!IsValid(Controller))
	{
		const UWorld* World = GetWorld();
		Controller = World ? World->GetFirstPlayerController() : nullptr;
	}
	if (!IsValid(Controller) || !IsValid(Controller->PlayerCameraManager)) return;

	const float Distance = FVector::Dist(Controller->PlayerCameraManager->GetCameraLocation(), Monster->GetActorLocation());
	const float FarDistance = FMath::Max(MinScaleDistance, FullScaleDistance + 1.0f);
	const float Alpha = FMath::Clamp((Distance - FullScaleDistance) / (FarDistance - FullScaleDistance), 0.0f, 1.0f);
	ApplyDistanceScale(FMath::Lerp(1.0f, MinScale, Alpha));
}

void UNF_MonsterStatusWidget::ApplyDistanceScale(float NewScale)
{
	if (FMath::IsNearlyEqual(CurrentDistanceScale, NewScale, 0.005f)) return;

	CurrentDistanceScale = NewScale;
	if (UWidget* Root = WidgetTree ? WidgetTree->RootWidget : nullptr)
	{
		// Scale around the widget center, which the widget component pins above the monster.
		Root->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		Root->SetRenderScale(FVector2D(NewScale, NewScale));
	}
}

void UNF_MonsterStatusWidget::EnsureNativeLayout()
{
	if (TXT_MonsterName && PB_Health) return;
	if (WidgetTree->RootWidget) return;

	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("MonsterStatusRoot"));
	WidgetTree->RootWidget = Root;
	TXT_MonsterName = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TXT_MonsterName"));
	PB_Health = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("PB_Health"));
	TXT_MonsterName->SetJustification(ETextJustify::Center);
	Root->AddChildToVerticalBox(TXT_MonsterName)->SetHorizontalAlignment(HAlign_Fill);
	PB_Health->SetFillColorAndOpacity(FLinearColor(0.8f, 0.05f, 0.05f, 1.0f));
	Root->AddChildToVerticalBox(PB_Health);
}

void UNF_MonsterStatusWidget::ObserveMonster(ANF_Monster* Monster)
{
	UnbindViewModel();
	ObservedMonster = Monster;
	BindObservedMonster();
}

void UNF_MonsterStatusWidget::RefreshMonsterName()
{
	const ANF_Monster* Monster = ObservedMonster.Get();
	if (IsValid(ViewModel) && IsValid(Monster) && !Monster->IsDead())
	{
		ViewModel->SetUnitName(Monster->GetMonsterDisplayName());
	}
}

void UNF_MonsterStatusWidget::SetStatusSnapshot(const FText& Name, float Health, float MaxHealth)
{
	if (IsValid(ViewModel))
	{
		ViewModel->SetStatusSnapshot(Name, Health, MaxHealth);
	}
}

void UNF_MonsterStatusWidget::BindObservedMonster()
{
	ANF_Monster* Monster = ObservedMonster.Get();
	if (!IsValid(Monster)) return;

	ViewModel = NewObject<UNF_MonsterStatusViewModel>(this);
	FText StatusName;
	float StatusHealth = 0.0f;
	float StatusMaxHealth = 0.0f;
	if (Monster->TryGetStatusOverride(StatusName, StatusHealth, StatusMaxHealth))
	{
		SetStatusSnapshot(StatusName, StatusHealth, StatusMaxHealth);
	}
	else if (!Monster->IsDead())
	{
		ViewModel->SetObservedUnit(Monster->GetAbilitySystemComponent(), Monster->GetMonsterDisplayName());
	}
	const auto& Descriptor = ViewModel->GetFieldNotificationDescriptor();
	HealthFieldId = Descriptor.GetField(ViewModel->GetClass(), TEXT("GetHealthPercent"));
	NameFieldId = Descriptor.GetField(ViewModel->GetClass(), TEXT("UnitName"));
	if (HealthFieldId.IsValid())
	{
		HealthChangedHandle = ViewModel->AddFieldValueChangedDelegate(HealthFieldId,
			INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelChanged));
	}
	if (NameFieldId.IsValid())
	{
		NameChangedHandle = ViewModel->AddFieldValueChangedDelegate(NameFieldId,
			INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelChanged));
	}
	RefreshDisplay();
}

void UNF_MonsterStatusWidget::UnbindViewModel()
{
	if (IsValid(ViewModel))
	{
		if (HealthChangedHandle.IsValid()) ViewModel->RemoveFieldValueChangedDelegate(HealthFieldId, HealthChangedHandle);
		if (NameChangedHandle.IsValid()) ViewModel->RemoveFieldValueChangedDelegate(NameFieldId, NameChangedHandle);
		ViewModel->ClearObservedUnit();
	}
	HealthChangedHandle.Reset();
	NameChangedHandle.Reset();
	HealthFieldId = UE::FieldNotification::FFieldId();
	NameFieldId = UE::FieldNotification::FFieldId();
	ViewModel = nullptr;
}

void UNF_MonsterStatusWidget::HandleViewModelChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
	if (Object == ViewModel.Get()) RefreshDisplay();
}

void UNF_MonsterStatusWidget::RefreshDisplay()
{
	EnsureNativeLayout();
	if (!IsValid(ViewModel)) return;
	if (TXT_MonsterName) TXT_MonsterName->SetText(ViewModel->GetUnitName());
	if (PB_Health) PB_Health->SetPercent(ViewModel->GetHealthPercent());
}
