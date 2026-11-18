#include "UI/Widget/NF_CrosshairWidget.h"

#include "Components/Widget.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "Player/MotionMatching/Component/MotionMatchingComponent.h"

void UNF_CrosshairWidget::SetMaxRadius(float InValue)
{
	MaxRadius = FMath::Max(0.f, InValue);
	UpdateCrosshairLayout();
}

void UNF_CrosshairWidget::UpdateRadius(float InValue)
{
	Radius = FMath::Clamp(InValue, 0.f, 1.f);
	UpdateCrosshairLayout();
}

void UNF_CrosshairWidget::NotifyShotFired()
{
	// The cue may arrive before property replication; NativeTick picks up the snapshot.
	RefreshWeaponSpread();
}

void UNF_CrosshairWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	UpdateCrosshairLayout();
}

void UNF_CrosshairWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	CurrentMovementSpread = 0.f;
	RefreshWeaponSpread();
	UpdateCrosshairLayout();
	UpdateCrosshairVisibility();
}

void UNF_CrosshairWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshWeaponSpread(InDeltaTime);
	UpdateCrosshairVisibility();
}

void UNF_CrosshairWidget::RefreshWeaponSpread(float DeltaTime)
{
	if (IsDesignTime()) return;
	const APawn* Pawn = GetOwningPlayerPawn();
	const UNF_WeaponComponent* Weapons = Pawn ? Pawn->FindComponentByClass<UNF_WeaponComponent>() : nullptr;
	const ANF_WeaponBase* Weapon = Weapons ? Weapons->GetEquippedWeapon() : nullptr;
	if (!IsValid(Weapon))
	{
		CurrentMovementSpread = 0.f;
		UpdateRadius(0.f);
		return;
	}

	const ACharacter* Character = Cast<ACharacter>(Pawn);
	const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	const UMotionMatchingComponent* MotionMatching = Pawn->FindComponentByClass<UMotionMatchingComponent>();
	const float SpeedFraction = FMath::Clamp(
		static_cast<float>(Pawn->GetVelocity().Size2D()) / FMath::Max(1.f, MovementReferenceSpeed), 0.f, 1.f);
	const float InAirSpread = Movement && Movement->IsFalling() ? AirborneSpread : 0.f;
	const float InTraversalSpread = MotionMatching && MotionMatching->IsDoingTraversalAction() ? TraversalSpread : 0.f;
	// Traversal may also count as falling; avoid stacking both state penalties.
	const float TargetMovementSpread = FMath::Clamp(
		SpeedFraction * MaxMovementSpread + FMath::Max(InAirSpread, InTraversalSpread), 0.f, 1.f);
	if (DeltaTime > 0.f)
	{
		const float InterpSpeed = TargetMovementSpread > CurrentMovementSpread
			? MovementSpreadExpandSpeed : MovementSpreadRecoverySpeed;
		CurrentMovementSpread = FMath::FInterpTo(
			CurrentMovementSpread, TargetMovementSpread, DeltaTime, InterpSpeed);
	}

	// Keep firing feedback immediate and smooth only the cosmetic movement contribution.
	UpdateRadius(Weapon->GetCurrentSpreadFraction() + CurrentMovementSpread);
}

void UNF_CrosshairWidget::UpdateCrosshairLayout()
{
	const float Distance = FMath::Max(0.f, CenterGap)
		+ FMath::Max(0.f, MaxRadius) * FMath::Clamp(Radius, 0.f, 1.f);
	
	if (CrosshairTop)
	{
		CrosshairTop->SetRenderTranslation(FVector2D(0.f, -Distance));
	}
	if (CrosshairBottom)
	{
		CrosshairBottom->SetRenderTranslation(FVector2D(0.f, Distance));
	}
	if (CrosshairLeft)
	{
		CrosshairLeft->SetRenderTranslation(FVector2D(-Distance, 0.f));
	}
	if (CrosshairRight)
	{
		CrosshairRight->SetRenderTranslation(FVector2D(Distance, 0.f));
	}
}

void UNF_CrosshairWidget::UpdateCrosshairVisibility()
{
	if (IsDesignTime()) return;

	const APlayerController* Controller = GetOwningPlayer();

	bool bShowCrosshair = false;

	if (IsValid(Controller) && Controller->IsLocalController())
	{
		const AHUD* HUD = Controller->GetHUD();

		bShowCrosshair =IsValid(GetOwningPlayerPawn()) &&!Controller->bShowMouseCursor;

		if (IsValid(HUD) && !HUD->bShowHUD)
		{
			bShowCrosshair = false;
		}
	}

	if (UWidget* RootWidget = GetRootWidget())
	{
		ESlateVisibility NewVisibility = ESlateVisibility::Hidden;

		if (bShowCrosshair)
		{
			NewVisibility = ESlateVisibility::HitTestInvisible;
		}

		RootWidget->SetVisibility(NewVisibility);
	}
}
