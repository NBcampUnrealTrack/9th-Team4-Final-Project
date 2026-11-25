#pragma once

#include "CoreMinimal.h"

/**
 * 비동기 로딩 범위(Scope) 이름.
 * 범위 하나 = 매니페스트 하나 = StreamableHandle 하나.
 * 범위의 수명(언제 로드/해제할지)은 호출하는 쪽이 결정한다.
 */
namespace NF_LoadingScope
{
	// 게임 실행 동안 유지. 로딩 서브시스템 초기화 시 자동 로드.
	inline const FName Global(TEXT("Global"));

	// 매치 진입 전 로드(클라: ServerPreparing, 서버: 매치 GameMode 시작), 로비 복귀 시 해제.
	inline const FName Match(TEXT("Match"));

	// Farming 페이즈 동안 백그라운드 로드, 매치 종료 시 Match와 함께 해제.
	inline const FName Boss(TEXT("Boss"));
}
