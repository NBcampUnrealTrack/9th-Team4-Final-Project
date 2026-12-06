#include "UI/Editor/NF_WidgetBlueprintEditLibrary.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"

#if WITH_EDITOR
#include "Kismet2/BlueprintEditorUtils.h"
#include "WidgetBlueprint.h"
#endif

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
