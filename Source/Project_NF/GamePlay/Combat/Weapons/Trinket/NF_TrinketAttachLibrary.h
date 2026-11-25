#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketTypes.h"

class UMeshComponent;
class UStaticMeshComponent;
class UNF_TrinketDataAsset;

/** 게임 내 무기와 로비 미리보기가 같은 방식으로 악세사리를 붙이도록 공용으로 쓰는 함수. */
struct PROJECT_NF_API FNF_TrinketAttachLibrary
{
	/**
	 * WeaponMesh의 Mount 위치에 Trinket 메시를 붙인다. 메시 컴포넌트는 WeaponMesh의 액터 소유로 만든다.
	 * Existing을 재사용할 수 있으면 재사용하고, 아니면 파괴한 뒤 새로 만든다.
	 * 붙일 것이 없으면 Existing을 파괴하고 nullptr을 반환한다.
	 */
	static UMeshComponent* Apply(UMeshComponent* Existing, UStaticMeshComponent* WeaponMesh,
		const UNF_TrinketDataAsset* Trinket, const FNF_TrinketMount& Mount);

	static void Destroy(UMeshComponent* TrinketMesh);
};
