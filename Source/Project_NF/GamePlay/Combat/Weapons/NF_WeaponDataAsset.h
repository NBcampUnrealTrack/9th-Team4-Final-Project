#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_WeaponTypes.h"
#include "Data/Enum/NF_ItemTypes.h"
#include "GamePlay/BuildSystem/Data/NF_BuildItemSourceDataAsset.h"
#include "NF_WeaponDataAsset.generated.h"

UENUM(BlueprintType)
enum class ENF_FireMode : uint8
{
	None,
	SemiAutomatic	UMETA(DisplayName="Semi Automatic"),
	Automatic		UMETA(DisplayName="Automatic")
};

UENUM(BlueprintType)
enum class ENF_ZoomMode : uint8
{
	None,
	Aim,
	Scope
};

UCLASS()
class PROJECT_NF_API UNF_WeaponDataAsset : public UNF_BuildItemSourceDataAsset
{
	GENERATED_BODY()
	
public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Build")
	TSubclassOf<ANF_WeaponBase> WeaponClass;

	virtual bool GetBuildItemData_Implementation(FNF_BuildItemData& OutData) const override;

	// 빌드 상점 툴팁에 표시할 설명. 수치는 아래 값에서 자동으로 표시되므로 적지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI", meta=(MultiLine=true))
	FText Description;
	
	virtual FText GetBuildItemDescription() const override { return Description; }
	virtual void GetBuildItemStatLines(TArray<FText>& OutLines) const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	int32 Cost = 0;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
	ENF_ItemType ItemType = ENF_ItemType::Weapon;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon")
	ENF_WeaponType WeaponType = ENF_WeaponType::None;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon")
	ENF_FireMode FireMode = ENF_FireMode::None;

	// 무기 메시에서 투사체가 발사되는 소켓.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon")
	FName MuzzleSocketName = TEXT("Muzzle");

	// 무기별 발사 사운드. 재생할 에셋이 없으면 None으로 둔다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="FireEffects")
	TObjectPtr<class USoundBase> FireSound = nullptr;

	// 빈 탄창으로 발사를 시도할 때 재생할 사운드. None이면 재생하지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="FireEffects")
	TObjectPtr<class USoundBase> EmptyFireSound = nullptr;

	// MuzzleSocketName 소켓에서 재생할 나이아가라 머즐 플래시. 일회성 시스템을 지정한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="FireEffects")
	TObjectPtr<class UNiagaraSystem> MuzzleFlash = nullptr;

	// 무기별 발사 카메라 흔들림 클래스. 사용하지 않으면 None으로 둔다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="FireEffects")
	TSubclassOf<class UNF_WeaponCameraShakeBase> FireCameraShakeClass;

	// 발사 시 반동 크기
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="FireEffects", meta=(ClampMin="0.0"))
	float RecoilPitch = 0.1f;

	// 발사 시 반동 무작위 범위
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="FireEffects", meta=(ClampMin="0.0"))
	FVector2D RecoilPitchRandomRange = FVector2D(0.8f, 1.2f);

	// 한 발당 좌우 반동 입력의 최대 변화량. 실제 회전에는 컨트롤러 감도가 적용된다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="FireEffects", meta=(ClampMin="0.0"))
	float RecoilYawStep = 0.3f;

	// 좌우 누적 반동 입력 범위: -Limit ~ +Limit. 각도 단위가 아니다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="FireEffects", meta=(ClampMin="0.0"))
	float RecoilYawLimit = 1.5f;

	// 환경 명중 및 대상별 파티클이 None일 때 사용할 일회성 Cascade 파티클.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ProjectileHitEffects|Particle")
	TObjectPtr<class UParticleSystem> DefaultImpactParticle = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ProjectileHitEffects|Particle")
	TObjectPtr<class UParticleSystem> BossImpactParticle = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ProjectileHitEffects|Particle")
	TObjectPtr<class UParticleSystem> MonsterImpactParticle = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ProjectileHitEffects|Particle")
	TObjectPtr<class UParticleSystem> PlayerImpactParticle = nullptr;

	// 환경 명중 및 대상별 사운드가 None일 때 사용할 명중 사운드.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ProjectileHitEffects|Sound")
	TObjectPtr<class USoundBase> DefaultImpactSound = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ProjectileHitEffects|Sound")
	TObjectPtr<class USoundBase> BossImpactSound = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ProjectileHitEffects|Sound")
	TObjectPtr<class USoundBase> MonsterImpactSound = nullptr;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ProjectileHitEffects|Sound")
	TObjectPtr<class USoundBase> PlayerImpactSound = nullptr;

	// 무기별 명중 로컬 사운드.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ValidHitEffects")
	TObjectPtr<class USoundBase> HitSound = nullptr;
	
	// 무기별 재장전 사운드. 재생할 에셋이 없으면 None으로 둔다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="ReloadEffects")
	TObjectPtr<class USoundBase> ReloadSound = nullptr;
	
	// 스코프 카메라를 부착할 무기 메시 소켓.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Zoom")
	FName ScopeSocketName = TEXT("Scope");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Zoom")
	ENF_ZoomMode ZoomMode = ENF_ZoomMode::None;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Zoom", meta=(ClampMin="90.0", ClampMax="180.0", EditCondition="ZoomMode != ENF_ZoomMode::None"))
	float ZoomFieldOfView = 90.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Zoom", meta=(ClampMin="0.0", EditCondition="ZoomMode != ENF_ZoomMode::None"))
	float ZoomInterpSpeed = 12.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Zoom", meta=(ClampMin="0.01", ClampMax="1.0", EditCondition="ZoomMode != ENF_ZoomMode::None"))
	float ZoomSensitivityMultiplier = 0.7f;
	
	// Aim 모드에서 FOV와 함께 스프링 암 거리/오프셋을 변경한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Zoom", meta=(EditCondition="ZoomMode == ENF_ZoomMode::Aim"))
	bool bOverrideZoomSpringArm = false;

	// 기존 거리에 더할 값. 음수는 가까이, 양수는 멀리 이동한다. 직렬화 이름은 유지한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Zoom", meta=(DisplayName="Zoom Arm Length Offset", Units="cm", EditCondition="ZoomMode == ENF_ZoomMode::Aim && bOverrideZoomSpringArm"))
	float ZoomTargetArmLength = 0.f;

	// 기존 SocketOffset에 더할 값. Y는 좌우, Z는 높이를 조절한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Zoom", meta=(Units="cm", EditCondition="ZoomMode == ENF_ZoomMode::Aim && bOverrideZoomSpringArm"))
	FVector ZoomSocketOffset = FVector(70.f, 0.f, 0.f);

	// 스코프 시 캐릭터, 무기 메시 숨김 여부
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Zoom", meta=(EditCondition="ZoomMode == ENF_ZoomMode::Scope"))
	bool bHideMeshesWhileScoped = true;

	// Keep the serialized name to preserve existing asset overrides; attachment now uses ScopeSocketName.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Zoom", meta=(DisplayName="Attach Scope Camera To Scope Socket", EditCondition="ZoomMode == ENF_ZoomMode::Scope"))
	bool bAttachScopeCameraToMuzzle = true;
	
	// 지정하면 BP의 메시/머티리얼 대신 이 DA의 외형을 적용한다. None이면 기존 BP 설정 유지.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance")
	TObjectPtr<class UStaticMesh> WeaponMesh;

	// 배열 인덱스 = 메시의 머티리얼 슬롯 인덱스. None 또는 생략한 슬롯은 메시 기본값 사용.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Appearance",
		meta=(EditCondition="WeaponMesh != nullptr"))
	TArray<TObjectPtr<class UMaterialInterface>> WeaponMaterials;

	// 장착 시 로컬 플레이어 화면에 표시할 위젯. None이면 표시하지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI")
	TSubclassOf<class UUserWidget> CrosshairWidgetClass;
	
	// Replaces the normal crosshair while zooming in Scope mode. None keeps the normal crosshair.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI", meta=(EditCondition="ZoomMode == ENF_ZoomMode::Scope"))
	TSubclassOf<class UUserWidget> ScopeWidgetClass;
	
	// 데미지
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon")
	float Damage = 10.f;
	
	// 연사력 (RPM)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon")
	float RoundsPerMinute = 300.f;

	// 탄창 크기
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon")
	int32 MagazineSize = 12;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Projectile")
	TSubclassOf<class ANF_WeaponProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly,	BlueprintReadOnly, Category="Projectile")
	float ProjectileSpeed = 20000.f;

	// 발사 한 번에 나가는 투사체 수 (샷건 전용)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Projectile")
	int32 ProjectilesPerShot = 1;

	// 카메라 조준점으로 향하는 발사 방향 기준 퍼짐 반각 (샷건 전용)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Projectile",
		meta=(ClampMin="0.0", ClampMax="90.0", Units="deg"))
	float SpreadAngleDegrees = 0.f;

	// 최대 탄 퍼짐 각도
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Projectile|FiringSpread",
		meta=(ClampMin="0.0", ClampMax="90.0", Units="deg"))
	float MaxFiringSpreadAngleDegrees = 2.f;

	// 발사당 탄 퍼짐 증가량
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Projectile|FiringSpread",
		meta=(ClampMin="0.0", ClampMax="1.0"))
	float SpreadPerShot = 0.35f;

	// 초당 탄 퍼짐 회복량
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Projectile|FiringSpread", meta=(ClampMin="0.0"))
	float SpreadRecoverySpeed = 3.f;
	
	// 카메라 조준점 탐색 거리 = ProjectileSpeed * LifeSpan
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Projectile",
		meta=(ClampMin="1.0", Units="cm"))
	float AimTraceDistance = 10000.f;

	// 카메라 조준점 탐색용 스피어 트레이스 반지름. 0이면 라인 트레이스와 동일하게 동작한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Projectile",
		meta=(ClampMin="0.0", Units="cm"))
	float AimTraceRadius = 0.f;
};
