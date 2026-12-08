#include "UI/Editor/NF_WidgetBlueprintEditLibrary.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"

#if WITH_EDITOR
#include "Kismet2/BlueprintEditorUtils.h"
#include "WidgetBlueprint.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_CallFunction.h"
#include "WidgetBlueprintEditorUtils.h"
#endif
#include "Components/PanelWidget.h"

UWidgetTree* UNF_WidgetBlueprintEditLibrary::GetWidgetTree(UObject* WidgetBlueprint)
{
#if WITH_EDITOR
	if (const UWidgetBlueprint* Blueprint = Cast<UWidgetBlueprint>(WidgetBlueprint))
	{
		return Blueprint->WidgetTree;
	}
#endif
	return nullptr;
}

UWidget* UNF_WidgetBlueprintEditLibrary::GetRootWidget(UObject* WidgetBlueprint)
{
	const UWidgetTree* Tree = GetWidgetTree(WidgetBlueprint);
	return Tree ? Tree->RootWidget : nullptr;
}

UWidget* UNF_WidgetBlueprintEditLibrary::FindWidget(UObject* WidgetBlueprint, const FName WidgetName)
{
	const UWidgetTree* Tree = GetWidgetTree(WidgetBlueprint);
	return Tree ? Tree->FindWidget(WidgetName) : nullptr;
}

UWidget* UNF_WidgetBlueprintEditLibrary::ConstructWidget(UObject* WidgetBlueprint, const TSubclassOf<UWidget> WidgetClass, const FName WidgetName)
{
	UWidgetTree* Tree = GetWidgetTree(WidgetBlueprint);
	if (!Tree || !WidgetClass) return nullptr;
	Tree->Modify();
	UWidget* Widget = Tree->ConstructWidget<UWidget>(WidgetClass, WidgetName);
	if (Widget)
	{
		Widget->SetFlags(RF_Transactional);
	}
	return Widget;
}

void UNF_WidgetBlueprintEditLibrary::RegisterNewWidget(UObject* WidgetBlueprint, UWidget* Widget, const bool bIsVariable)
{
#if WITH_EDITOR
	UWidgetBlueprint* Blueprint = Cast<UWidgetBlueprint>(WidgetBlueprint);
	if (!Blueprint || !Widget) return;
	Widget->bIsVariable = bIsVariable;
	Blueprint->OnVariableAdded(Widget->GetFName());
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
#endif
}

void UNF_WidgetBlueprintEditLibrary::SetRootWidget(UObject* WidgetBlueprint, UWidget* Widget)
{
	UWidgetTree* Tree = GetWidgetTree(WidgetBlueprint);
	if (!Tree || !Widget) return;
	Tree->Modify();
	Tree->RootWidget = Widget;
}

FString UNF_WidgetBlueprintEditLibrary::ExportWidgetSubtree(UObject* WidgetBlueprint, const FName WidgetName)
{
	FString Text;
#if WITH_EDITOR
	UWidget* Widget = FindWidget(WidgetBlueprint, WidgetName);
	if (!Widget) return Text;
	TArray<UWidget*> Widgets;
	Widgets.Add(Widget);
	UWidgetTree::GetChildWidgets(Widget, Widgets);
	FWidgetBlueprintEditorUtils::ExportWidgetsToText(Widgets, Text);
#endif
	return Text;
}

UWidget* UNF_WidgetBlueprintEditLibrary::ImportWidgetSubtree(UObject* WidgetBlueprint, const FString& ExportedText, UPanelWidget* Parent, const int32 InsertIndex)
{
#if WITH_EDITOR
	UWidgetBlueprint* Blueprint = Cast<UWidgetBlueprint>(WidgetBlueprint);
	if (!Blueprint || !Blueprint->WidgetTree || !Parent || ExportedText.IsEmpty()) return nullptr;

	Blueprint->WidgetTree->Modify();
	Parent->Modify();

	TSet<UWidget*> Imported;
	TMap<FName, UWidgetSlotPair*> ExtraSlotData;
	FWidgetBlueprintEditorUtils::ImportWidgetsFromText(Blueprint, ExportedText, Imported, ExtraSlotData);

	// 붙여 넣은 위젯 중 부모가 없는 것이 최상위(내보낸 위젯)다.
	UWidget* Root = nullptr;
	for (UWidget* Widget : Imported)
	{
		if (Widget && Widget->GetParent() == nullptr)
		{
			Root = Widget;
			break;
		}
	}
	if (!Root) return nullptr;

	if (InsertIndex >= 0 && InsertIndex < Parent->GetChildrenCount()) Parent->InsertChildAt(InsertIndex, Root);
	else Parent->AddChild(Root);

	for (UWidget* Widget : Imported)
	{
		if (Widget) Blueprint->OnVariableAdded(Widget->GetFName());
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return Root;
#else
	return nullptr;
#endif
}

bool UNF_WidgetBlueprintEditLibrary::RemoveWidgetSubtree(UObject* WidgetBlueprint, UWidget* Widget)
{
#if WITH_EDITOR
	UWidgetBlueprint* Blueprint = Cast<UWidgetBlueprint>(WidgetBlueprint);
	if (!Blueprint || !Blueprint->WidgetTree || !Widget) return false;

	TArray<UWidget*> Widgets;
	Widgets.Add(Widget);
	UWidgetTree::GetChildWidgets(Widget, Widgets);

	Blueprint->WidgetTree->Modify();
	if (UPanelWidget* Parent = Widget->GetParent()) Parent->Modify();
	Widget->RemoveFromParent();
	for (UWidget* Each : Widgets)
	{
		Blueprint->OnVariableRemoved(Each->GetFName());
		Each->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors);
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return true;
#else
	return false;
#endif
}

int32 UNF_WidgetBlueprintEditLibrary::SetCallFunctionPinObject(UObject* Blueprint, const FName FunctionName, const FName PinName, UObject* Value)
{
	int32 Count = 0;
#if WITH_EDITOR
	UBlueprint* BP = Cast<UBlueprint>(Blueprint);
	if (!BP) return 0;
	TArray<UEdGraph*> Graphs;
	BP->GetAllGraphs(Graphs);
	for (UEdGraph* Graph : Graphs)
	{
		if (!Graph) continue;
		TArray<UK2Node_CallFunction*> Nodes;
		Graph->GetNodesOfClass(Nodes);
		for (UK2Node_CallFunction* Node : Nodes)
		{
			if (Node->GetFunctionName() != FunctionName) continue;
			UEdGraphPin* Pin = Node->FindPin(PinName, EGPD_Input);
			if (!Pin || Pin->LinkedTo.Num() > 0) continue;
			Node->Modify();
			GetDefault<UEdGraphSchema_K2>()->TrySetDefaultObject(*Pin, Value);
			++Count;
		}
	}
	if (Count > 0)
	{
		FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
	}
#endif
	return Count;
}
