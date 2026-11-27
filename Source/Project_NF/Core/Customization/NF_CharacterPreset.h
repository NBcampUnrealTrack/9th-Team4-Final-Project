#pragma once

#include "CoreMinimal.h"

enum class ENF_CustomVisualMeshType : uint8;
class UNF_CustomVisualMeshDataAsset;

/**
 * 캐릭터 프리셋 인덱스(0 ~ Count-1) 공통 규칙.
 * 인덱스 → 외형 타입 대응은 UNF_PlayerVisualMeshCustomizedComponent::TryChangeVisualMesh와 반드시 같아야 한다.
 * (게임에서는 그 함수에 인덱스를 그대로 넘기고, 로비 미리보기는 이 표로 같은 외형을 찾는다.)
 */
namespace NF_CharacterPreset
{
	/** 0~3 Girl_01~04, 4~7 Boy_01~04. 0번이 플레이어 기본 외형(Girl_01). */
	inline constexpr int32 Count = 8;

	/** 범위를 벗어나면 반대쪽 끝으로 순환한다(-1 → Count-1, Count → 0). */
	PROJECT_NF_API int32 Wrap(int32 Index);

	PROJECT_NF_API ENF_CustomVisualMeshType GetVisualMeshType(int32 Index);

	/** 프로젝트 설정의 Cosmetic DA에서 인덱스에 해당하는 외형 데이터를 찾는다. */
	PROJECT_NF_API UNF_CustomVisualMeshDataAsset* FindVisualMeshData(int32 Index);
}
