// NF_BuildWidgetUtils.h

#pragma once

#include "CoreMinimal.h"
#include "Components/PanelSlot.h"
#include "Components/PanelWidget.h"

namespace NF_BuildWidgetUtils
{
	/**
	 * @Owner: 황준현 | 2026-11-27. UPanelWidget::ReplaceChild의 런타임용 대체.
	 * ReplaceChild/ReplaceChildAt은 엔진에서 WITH_EDITOR 전용이라 게임·서버 빌드에서는 쓸 수 없다.
	 * 기존 위젯 자리(같은 인덱스)에 새 위젯을 넣고, 기존 Slot을 템플릿으로 써서 여백·정렬을 그대로 이어받는다.
	 */
	inline bool ReplaceChild(UPanelWidget* Parent, UWidget* OldChild, UWidget* NewChild)
	{
		if (!Parent || !OldChild || !NewChild) return false;
		const int32 Index = Parent->GetChildIndex(OldChild);
		if (Index == INDEX_NONE) return false;

		// 자식 하나만 가질 수 있는 패널(Border, SizeBox 등)도 있으므로 먼저 빼고 넣는다.
		// 빠진 Slot은 Content/Parent만 비워질 뿐 속성은 남아 있어 템플릿으로 쓸 수 있다.
		UPanelSlot* OldSlot = OldChild->Slot;
		if (!Parent->RemoveChildAt(Index)) return false;
		return Parent->InsertChildAt(Index, NewChild, OldSlot) != nullptr;
	}
}
