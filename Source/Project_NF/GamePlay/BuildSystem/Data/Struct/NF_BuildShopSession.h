#pragma once

#include "CoreMinimal.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"

class AActor;
class APlayerController;
class ANF_BuildShopZone;
class UAbilitySystemComponent;

// @Owner: 황준현 | 2026-11-13
// 서버 세션의 컨트롤러/상호작용 태그 수명을 소유한다.
// CurrentShop 복제와 RPC는 소유 Pawn의 BuildComponent에 유지한다.
struct PROJECT_NF_API FNF_BuildShopSession
{
	static bool CanStart(AActor* Owner, ANF_BuildShopZone* Shop);
	bool MatchesController(AActor* Owner) const;
	bool IsActive() const { return Controller.IsValid() || bOwnsInteractionTag; }
	bool CanApply(AActor* Owner, ANF_BuildShopZone* Shop) const;
	bool CanContinue(AActor* Owner, ANF_BuildShopZone* Shop, UAbilitySystemComponent* AbilitySystem) const;
	void Begin(AActor* Owner, UAbilitySystemComponent* AbilitySystem);
	void End();
	static void NotifyLocalState(AActor* Owner, ENF_BuildShopUIState State);

private:
	TWeakObjectPtr<APlayerController> Controller;
	TWeakObjectPtr<UAbilitySystemComponent> InteractionAbilitySystem;
	bool bOwnsInteractionTag = false;
};
