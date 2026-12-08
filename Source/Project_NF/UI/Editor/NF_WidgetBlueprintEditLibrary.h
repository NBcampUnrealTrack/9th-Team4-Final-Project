#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "NF_WidgetBlueprintEditLibrary.generated.h"

class UWidget;
class UWidgetTree;
class UPanelWidget;

/**
 * 에디터 Python 스크립트에서 위젯 블루프린트(WBP)의 위젯 트리를 다루기 위한 도우미.
 * UWidgetBlueprint::WidgetTree는 Python에 노출되지 않아 이 함수들로 접근한다. 에디터 전용(게임·서버 빌드에서는 nullptr).
 */
UCLASS()
class PROJECT_NF_API UNF_WidgetBlueprintEditLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** WBP의 위젯 트리(새 위젯의 Outer로 쓴다). */
	UFUNCTION(BlueprintCallable, Category="NF|Editor")
	static UWidgetTree* GetWidgetTree(UObject* WidgetBlueprint);

	/** WBP의 루트 위젯. */
	UFUNCTION(BlueprintCallable, Category="NF|Editor")
	static UWidget* GetRootWidget(UObject* WidgetBlueprint);

	/** 이름으로 위젯을 찾는다. */
	UFUNCTION(BlueprintCallable, Category="NF|Editor")
	static UWidget* FindWidget(UObject* WidgetBlueprint, FName WidgetName);

	/** WBP 위젯 트리에 위젯을 새로 만든다(디자이너에서 추가한 것과 같은 플래그). 부모에 붙이는 것은 호출한 쪽에서 한다. */
	UFUNCTION(BlueprintCallable, Category="NF|Editor")
	static UWidget* ConstructWidget(UObject* WidgetBlueprint, TSubclassOf<UWidget> WidgetClass, FName WidgetName);

	/** 새로 붙인 위젯을 변수로 등록하고(GUID) 블루프린트를 구조 변경으로 표시한다. 그다음 컴파일·저장한다. */
	UFUNCTION(BlueprintCallable, Category="NF|Editor")
	static void RegisterNewWidget(UObject* WidgetBlueprint, UWidget* Widget, bool bIsVariable);

	/** 위젯 트리의 루트를 정한다(새로 만든 빈 WBP용). 그다음 RegisterNewWidget으로 등록한다. */
	UFUNCTION(BlueprintCallable, Category="NF|Editor")
	static void SetRootWidget(UObject* WidgetBlueprint, UWidget* Widget);

	/**
	 * 블루프린트의 모든 그래프에서 FunctionName을 호출하는 노드를 찾아 PinName 핀의 기본 오브젝트를 Value로 정한다.
	 * 핀이 다른 노드에 연결돼 있으면 건드리지 않는다. 바꾼 노드 수를 돌려준다. 그다음 컴파일·저장한다.
	 */
	UFUNCTION(BlueprintCallable, Category="NF|Editor")
	static int32 SetCallFunctionPinObject(UObject* Blueprint, FName FunctionName, FName PinName, UObject* Value);

	/** 디자이너의 복사(Ctrl+C)와 같은 텍스트로 위젯과 그 자식 전체를 내보낸다. 실패하면 빈 문자열. */
	UFUNCTION(BlueprintCallable, Category="NF|Editor")
	static FString ExportWidgetSubtree(UObject* WidgetBlueprint, FName WidgetName);

	/**
	 * ExportWidgetSubtree 텍스트를 붙여 넣어 Parent의 InsertIndex 위치(음수면 맨 뒤)에 붙인다.
	 * 이름이 겹치면 엔진 규칙대로 새 이름을 붙인다. 붙인 최상위 위젯을 돌려준다. 그다음 컴파일·저장한다.
	 */
	UFUNCTION(BlueprintCallable, Category="NF|Editor")
	static UWidget* ImportWidgetSubtree(UObject* WidgetBlueprint, const FString& ExportedText, UPanelWidget* Parent, int32 InsertIndex = -1);

	/** 위젯을 부모에서 떼고 트리에서 지운다(자식 포함). 그다음 컴파일·저장한다. */
	UFUNCTION(BlueprintCallable, Category="NF|Editor")
	static bool RemoveWidgetSubtree(UObject* WidgetBlueprint, UWidget* Widget);
};
