#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_GravityField.generated.h"

class UNF_GravityFieldComponent;
class UNiagaraComponent;

// 투사체와 별도로 유지되며, 중력장 동작과 Niagara 연출을 연결하는 액터.
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_GravityField : public AActor
{
	GENERATED_BODY()

public:
	ANF_GravityField();

	// 범위 내 적 탐색·당김·지속시간 처리.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="NF|Components")
	TObjectPtr<UNF_GravityFieldComponent> GravityField;

	// BP에서 지정할 중력장 이펙트.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="NF|Components")
	TObjectPtr<UNiagaraComponent> Niagara;

protected:
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintImplementableEvent, BlueprintCosmetic, Category="NF|Gravity Field")
	void FieldVisualStarted();

	UFUNCTION(BlueprintImplementableEvent, BlueprintCosmetic, Category="NF|Gravity Field")
	void FieldVisualStopped();

	// 당김 종료 후 남은 이펙트가 사라질 여유 시간.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Lifetime", meta=(ClampMin="0.1", Units="s"))
	float CleanupDelay = .5f;

private:
	// 컴포넌트의 시작·종료를 연출에 연결한다.
	UFUNCTION() void HandleStarted();

	UFUNCTION() void HandleStopped();

	// 연출 이벤트 중복 호출 방지.
	bool bVisualStarted = false;
	bool bVisualStopped = false;
};
