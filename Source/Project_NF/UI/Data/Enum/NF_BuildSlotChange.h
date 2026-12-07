// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NF_BuildSlotChange.generated.h"

UENUM(BlueprintType)
enum class ENF_BuildSlotChange : uint8
{
	Unchanged,  // 확정 빌드와 같음, 또는 빈 칸(칸에서 뺀 경우 포함)
	Equip,      // 빈 칸에 새로 장착
	Replace,    // 다른 아이템으로 교체
	// @Owner: 황준현 | 2026-12-02. 해제 예정 상태는 없앴다(칸에서 빼면 바로 빈 칸). 기존 BP 참조 호환용으로만 남긴다.
	Unequip UMETA(Hidden),
};
