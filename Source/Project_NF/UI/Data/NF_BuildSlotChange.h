// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NF_BuildSlotChange.generated.h"

UENUM(BlueprintType)
enum class ENF_BuildSlotChange : uint8
{
	Unchanged,  // 확정 빌드와 같음(비어 있음 포함)
	Equip,      // 빈 칸에 새로 장착
	Replace,    // 다른 아이템으로 교체
	Unequip,    // 장착 해제 예정
};
