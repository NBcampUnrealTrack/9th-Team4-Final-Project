#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 * 로비 캐릭터(LobbyCharacter 태그의 SkeletalMeshActor)에 캐릭터 프리셋 외형을 입힌다.
 * 게임 속 플레이어와 같은 구성으로 만든다:
 *  - 기존 메시 컴포넌트를 숨김 UEFN 마네킹으로 바꾸고 대기 애니메이션을 반복 재생(포즈 원본)
 *  - 그 아래에 외형 메시 컴포넌트를 붙이고 프리셋의 ABP를 지정(부모 포즈를 리타깃)
 */
struct PROJECT_NF_API FNF_LobbyCharacterPreview
{
	/** 성공하면 true. 외형 데이터나 메시 컴포넌트가 없으면 아무것도 바꾸지 않고 false. */
	static bool ApplyPreset(AActor* LobbyCharacter, int32 PresetIndex);
};
