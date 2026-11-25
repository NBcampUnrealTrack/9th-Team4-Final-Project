#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_PlayerCosmeticDataAsset.generated.h"

class UCurveFloat;
enum class ENF_CustomVisualMeshType : uint8;
class UNF_CustomVisualMeshDataAsset;
class UNF_WeaponTeamColorDataAsset;

UCLASS()
class PROJECT_NF_API UNF_PlayerCosmeticDataAsset : public UDataAsset
{
	GENERATED_BODY()
	
public:
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "bIsSprintCameraEnabled (질주 카메라 연출 사용)")
	bool bIsSprintCameraEnabled = true;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "SprintCameraFarCurve (질주 시 카메라 멀어짐 커브)")
	TObjectPtr<UCurveFloat> SprintCameraFarCurve;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "bIsCrouchCameraEnabled (앉기 카메라 연출 사용)")
	bool bIsCrouchCameraEnabled = true;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "CrouchCameraCloserCurve (앉을 때 카메라 가까워짐 커브, X = 초, Y = cm)")
	TObjectPtr<UCurveFloat> CrouchCameraCloserCurve;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "CrouchCameraExtraHeight (앉을 때 카메라 높이 추가, cm, - 면 아래로)")
	float CrouchCameraExtraHeight = -25.0f;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "CrouchMoveCameraExtraHeight (앉아서 걸을 때 카메라 높이 추가, cm, - 면 아래로)")
	float CrouchMoveCameraExtraHeight = 25.0f;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "CrouchMoveCameraInterpSpeed (앉아서 걸을 때 높이 보간 빠르기)", meta = (ClampMin = "0.0"))
	float CrouchMoveCameraInterpSpeed = 5.0f;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "CameraCollisionNearSpeed (벽에 막혀 가까워질 때 빠르기)")
	float CameraCollisionNearSpeed = 30.0f;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "CameraCollisionFarSpeed (벽에서 벗어나 멀어질 때 빠르기)")
	float CameraCollisionFarSpeed = 5.0f;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "CameraVignetteCurve (비네트 페이드 커브, X = 초, Y = 세기 비율 0~1)")
	TObjectPtr<UCurveFloat> CameraVignetteCurve;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "CameraVignettePulseCurve (켜져 있는 동안 반복할 두근거림 커브, X = 한 박자 초, Y = 세기 비율)")
	TObjectPtr<UCurveFloat> CameraVignettePulseCurve;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Camera", DisplayName = "LowHealthVignetteRatio (비네트가 켜지는 HP 비율, 0~1)", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LowHealthVignetteRatio = 0.3f;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|VisualMesh")
	TMap<ENF_CustomVisualMeshType, TObjectPtr<UNF_CustomVisualMeshDataAsset>> CustomVisualMeshMap;
	
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Team", DisplayName = "TeamColorMap (팀 ID별 옷 색, 키는 1부터)")
	TMap<int32, FLinearColor> TeamColorMap;
	
	//추가: 용검 메쉬·바꿀 머티리얼·팀별 색 (검 VFX 색도 여기 TeamColorMap 사용)
	UPROPERTY(EditAnywhere, Category = "Cosmetic|Team", DisplayName = "SwordTeamColorData (용검 메쉬·머티리얼·팀 색 설정)")
	TObjectPtr<UNF_WeaponTeamColorDataAsset> SwordTeamColorData;
};
