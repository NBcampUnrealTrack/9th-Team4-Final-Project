#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/NetSerialization.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "GamePlay/Weapons/Data/NF_WeaponSpreadState.h"
#include "NF_WeaponBase.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FNF_OnCurrentAmmoChanged, int32 /* CurrentAmmo */);
DECLARE_MULTICAST_DELEGATE(FNF_OnWeaponDataChanged);

UCLASS()
class PROJECT_NF_API ANF_WeaponBase : public AActor, public INF_BuildWeaponDataReceiver
{
	GENERATED_BODY()
	
public:	
	ANF_WeaponBase();
	
	FNF_OnCurrentAmmoChanged OnCurrentAmmoChanged;
	FNF_OnWeaponDataChanged OnWeaponDataChanged;
	
	virtual bool ApplyBuildWeaponData(UNF_WeaponDataAsset* NewData) override;
	virtual void OnRep_Owner() override;
	
	virtual void OnConstruction(const FTransform& Transform) override;	// 에디터에서 적용
	virtual void PostInitializeComponents() override;					// 게임 실행 시 적용
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	
	UFUNCTION(BlueprintCallable, Category="Weapon")
	void StartFire();

	UFUNCTION(BlueprintCallable, Category="Weapon")
	void StopFire();

	UFUNCTION(BlueprintCallable, Category="Weapon")
	void Reload();
	
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Weapon")
	void CancelReload();

	UFUNCTION(BlueprintPure, Category="Weapon")
	bool CanReload() const;

	UFUNCTION(BlueprintPure, Category="Weapon")
	bool IsReloading() const { return bIsReloading; }
	
	virtual bool FireProjectile();
	virtual bool HasPendingShots() const { return false; }
	virtual void CancelPendingShots() {}
	// 서버에서 판정하고, 소유 클라이언트에서만 빈 탄창 사운드를 재생한다.
	void PlayEmptyFireSound();
	virtual bool CanFire() const;
	virtual float GetFireInterval() const;
	float GetRemainingFireDelay() const;

	UFUNCTION(BlueprintPure, Category="Weapon|Recoil")
	float GetRecoilMultiplier() const { return RecoilMultiplier; }

	// 서버의 패시브 로직에서 최종 배율을 설정한다. 기본 반동으로 복원할 때는 1을 전달한다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="Weapon|Recoil")
	void SetRecoilMultiplier(float NewMultiplier);

	UFUNCTION(BlueprintPure, Category="Weapon|Spread")
	float GetCurrentSpreadFraction() const;
	class UStaticMeshComponent* GetWeaponMesh() const { return WeaponMeshComponent; }
	FName GetMuzzleSocketName() const;
	FName GetScopeSocketName() const;

	// 카메라 조준점 계산에 성공하면 true. 미충돌 시 AimHit은 비어 있다.
	bool ResolveAimPoint(FVector& AimPoint, FHitResult& AimHit, bool bDrawDebug = false) const;
	bool QueryShotObstruction(FVector& BlockedLocation) const;

	UFUNCTION(BlueprintPure, Category="Weapon")
	int32 GetCurrentAmmo() const { return CurrentAmmo; }

	UFUNCTION(BlueprintPure, Category="Weapon")
	const class UNF_WeaponDataAsset* GetWeaponData() const { return WeaponData; }
	
	class UNF_InteractionPopUpComponent* GetReloadPopUpComponent() const { return ReloadPopUpComponent.Get(); }
	
protected:
	// 투사체 생성 성공 시 AmmoCost만큼 탄약을 차감하고 발사 연출/이벤트를 처리한다.
	bool SpawnShotProjectiles(bool bLastRound, int32 AmmoCost);
	void SetCurrentAmmo(int32 NewAmmo);

	void FinishReload();
	FVector GetFireDirection(const FTransform& MuzzleTransform) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<class UStaticMeshComponent> WeaponMeshComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon", ReplicatedUsing=OnRep_WeaponData)
	TObjectPtr<class UNF_WeaponDataAsset> WeaponData;
	
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Weapon", ReplicatedUsing=OnRep_CurrentAmmo)
	int32 CurrentAmmo = 0;

	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category="Weapon")
	bool bIsReloading = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|UI|Reload", meta = (NoEditInline))
	TObjectPtr<UNF_InteractionPopUpComponent> ReloadPopUpComponent;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weapon|Recoil", Replicated)
	float RecoilMultiplier = 1.f;
	
private:
	UFUNCTION(Client, Unreliable)
	void ClientRPCPlayEmptyFireSound(class USoundBase* Sound);

	// 총알 액터의 수명과 무관하게 발사 정보를 전달한다. 각 화면은 총구부터 로컬 이동한다.
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayProjectiles(UNF_WeaponDataAsset* ShotData, const FTransform& MuzzleTransform,
		const TArray<FVector_NetQuantizeNormal>& Directions, float ShotSpeed);

	friend class FNF_WeaponPassivesTest;
	friend class FNF_WeaponSMGBurstTest;
	friend class UNFGA_WeaponReload;
	void ApplyWeaponAppearance();
	void RefreshEquippedPresentation();
	double GetSpreadServerTime() const;

	UPROPERTY(Replicated)
	FNF_WeaponSpreadState FiringSpread;
	UFUNCTION()
	void OnRep_WeaponData();

	UFUNCTION()
	void OnRep_CurrentAmmo();

	double LastFireTime = -1.e30;
};
