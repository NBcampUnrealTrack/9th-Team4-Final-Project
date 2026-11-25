#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_SpawnActorComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNF_PayloadActorSpawned, AActor*, SpawnedActor);

// 공통 실행 액터가 기폭 시 호출하는 서버 전용 액터 생성 컴포넌트.
UCLASS(ClassGroup=(NF), BlueprintType, meta=(BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_SpawnActorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_SpawnActorComponent();

	bool HasValidSettings() const;

	// 투사체 미리보기에 표시할 중력장 반경.
	UFUNCTION(BlueprintPure, Category="NF|Spawn Actor")
	float GetPayloadRadius() const;

	// 지정 위치에 액터를 한 번 생성하고, 중력장이 있으면 시작한다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="NF|Spawn Actor")
	AActor* SpawnAtTransform(AActor* SourceAvatar, const FTransform& Transform);

	// 착탄 후 생성할 복제 가능한 액터 클래스.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="NF|Spawn Actor")
	TSubclassOf<AActor> ActorClass;

	// 착탄 위치를 기준으로 적용할 위치·회전·크기 보정.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="NF|Spawn Actor")
	FTransform SpawnOffset = FTransform::Identity;

	// 생성 액터의 안전 수명. 중력장의 실제 지속시간보다 짧게 잘리지는 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="NF|Spawn Actor", meta=(ClampMin="0.1", Units="s"))
	float SpawnedActorLifetime = 10.f;

	UPROPERTY(BlueprintAssignable, Category="NF|Spawn Actor")
	FNF_PayloadActorSpawned OnActorSpawned;

	UFUNCTION(BlueprintPure, Category="NF|Spawn Actor")
	AActor* GetSpawnedActor() const { return Spawned.Get(); }

private:
	// 중복 기폭이나 생성 콜백의 재진입으로 다시 생성되는 것을 막는다.
	bool bSpawnRequested = false;

	// 생성 결과를 보관한다. 투사체 종료 시 함께 제거하지 않는다.
	UPROPERTY(Transient) TObjectPtr<AActor> Spawned;
};
