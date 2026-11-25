#include "GamePlay/Combat/Weapons/NF_WeaponSMG.h"

float ANF_WeaponSMG::GetFireInterval() const
{
	if (HasPendingShots())
	{
		return FMath::Max(BurstShotInterval, 0.001f);
	}
	// 마지막 탄 이후에는 기존 RPM에 따른 대기 시간을 적용한다.
	return Super::GetFireInterval();
}

bool ANF_WeaponSMG::FireProjectile()
{
	if (!HasAuthority() || !CanFire() || GetRemainingFireDelay() > 0.f)
	{
		return false;
	}

	if (!HasPendingShots())
	{
		PendingShots = FMath::Min(FMath::Max(BurstCount, 1), GetCurrentAmmo());
	}

	--PendingShots;
	// 탄약은 투사체 생성에 성공할 때마다 한 발씩 차감한다.
	if (!SpawnShotProjectiles(GetCurrentAmmo() == 1, 1))
	{
		CancelPendingShots();
		return false;
	}
	return true;
}

void ANF_WeaponSMG::CancelPendingShots()
{
	// 발사하지 않은 탄약은 소모하지 않고 남은 발사 예약만 해제한다.
	PendingShots = 0;
}
