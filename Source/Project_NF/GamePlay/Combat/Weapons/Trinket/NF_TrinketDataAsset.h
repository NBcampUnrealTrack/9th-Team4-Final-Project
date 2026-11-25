#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_TrinketDataAsset.generated.h"

class UStaticMesh;
class USkeletalMesh;
class UTexture2D;

// 무기에 매다는 외형 전용 악세사리 하나.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_TrinketDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI")
	TSoftObjectPtr<UTexture2D> Icon;

	// 흔들리지 않는 악세사리용. SkeletalMesh가 지정되면 무시된다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance")
	TObjectPtr<UStaticMesh> Mesh;

	// 흔들리는 악세사리용. 지정하면 Mesh보다 우선한다. 메시에 PhysicsAsset이 있어야 흔들린다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance")
	TObjectPtr<USkeletalMesh> SkeletalMesh;

	// 이 본과 그 아래 본들만 물리로 흔든다. 그 위의 본은 소켓에 고정된다. None이면 흔들지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance", meta=(EditCondition="SkeletalMesh != nullptr"))
	FName PhysicsRootBone;

	// 메시 피벗 보정용. 무기별 장착 위치(FNF_TrinketMount::Offset) 안쪽에 먼저 적용된다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance")
	FTransform MeshTransform = FTransform::Identity;
};
