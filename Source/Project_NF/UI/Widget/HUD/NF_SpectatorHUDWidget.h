#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "NF_SpectatorHUDWidget.generated.h"

class ANF_PlayerState;
class APawn;
class APlayerState;
class UAbilitySystemComponent;
class UWidget;
class UNF_DeathStatusViewModel;
class UNF_PlayerStatusViewModel;
class UNF_PlayerStatusWidget;

UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_SpectatorHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void RefreshSpectator();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void ClearTarget();
	void SetTargetVisible(bool bVisible);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> TargetPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> WaitingForTargetText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUserWidget> SpectatorHeaderWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UNF_PlayerStatusWidget> PlayerStatusWidget;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUserWidget> DeathStatusWidget;

	// 메인 HUD와 같은 킬로그 VM(ViewModelSubsystem 소유)을 공유한다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUserWidget> KillFeedWidget;

	UPROPERTY(Transient)
	TObjectPtr<UNF_PlayerStatusViewModel> TargetStatusVM;

	UPROPERTY(Transient)
	TObjectPtr<UNF_DeathStatusViewModel> DeathStatusVM;

	TWeakObjectPtr<APlayerState> BoundViewerState;
	TWeakObjectPtr<APawn> BoundTargetPawn;
	TWeakObjectPtr<ANF_PlayerState> BoundTargetState;
	TWeakObjectPtr<UAbilitySystemComponent> BoundTargetASC;
	FString BoundTargetName;
};