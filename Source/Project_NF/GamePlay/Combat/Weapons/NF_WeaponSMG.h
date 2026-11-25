#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "NF_WeaponSMG.generated.h"

// 점사 예약은 서버에서만 유지하며, 발사 간격은 발사 GA가 관리한다.
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_WeaponSMG : public ANF_WeaponBase
{
	GENERATED_BODY()

public:
	virtual bool FireProjectile() override;
	virtual float GetFireInterval() const override;
	virtual bool HasPendingShots() const override { return PendingShots > 0; }
	virtual void CancelPendingShots() override;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Burst", meta = (ClampMin = "1"))
	int32 BurstCount = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Burst", meta = (ClampMin = "0.001", Units = "s"))
	float BurstShotInterval = 0.07f;

private:
	int32 PendingShots = 0;
};
