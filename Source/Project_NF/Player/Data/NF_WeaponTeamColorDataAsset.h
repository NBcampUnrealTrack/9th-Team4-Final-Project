#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_WeaponTeamColorDataAsset.generated.h"

class UStaticMesh;

//추가: 팀 색으로 바꿀 머티리얼 한 곳 (슬롯 + Vector 파라미터)
USTRUCT(BlueprintType)
struct FNF_TeamColorMaterialTarget
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, DisplayName = "MaterialSlotName (슬롯 이름, 비우면 모든 슬롯)")
	FName MaterialSlotName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, DisplayName = "ColorParameterName (바꿀 Vector 파라미터 이름)")
	FName ColorParameterName = "Emissive Color";

	UPROPERTY(EditAnywhere, BlueprintReadOnly, DisplayName = "ColorIntensity (팀 색에 곱할 밝기)", meta = (ClampMin = "0.0"))
	float ColorIntensity = 1.0f;
};


//추가: 무기 하나의 팀 색 설정. 무기 메쉬를 바꾸면 이 데이터만 새로 만들어 연결
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_WeaponTeamColorDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, DisplayName = "WeaponMesh (비우면 컴포넌트의 기존 메쉬 유지)")
	TObjectPtr<UStaticMesh> WeaponMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, DisplayName = "MaterialTargets (팀 색으로 바꿀 머티리얼 목록)")
	TArray<FNF_TeamColorMaterialTarget> MaterialTargets;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, DisplayName = "TeamColorMap (팀 ID별 색, 키는 1부터, 없는 팀은 옷 팀 색 사용)")
	TMap<int32, FLinearColor> TeamColorMap;
};
