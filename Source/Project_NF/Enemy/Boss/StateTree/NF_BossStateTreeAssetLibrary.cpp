#include "NF_BossStateTreeAssetLibrary.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossLineStrike.h"

#include "Enemy/Boss/Character/NF_BossBase.h"
#include "Enemy/Boss/Data/NF_BossCombatData.h"
#include "NF_BossStateTreeTask.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossAreaVolley.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossCenterBlast.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossGroundDamageZone.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossLastGasp.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossHomingVolley.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossThreatVolley.h"
#include "Abilities/GameplayAbility.h"
#include "Engine/DataTable.h"
#include "Common/GAS/Tags/NFTag_BossDamage.h"
#include "StateTree.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/StateTreeComponentSchema.h"
#include "Engine/Blueprint.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Misc/PackageName.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "StateTreeCompiler.h"
#include "StateTreeCompilerLog.h"
#include "StateTreeEditorData.h"
#include "StateTreeEditorModule.h"
#include "StateTreeEditorSchema.h"
#include "StateTreeState.h"
#include "StateTreeTypes.h"
#include "UObject/SavePackage.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraph/EdGraphSchema.h"
#include "Engine/MemberReference.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Animation/AnimSequenceBase.h"
#include "Enemy/Boss/Character/AnimInstance/NF_BossAnimInstance.h"
#endif

#if WITH_EDITOR
namespace
{
	UDataTable* LoadOrCreateBossCombatDataTable()
	{
		static const FString PackageName = TEXT("/Game/ProjectNF/Dev/Data/Boss/DT_BossCombat");
		UDataTable* DataTable = LoadObject<UDataTable>(nullptr, *(PackageName + TEXT(".DT_BossCombat")));
		const bool bIsNewAsset = DataTable == nullptr;
		UPackage* Package = bIsNewAsset ? CreatePackage(*PackageName) : DataTable->GetOutermost();
		if (!Package)
		{
			return nullptr;
		}

		if (bIsNewAsset)
		{
			DataTable = NewObject<UDataTable>(Package, TEXT("DT_BossCombat"),
				RF_Public | RF_Standalone | RF_Transactional);
			if (!DataTable)
			{
				return nullptr;
			}
			DataTable->RowStruct = FNF_BossCombatDataRow::StaticStruct();
			FNF_BossCombatDataRow DefaultRow;
			DefaultRow.PatternDamage = {
				{NFTag_BossDamage::AreaVolley, 50.0f}, {NFTag_BossDamage::ThreatVolley, 25.0f},
				{NFTag_BossDamage::GroundDamageZone, 5.0f}, {NFTag_BossDamage::HomingVolley, 40.0f},
				{NFTag_BossDamage::CenterBlast, 60.0f}, {NFTag_BossDamage::LineStrike, 40.0f},
				{NFTag_BossDamage::LastGasp, 100.0f}};
			DataTable->AddRow(TEXT("DefaultBoss"), DefaultRow);
			FAssetRegistryModule::AssetCreated(DataTable);
		}
		else if (DataTable->GetRowStruct() != FNF_BossCombatDataRow::StaticStruct())
		{
			UE_LOG(LogTemp, Error, TEXT("[BossData] DT_BossCombat uses an unexpected row struct."));
			return nullptr;
		}

		Package->MarkPackageDirty();
		const FString Filename = FPackageName::LongPackageNameToFilename(
			PackageName, FPackageName::GetAssetPackageExtension());
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		if (!UPackage::SavePackage(Package, DataTable, *Filename, SaveArgs))
		{
			UE_LOG(LogTemp, Error, TEXT("[BossData] Could not save DT_BossCombat to %s"), *Filename);
			return nullptr;
		}
		return DataTable;
	}
}
#endif

bool UNF_BossStateTreeAssetLibrary::AssignBossPatternCycleToTestBoss(UStateTree* StateTree)
{
#if WITH_EDITOR
	if (!StateTree)
	{
		return false;
	}

	static const TCHAR* BossBlueprintPath = TEXT("/Game/ProjectNF/Persnal/Myungwoo/BP_TestBoss.BP_TestBoss");
	UBlueprint* BossBlueprint = LoadObject<UBlueprint>(nullptr, BossBlueprintPath);
	if (!BossBlueprint || !BossBlueprint->GeneratedClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossStateTree] Could not load BP_TestBoss"));
		return false;
	}

	ANF_BossBase* BossDefaults = Cast<ANF_BossBase>(BossBlueprint->GeneratedClass->GetDefaultObject());
	if (!BossDefaults)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossStateTree] BP_TestBoss does not derive from ANF_BossBase"));
		return false;
	}

	UClass* FixedVolleyClass = LoadClass<UGameplayAbility>(nullptr,
		TEXT("/Game/ProjectNF/Persnal/Myungwoo/GA_BossAreaVolley.GA_BossAreaVolley_C"));
	if (!FixedVolleyClass)
	{
		FixedVolleyClass = UNFGA_BossAreaVolley::StaticClass();
	}
	UClass* GroundDamageZoneClass = LoadClass<UGameplayAbility>(nullptr,
		TEXT("/Game/ProjectNF/Persnal/Myungwoo/GA_BossGroundDamageZone.GA_BossGroundDamageZone_C"));
	if (!GroundDamageZoneClass)
	{
		GroundDamageZoneClass = UNFGA_BossGroundDamageZone::StaticClass();
	}

	BossDefaults->Modify();
	BossDefaults->BossStateTree = StateTree;
	BossDefaults->InitialPatternAbility = FixedVolleyClass;
	if (UDataTable* BossCombatTable = LoadOrCreateBossCombatDataTable())
	{
		BossDefaults->BossCombatDataTable = BossCombatTable;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossData] Could not assign DT_BossCombat to BP_TestBoss."));
	}
	BossDefaults->CombatPatternAbilities = {
		FixedVolleyClass,
		UNFGA_BossThreatVolley::StaticClass(),
		GroundDamageZoneClass,
		UNFGA_BossLineStrike::StaticClass(),
		UNFGA_BossHomingVolley::StaticClass(),
		UNFGA_BossCenterBlast::StaticClass()
	};
	BossDefaults->LastGaspAbility = UNFGA_BossLastGasp::StaticClass();

	FBlueprintEditorUtils::MarkBlueprintAsModified(BossBlueprint);
	BossBlueprint->MarkPackageDirty();
	const FString PackageName = BossBlueprint->GetOutermost()->GetName();
	const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	if (!UPackage::SavePackage(BossBlueprint->GetOutermost(), BossBlueprint, *Filename, SaveArgs))
	{
		UE_LOG(LogTemp, Error, TEXT("[BossStateTree] Could not save BP_TestBoss to %s"), *Filename);
		return false;
	}

	UE_LOG(LogTemp, Display, TEXT("[BossStateTree] Assigned StateTree and five boss abilities to BP_TestBoss"));
	return true;
#else
	return false;
#endif
}

UStateTree* UNF_BossStateTreeAssetLibrary::CreateBossPatternCycleStateTree()
{
#if WITH_EDITOR
	static const FString PackageName = TEXT("/Game/ProjectNF/Dev/GamePlay/Boss/ST_BossPatternCycle");
	UStateTree* StateTree = LoadObject<UStateTree>(nullptr, *(PackageName + TEXT(".ST_BossPatternCycle")));
	const bool bIsNewAsset = StateTree == nullptr;
	UPackage* Package = bIsNewAsset ? CreatePackage(*PackageName) : StateTree->GetOutermost();
	if (!Package)
	{
		return nullptr;
	}
	if (bIsNewAsset)
	{
		StateTree = NewObject<UStateTree>(Package, TEXT("ST_BossPatternCycle"), RF_Public | RF_Standalone | RF_Transactional);
	}
	else
	{
		StateTree->Modify();
	}
	if (!StateTree)
	{
		return nullptr;
	}

	const FStateTreeEditorModule& StateTreeEditorModule = FStateTreeEditorModule::GetModule();
	const TNonNullSubclassOf<UStateTreeEditorData> EditorDataClass =
		StateTreeEditorModule.GetEditorDataClass(UStateTreeComponentSchema::StaticClass());
	UStateTreeEditorData* EditorData = NewObject<UStateTreeEditorData>(StateTree, EditorDataClass, TEXT("EditorData"), RF_Transactional);
	UStateTreeComponentSchema* Schema = NewObject<UStateTreeComponentSchema>(EditorData, TEXT("Schema"), RF_Transactional);
	EditorData->Schema = Schema;
	EditorData->EditorSchema = NewObject<UStateTreeEditorSchema>(EditorData, TEXT("EditorSchema"), RF_Transactional);
	StateTree->EditorData = EditorData;

	UStateTreeState& Root = EditorData->AddRootState();
	Root.Name = TEXT("BossEncounter");
	
	Root.Description = TEXT("Waits in Dormant until the server wakes the boss, then runs combat patterns and enters LastGasp when defeated.");
	Root.SelectionBehavior = EStateTreeStateSelectionBehavior::TrySelectChildrenInOrder;

	UClass* FixedVolleyClass = LoadClass<UGameplayAbility>(nullptr,
		TEXT("/Game/ProjectNF/Persnal/Myungwoo/GA_BossAreaVolley.GA_BossAreaVolley_C"));
	if (!FixedVolleyClass)
	{
		FixedVolleyClass = UNFGA_BossAreaVolley::StaticClass();
	}
	UClass* GroundDamageZoneClass = LoadClass<UGameplayAbility>(nullptr,
		TEXT("/Game/ProjectNF/Persnal/Myungwoo/GA_BossGroundDamageZone.GA_BossGroundDamageZone_C"));
	if (!GroundDamageZoneClass)
	{
		GroundDamageZoneClass = UNFGA_BossGroundDamageZone::StaticClass();
	}

	UStateTreeState& Dormant = Root.AddChildState(TEXT("Dormant"));
	UStateTreeState& FixedVolley = Root.AddChildState(TEXT("FixedPointVolley"));
	UStateTreeState& ThreatVolley = Root.AddChildState(TEXT("RandomTargetVolley"));
	UStateTreeState& GroundDamageZone = Root.AddChildState(TEXT("GroundDamageZones"));
	UStateTreeState& LineStrike = Root.AddChildState(TEXT("LineStrike"));
	UStateTreeState& Relocate = Root.AddChildState(TEXT("HomingVolley"));
	UStateTreeState& CenterBlast = Root.AddChildState(TEXT("CenterBlast"));
	UStateTreeState& LastGasp = Root.AddChildState(TEXT("LastGasp"));
	Dormant.Description = TEXT("The boss remains idle until WakeBoss is called on the server.");
	Dormant.AddTask<FNF_BossDormantTask>();

	auto AddAbilityTask = [](UStateTreeState& State, const TSubclassOf<UGameplayAbility> AbilityClass,
		const bool bAllowWhenDefeated)
	{
		auto& TaskNode = State.AddTask<FNF_BossAbilityTask>();
		FNF_BossAbilityTaskInstanceData& InstanceData = TaskNode.GetInstanceData();
		InstanceData.AbilityClass = AbilityClass;
		InstanceData.bAppendLineStrikeAfterGroundZone = false;
		InstanceData.bAllowWhenBossDefeated = bAllowWhenDefeated;
	};

	auto AddDefeatedTransition = [&LastGasp](UStateTreeState& State)
	{
		FStateTreeTransition& Transition = State.AddTransition(
			EStateTreeTransitionTrigger::OnTick, EStateTreeTransitionType::GotoState, &LastGasp);
		Transition.Priority = EStateTreeTransitionPriority::Critical;
		Transition.AddCondition<FNF_BossDefeatedCondition>();
	};

	AddAbilityTask(FixedVolley, FixedVolleyClass, false);
	AddAbilityTask(ThreatVolley, UNFGA_BossThreatVolley::StaticClass(), false);
	AddAbilityTask(GroundDamageZone, GroundDamageZoneClass, false);
	AddAbilityTask(LineStrike, UNFGA_BossLineStrike::StaticClass(), false);
	AddAbilityTask(Relocate, UNFGA_BossHomingVolley::StaticClass(), false);
	AddAbilityTask(CenterBlast, UNFGA_BossCenterBlast::StaticClass(), false);
	AddAbilityTask(LastGasp, UNFGA_BossLastGasp::StaticClass(), true);

	FixedVolley.Description = TEXT("Fire four fixed-point volleys, then finish after the last warning resolves.");
	ThreatVolley.Description = TEXT("Select a random player in range and fire a rotating aimed volley.");
	GroundDamageZone.Description = TEXT("Mark up to three players, then create two-second zones that pulse damage every 0.25 seconds.");
	LineStrike.Description = TEXT("Snapshot up to three random player locations, warn rectangles for two seconds, then strike once.");
	Relocate.Description = TEXT("Launch up to three ground-born X/Z homing missiles. Explode on proximity or after four seconds and apply one-second airborne.");
	CenterBlast.Description = TEXT("Three frontal rectangle strikes: warning decal, strike montage, then Niagara + damage, knockback, and stun.");
	LastGasp.Description = TEXT("On boss defeat, mark each player's location and detonate after four seconds.");

	FixedVolley.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::NextState);
	Dormant.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::NextState);
	ThreatVolley.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::NextState);
	GroundDamageZone.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::NextState);
	LineStrike.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::NextState);
	Relocate.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::NextState);
	CenterBlast.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::GotoState, &FixedVolley);
	LastGasp.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::Succeeded);

	AddDefeatedTransition(FixedVolley);
	AddDefeatedTransition(Dormant);
	AddDefeatedTransition(ThreatVolley);
	AddDefeatedTransition(GroundDamageZone);
	AddDefeatedTransition(LineStrike);
	AddDefeatedTransition(Relocate);
	AddDefeatedTransition(CenterBlast);

	FStateTreeCompilerLog CompilerLog;
	FStateTreeCompiler Compiler(CompilerLog);
	if (!Compiler.Compile(*StateTree))
	{
		CompilerLog.DumpToLog(LogTemp);
		return nullptr;
	}
	if (!StateTree->GetSchema() || !StateTree->IsReadyToRun())
	{
		UE_LOG(LogTemp, Error, TEXT("[BossStateTree] Compile completed without producing a runnable tree or schema"));
		return nullptr;
	}

	if (bIsNewAsset)
	{
		FAssetRegistryModule::AssetCreated(StateTree);
	}
	Package->MarkPackageDirty();
	const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	if (!UPackage::SavePackage(Package, StateTree, *Filename, SaveArgs))
	{
		UE_LOG(LogTemp, Error, TEXT("[BossStateTree] Could not save %s"), *Filename);
		return nullptr;
	}
	if (!AssignBossPatternCycleToTestBoss(StateTree))
	{
		return nullptr;
	}
	return StateTree;
#else
	return nullptr;
#endif
}

#if WITH_EDITOR
namespace
{
	// AnimGraph node classes live in the editor-only AnimGraph module; they are created and configured through
	// reflection so the runtime module needs no extra dependency.
	void* FindNodeStruct(UEdGraphNode* Node, const FStructProperty*& OutStructProperty)
	{
		OutStructProperty = CastField<FStructProperty>(Node->GetClass()->FindPropertyByName(TEXT("Node")));
		return OutStructProperty ? OutStructProperty->ContainerPtrToValuePtr<void>(Node) : nullptr;
	}

	bool SetNodeObject(UEdGraphNode* Node, const FName FieldName, UObject* Value)
	{
		const FStructProperty* StructProperty = nullptr;
		void* StructPtr = FindNodeStruct(Node, StructProperty);
		const FObjectPropertyBase* Field = StructPtr ? CastField<FObjectPropertyBase>(StructProperty->Struct->FindPropertyByName(FieldName)) : nullptr;
		if (!Field) return false;
		Field->SetObjectPropertyValue(Field->ContainerPtrToValuePtr<void>(StructPtr), Value);
		return true;
	}

	bool SetNodeBool(UEdGraphNode* Node, const FName FieldName, const bool bValue)
	{
		const FStructProperty* StructProperty = nullptr;
		void* StructPtr = FindNodeStruct(Node, StructProperty);
		const FBoolProperty* Field = StructPtr ? CastField<FBoolProperty>(StructProperty->Struct->FindPropertyByName(FieldName)) : nullptr;
		if (!Field) return false;
		Field->SetPropertyValue_InContainer(StructPtr, bValue);
		return true;
	}

	bool SetNodeName(UEdGraphNode* Node, const FName FieldName, const FName Value)
	{
		const FStructProperty* StructProperty = nullptr;
		void* StructPtr = FindNodeStruct(Node, StructProperty);
		const FNameProperty* Field = StructPtr ? CastField<FNameProperty>(StructProperty->Struct->FindPropertyByName(FieldName)) : nullptr;
		if (!Field) return false;
		Field->SetPropertyValue_InContainer(StructPtr, Value);
		return true;
	}

	UEdGraphPin* FindPinByName(UEdGraphNode* Node, const FString& Name, const EEdGraphPinDirection Direction)
	{
		if (!Node) return nullptr;
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin && Pin->Direction == Direction
				&& (Pin->PinName.ToString().Equals(Name, ESearchCase::IgnoreCase)
					|| Pin->PinFriendlyName.ToString().Equals(Name, ESearchCase::IgnoreCase)))
			{
				return Pin;
			}
		}
		FString Available;
		for (const UEdGraphPin* Pin : Node->Pins) if (Pin) Available += Pin->PinName.ToString() + TEXT(" ");
		UE_LOG(LogTemp, Error, TEXT("[BossAnimGraph] Pin '%s' not found on %s. Pins: %s"), *Name, *Node->GetName(), *Available);
		return nullptr;
	}

	bool Link(const UEdGraphSchema* Schema, UEdGraphPin* From, UEdGraphPin* To)
	{
		if (!Schema || !From || !To) return false;
		if (!Schema->TryCreateConnection(From, To))
		{
			UE_LOG(LogTemp, Error, TEXT("[BossAnimGraph] Could not link %s.%s -> %s.%s"),
				*From->GetOwningNode()->GetName(), *From->PinName.ToString(), *To->GetOwningNode()->GetName(), *To->PinName.ToString());
			return false;
		}
		return true;
	}
}
#endif

bool UNF_BossStateTreeAssetLibrary::BuildBossStageAnimGraph(UBlueprint* AnimBlueprint, UAnimSequenceBase* Stage1Idle,
	UAnimSequenceBase* Stage2Idle, UAnimSequenceBase* DeathAnim, const FName SlotName)
{
#if WITH_EDITOR
	if (!AnimBlueprint || !Stage1Idle || !Stage2Idle || !DeathAnim)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossAnimGraph] Missing Blueprint or animation."));
		return false;
	}
	if (!AnimBlueprint->ParentClass || !AnimBlueprint->ParentClass->IsChildOf(UNF_BossAnimInstance::StaticClass()))
	{
		UE_LOG(LogTemp, Error, TEXT("[BossAnimGraph] %s must be reparented to NF_BossAnimInstance first."), *AnimBlueprint->GetName());
		return false;
	}
	UEdGraph* AnimGraph = nullptr;
	for (UEdGraph* Graph : AnimBlueprint->FunctionGraphs)
	{
		if (Graph && Graph->GetFName() == TEXT("AnimGraph")) AnimGraph = Graph;
	}
	if (!AnimGraph)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossAnimGraph] %s has no AnimGraph."), *AnimBlueprint->GetName());
		return false;
	}
	const UEdGraphSchema* Schema = AnimGraph->GetSchema();

	AnimBlueprint->Modify();
	AnimGraph->Modify();
	UEdGraphNode* Root = nullptr;
	TArray<UEdGraphNode*> OldNodes;
	for (UEdGraphNode* Node : AnimGraph->Nodes)
	{
		if (!Node) continue;
		if (Node->GetClass()->GetName() == TEXT("AnimGraphNode_Root")) Root = Node;
		else OldNodes.Add(Node);
	}
	if (!Root)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossAnimGraph] AnimGraph has no output (Root) node."));
		return false;
	}
	for (UEdGraphNode* Node : OldNodes)
	{
		FBlueprintEditorUtils::RemoveNode(AnimBlueprint, Node, true);
	}
	Root->BreakAllNodeLinks();

	auto MakeNode = [AnimGraph](const TCHAR* ClassPath, const int32 X, const int32 Y,
		const TFunctionRef<void(UEdGraphNode*)> Setup) -> UEdGraphNode*
	{
		UClass* NodeClass = LoadClass<UEdGraphNode>(nullptr, ClassPath);
		if (!NodeClass)
		{
			UE_LOG(LogTemp, Error, TEXT("[BossAnimGraph] Node class %s not found."), ClassPath);
			return nullptr;
		}
		UEdGraphNode* Node = NewObject<UEdGraphNode>(AnimGraph, NodeClass, NAME_None, RF_Transactional);
		AnimGraph->AddNode(Node, false, false);
		Node->CreateNewGuid();
		Node->NodePosX = X;
		Node->NodePosY = Y;
		Setup(Node); // Before pins exist, so exposed pins take these values as their defaults.
		Node->PostPlacedNewNode();
		Node->AllocateDefaultPins();
		return Node;
	};
	auto MakeSequence = [&MakeNode](UAnimSequenceBase* Sequence, const bool bLoop, const int32 X, const int32 Y)
	{
		return MakeNode(TEXT("/Script/AnimGraph.AnimGraphNode_SequencePlayer"), X, Y, [Sequence, bLoop](UEdGraphNode* Node)
		{
			SetNodeObject(Node, TEXT("Sequence"), Sequence);
			SetNodeBool(Node, TEXT("bLoopAnimation"), bLoop);
		});
	};
	auto MakeBoolGet = [&MakeNode](const FName VariableName, const int32 X, const int32 Y)
	{
		return MakeNode(TEXT("/Script/BlueprintGraph.K2Node_VariableGet"), X, Y, [VariableName](UEdGraphNode* Node)
		{
			if (const FStructProperty* Ref = CastField<FStructProperty>(Node->GetClass()->FindPropertyByName(TEXT("VariableReference"))))
			{
				Ref->ContainerPtrToValuePtr<FMemberReference>(Node)->SetSelfMember(VariableName);
			}
		});
	};

	UEdGraphNode* DeathBlend = MakeNode(TEXT("/Script/AnimGraph.AnimGraphNode_BlendListByBool"), -300, 0, [](UEdGraphNode* Node)
	{
		// Restart the death animation from its first frame whenever it becomes active.
		// UE 5.7 replaced bResetChildOnActivation with the (misspelled) ChildUpateMode enum.
		const FStructProperty* StructProperty = nullptr;
		void* StructPtr = FindNodeStruct(Node, StructProperty);
		const FProperty* ModeProperty = StructPtr ? StructProperty->Struct->FindPropertyByName(TEXT("ChildUpateMode")) : nullptr;
		if (ModeProperty)
		{
			ModeProperty->ImportText_Direct(TEXT("ResetChildOnActivate"), ModeProperty->ContainerPtrToValuePtr<void>(StructPtr), nullptr, PPF_None);
		}
		else
		{
			SetNodeBool(Node, TEXT("bResetChildOnActivation"), true);
		}
	});
	UEdGraphNode* DefeatedGet = MakeBoolGet(TEXT("bIsDefeated"), -600, 260);
	UEdGraphNode* DeathPlayer = MakeSequence(DeathAnim, false, -700, -120);
	UEdGraphNode* Slot = MakeNode(TEXT("/Script/AnimGraph.AnimGraphNode_Slot"), -650, 80, [SlotName](UEdGraphNode* Node)
	{
		SetNodeName(Node, TEXT("SlotName"), SlotName);
	});
	UEdGraphNode* StageBlend = MakeNode(TEXT("/Script/AnimGraph.AnimGraphNode_BlendListByBool"), -950, 80, [](UEdGraphNode*) {});
	UEdGraphNode* StageGet = MakeBoolGet(TEXT("bIsStage2"), -1250, 340);
	UEdGraphNode* Stage2Player = MakeSequence(Stage2Idle, true, -1350, 0);
	UEdGraphNode* Stage1Player = MakeSequence(Stage1Idle, true, -1350, 160);
	if (!DeathBlend || !DefeatedGet || !DeathPlayer || !Slot || !StageBlend || !StageGet || !Stage2Player || !Stage1Player)
	{
		return false;
	}

	bool bOk = true;
	bOk &= Link(Schema, FindPinByName(DeathBlend, TEXT("Pose"), EGPD_Output), FindPinByName(Root, TEXT("Result"), EGPD_Input));
	bOk &= Link(Schema, FindPinByName(DefeatedGet, TEXT("bIsDefeated"), EGPD_Output), FindPinByName(DeathBlend, TEXT("bActiveValue"), EGPD_Input));
	bOk &= Link(Schema, FindPinByName(DeathPlayer, TEXT("Pose"), EGPD_Output), FindPinByName(DeathBlend, TEXT("BlendPose_0"), EGPD_Input));
	bOk &= Link(Schema, FindPinByName(Slot, TEXT("Pose"), EGPD_Output), FindPinByName(DeathBlend, TEXT("BlendPose_1"), EGPD_Input));
	bOk &= Link(Schema, FindPinByName(StageBlend, TEXT("Pose"), EGPD_Output), FindPinByName(Slot, TEXT("Source"), EGPD_Input));
	bOk &= Link(Schema, FindPinByName(StageGet, TEXT("bIsStage2"), EGPD_Output), FindPinByName(StageBlend, TEXT("bActiveValue"), EGPD_Input));
	bOk &= Link(Schema, FindPinByName(Stage2Player, TEXT("Pose"), EGPD_Output), FindPinByName(StageBlend, TEXT("BlendPose_0"), EGPD_Input));
	bOk &= Link(Schema, FindPinByName(Stage1Player, TEXT("Pose"), EGPD_Output), FindPinByName(StageBlend, TEXT("BlendPose_1"), EGPD_Input));
	if (!bOk)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossAnimGraph] Graph wiring failed; the Blueprint was not saved."));
		return false;
	}

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(AnimBlueprint);
	FKismetEditorUtilities::CompileBlueprint(AnimBlueprint);
	if (AnimBlueprint->Status == BS_Error)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossAnimGraph] %s failed to compile; not saved."), *AnimBlueprint->GetName());
		return false;
	}
	UPackage* Package = AnimBlueprint->GetOutermost();
	Package->MarkPackageDirty();
	const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	if (!UPackage::SavePackage(Package, AnimBlueprint, *Filename, SaveArgs))
	{
		UE_LOG(LogTemp, Error, TEXT("[BossAnimGraph] Could not save %s"), *Filename);
		return false;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossAnimGraph] Rebuilt AnimGraph of %s (Slot=%s)."), *AnimBlueprint->GetName(), *SlotName.ToString());
	return true;
#else
	return false;
#endif
}

UStateTree* UNF_BossStateTreeAssetLibrary::CreateBossStateTree(const FString& PackagePath,
	const TArray<TSubclassOf<UGameplayAbility>>& Patterns, const TSubclassOf<UGameplayAbility> LastGaspAbility)
{
#if WITH_EDITOR
	TArray<TSubclassOf<UGameplayAbility>> ValidPatterns;
	for (const TSubclassOf<UGameplayAbility>& Pattern : Patterns)
	{
		if (Pattern) ValidPatterns.Add(Pattern);
	}
	if (ValidPatterns.IsEmpty() || !FPackageName::IsValidLongPackageName(PackagePath))
	{
		UE_LOG(LogTemp, Error, TEXT("[BossStateTree] CreateBossStateTree needs a valid package path and at least one pattern."));
		return nullptr;
	}
	const FString AssetName = FPackageName::GetLongPackageAssetName(PackagePath);
	UStateTree* StateTree = LoadObject<UStateTree>(nullptr, *(PackagePath + TEXT(".") + AssetName));
	const bool bIsNewAsset = StateTree == nullptr;
	UPackage* Package = bIsNewAsset ? CreatePackage(*PackagePath) : StateTree->GetOutermost();
	if (!Package) return nullptr;
	if (bIsNewAsset)
	{
		StateTree = NewObject<UStateTree>(Package, *AssetName, RF_Public | RF_Standalone | RF_Transactional);
	}
	else
	{
		StateTree->Modify();
	}
	if (!StateTree) return nullptr;

	const FStateTreeEditorModule& StateTreeEditorModule = FStateTreeEditorModule::GetModule();
	const TNonNullSubclassOf<UStateTreeEditorData> EditorDataClass =
		StateTreeEditorModule.GetEditorDataClass(UStateTreeComponentSchema::StaticClass());
	UStateTreeEditorData* EditorData = NewObject<UStateTreeEditorData>(StateTree, EditorDataClass, NAME_None, RF_Transactional);
	EditorData->Schema = NewObject<UStateTreeComponentSchema>(EditorData, NAME_None, RF_Transactional);
	EditorData->EditorSchema = NewObject<UStateTreeEditorSchema>(EditorData, NAME_None, RF_Transactional);
	StateTree->EditorData = EditorData;

	UStateTreeState& Root = EditorData->AddRootState();
	Root.Name = TEXT("BossEncounter");
	Root.Description = TEXT("Dormant until WakeBoss, then loops the combat patterns in order; enters Death when defeated.");
	Root.SelectionBehavior = EStateTreeStateSelectionBehavior::TrySelectChildrenInOrder;

	UStateTreeState& Dormant = Root.AddChildState(TEXT("Dormant"));
	Dormant.Description = TEXT("The boss remains idle until WakeBoss is called on the server.");
	Dormant.AddTask<FNF_BossDormantTask>();

	TArray<UStateTreeState*> PatternStates;
	for (int32 Index = 0; Index < ValidPatterns.Num(); ++Index)
	{
		const FString ClassName = GetNameSafe(ValidPatterns[Index].Get()).Replace(TEXT("_C"), TEXT(""));
		UStateTreeState& State = Root.AddChildState(*FString::Printf(TEXT("%02d_%s"), Index + 1, *ClassName));
		auto& TaskNode = State.AddTask<FNF_BossAbilityTask>();
		FNF_BossAbilityTaskInstanceData& InstanceData = TaskNode.GetInstanceData();
		InstanceData.AbilityClass = ValidPatterns[Index];
		InstanceData.bAppendLineStrikeAfterGroundZone = false;
		InstanceData.bAllowWhenBossDefeated = false;
		PatternStates.Add(&State);
	}

	UStateTreeState& Death = Root.AddChildState(LastGaspAbility ? TEXT("LastGasp") : TEXT("Death"));
	if (LastGaspAbility)
	{
		auto& TaskNode = Death.AddTask<FNF_BossAbilityTask>();
		FNF_BossAbilityTaskInstanceData& InstanceData = TaskNode.GetInstanceData();
		InstanceData.AbilityClass = LastGaspAbility;
		InstanceData.bAppendLineStrikeAfterGroundZone = false;
		InstanceData.bAllowWhenBossDefeated = true;
		Death.Description = TEXT("On defeat, runs the boss's LastGasp pattern, which completes the death sequence.");
	}
	else
	{
		Death.AddTask<FNF_BossCompleteDeathTask>();
		Death.Description = TEXT("On defeat, completes the boss death sequence (no LastGasp pattern).");
	}
	Death.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::Succeeded);

	auto AddDefeatedTransition = [&Death](UStateTreeState& State)
	{
		FStateTreeTransition& Transition = State.AddTransition(
			EStateTreeTransitionTrigger::OnTick, EStateTreeTransitionType::GotoState, &Death);
		Transition.Priority = EStateTreeTransitionPriority::Critical;
		Transition.AddCondition<FNF_BossDefeatedCondition>();
	};

	Dormant.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::GotoState, PatternStates[0]);
	AddDefeatedTransition(Dormant);
	for (int32 Index = 0; Index < PatternStates.Num(); ++Index)
	{
		UStateTreeState* Next = PatternStates[(Index + 1) % PatternStates.Num()];
		PatternStates[Index]->AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::GotoState, Next);
		AddDefeatedTransition(*PatternStates[Index]);
	}

	FStateTreeCompilerLog CompilerLog;
	FStateTreeCompiler Compiler(CompilerLog);
	if (!Compiler.Compile(*StateTree) || !StateTree->GetSchema() || !StateTree->IsReadyToRun())
	{
		CompilerLog.DumpToLog(LogTemp);
		UE_LOG(LogTemp, Error, TEXT("[BossStateTree] Could not compile %s"), *PackagePath);
		return nullptr;
	}
	if (bIsNewAsset) FAssetRegistryModule::AssetCreated(StateTree);
	Package->MarkPackageDirty();
	const FString Filename = FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension());
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	if (!UPackage::SavePackage(Package, StateTree, *Filename, SaveArgs))
	{
		UE_LOG(LogTemp, Error, TEXT("[BossStateTree] Could not save %s"), *Filename);
		return nullptr;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossStateTree] Created %s with %d pattern state(s), death=%s"),
		*PackagePath, PatternStates.Num(), *GetNameSafe(LastGaspAbility.Get()));
	return StateTree;
#else
	return nullptr;
#endif
}

#if WITH_EDITOR
namespace NFBossStateTreeEdit
{
	FNF_BossAbilityTaskInstanceData* GetBossAbilityData(FStateTreeEditorNode& EditorNode)
	{
		const UScriptStruct* NodeStruct = EditorNode.Node.GetScriptStruct();
		if (!NodeStruct || !NodeStruct->IsChildOf(FNF_BossAbilityTask::StaticStruct())) return nullptr;
		return EditorNode.Instance.GetMutablePtr<FNF_BossAbilityTaskInstanceData>();
	}

	FString DescribeNode(FStateTreeEditorNode& EditorNode)
	{
		FString Text = GetNameSafe(EditorNode.Node.GetScriptStruct());
		if (const FNF_BossAbilityTaskInstanceData* Data = GetBossAbilityData(EditorNode))
		{
			Text += FString::Printf(TEXT(" Ability=%s AllowDefeated=%d"), *GetNameSafe(Data->AbilityClass.Get()),
				Data->bAllowWhenBossDefeated ? 1 : 0);
		}
		return Text;
	}

	void DescribeState(UStateTreeState* State, const int32 Depth, FString& Out)
	{
		if (!State) return;
		const FString Indent = FString::ChrN(Depth * 2, TEXT(' '));
		Out += FString::Printf(TEXT("%s[%s] type=%s select=%s enabled=%d weight=%.2f\n"), *Indent, *State->Name.ToString(),
			*UEnum::GetValueAsString(State->Type), *UEnum::GetValueAsString(State->SelectionBehavior),
			State->bEnabled ? 1 : 0, State->Weight);
		for (FStateTreeEditorNode& Condition : State->EnterConditions)
		{
			Out += FString::Printf(TEXT("%s    enter-cond %s\n"), *Indent, *DescribeNode(Condition));
		}
		for (FStateTreeEditorNode& Task : State->Tasks)
		{
			Out += FString::Printf(TEXT("%s    task %s\n"), *Indent, *DescribeNode(Task));
		}
		for (const FStateTreeTransition& Transition : State->Transitions)
		{
			Out += FString::Printf(TEXT("%s    trans %s -> %s(%s) delay=%d/%.2f conds=%d prio=%s\n"), *Indent,
				*UEnum::GetValueAsString(Transition.Trigger), *UEnum::GetValueAsString(Transition.State.LinkType),
				*Transition.State.Name.ToString(), Transition.bDelayTransition ? 1 : 0, Transition.DelayDuration,
				Transition.Conditions.Num(), *UEnum::GetValueAsString(Transition.Priority));
		}
		for (UStateTreeState* Child : State->Children)
		{
			DescribeState(Child, Depth + 1, Out);
		}
	}

	bool StateRunsAbility(UStateTreeState* State, const UClass* AbilityClass)
	{
		for (FStateTreeEditorNode& Task : State->Tasks)
		{
			if (const FNF_BossAbilityTaskInstanceData* Data = GetBossAbilityData(Task);
				Data && Data->AbilityClass.Get() == AbilityClass && !Data->bAllowWhenBossDefeated)
			{
				return true;
			}
		}
		return false;
	}

	UStateTreeState* FindStateRunning(UStateTreeState* State, const UClass* AbilityClass)
	{
		if (!State) return nullptr;
		if (StateRunsAbility(State, AbilityClass)) return State;
		for (UStateTreeState* Child : State->Children)
		{
			if (UStateTreeState* Found = FindStateRunning(Child, AbilityClass)) return Found;
		}
		return nullptr;
	}

	void RenewIds(TArray<FStateTreeEditorNode>& Nodes)
	{
		for (FStateTreeEditorNode& Node : Nodes) Node.ID = FGuid::NewGuid();
	}
}
#endif

FString UNF_BossStateTreeAssetLibrary::DescribeStateTree(UStateTree* StateTree)
{
#if WITH_EDITOR
	UStateTreeEditorData* EditorData = StateTree ? Cast<UStateTreeEditorData>(StateTree->EditorData) : nullptr;
	if (!EditorData) return TEXT("No editor data");
	FString Out;
	for (UStateTreeState* Root : EditorData->SubTrees)
	{
		NFBossStateTreeEdit::DescribeState(Root, 0, Out);
	}
	return Out;
#else
	return FString();
#endif
}

bool UNF_BossStateTreeAssetLibrary::AddPatternStateAfter(UStateTree* StateTree,
	const TSubclassOf<UGameplayAbility> TemplateAbility, const TSubclassOf<UGameplayAbility> NewAbility, FString& OutReport)
{
#if WITH_EDITOR
	using namespace NFBossStateTreeEdit;
	UStateTreeEditorData* EditorData = StateTree ? Cast<UStateTreeEditorData>(StateTree->EditorData) : nullptr;
	if (!EditorData || !TemplateAbility || !NewAbility)
	{
		OutReport = TEXT("Invalid tree, editor data or ability class.");
		return false;
	}
	UStateTreeState* Template = nullptr;
	for (UStateTreeState* Root : EditorData->SubTrees)
	{
		if (FindStateRunning(Root, NewAbility.Get()))
		{
			OutReport = FString::Printf(TEXT("%s is already in the tree; nothing changed."), *GetNameSafe(NewAbility.Get()));
			return false;
		}
		if (!Template) Template = FindStateRunning(Root, TemplateAbility.Get());
	}
	UStateTreeState* Parent = Template ? Template->Parent.Get() : nullptr;
	if (!Template || !Parent)
	{
		OutReport = FString::Printf(TEXT("No child state runs %s."), *GetNameSafe(TemplateAbility.Get()));
		return false;
	}

	StateTree->Modify();
	EditorData->Modify();
	Parent->Modify();
	Template->Modify();

	UStateTreeState* NewState = NewObject<UStateTreeState>(Parent, NAME_None, RF_Transactional);
	NewState->Name = FName(*GetNameSafe(NewAbility.Get()).Replace(TEXT("_C"), TEXT("")));
	NewState->Parent = Parent;
	NewState->ID = FGuid::NewGuid();
	NewState->Type = Template->Type;
	NewState->SelectionBehavior = Template->SelectionBehavior;
	NewState->Weight = Template->Weight;
	NewState->bEnabled = true;
	NewState->Description = FString::Printf(TEXT("Copied from %s by AddPatternStateAfter."), *Template->Name.ToString());
	NewState->EnterConditions = Template->EnterConditions;
	RenewIds(NewState->EnterConditions);
	NewState->Tasks = Template->Tasks;
	RenewIds(NewState->Tasks);
	for (FStateTreeEditorNode& Task : NewState->Tasks)
	{
		if (FNF_BossAbilityTaskInstanceData* Data = GetBossAbilityData(Task); Data && Data->AbilityClass.Get() == TemplateAbility.Get())
		{
			Data->AbilityClass = NewAbility;
		}
	}
	NewState->Transitions = Template->Transitions;
	for (FStateTreeTransition& Transition : NewState->Transitions)
	{
		Transition.ID = FGuid::NewGuid();
		RenewIds(Transition.Conditions);
	}

	const int32 TemplateIndex = Parent->Children.IndexOfByKey(Template);
	Parent->Children.Insert(NewState, TemplateIndex + 1);

	// Sequenced cycle: Template --completed--> Sibling becomes Template -> NewState -> Sibling.
	int32 Rewired = 0;
	for (FStateTreeTransition& Transition : Template->Transitions)
	{
		if (!EnumHasAnyFlags(Transition.Trigger, EStateTreeTransitionTrigger::OnStateCompleted)
			|| Transition.State.LinkType != EStateTreeTransitionType::GotoState) continue;
		const bool bToSibling = Parent->Children.ContainsByPredicate([&Transition, NewState](const UStateTreeState* Child)
		{
			return Child && Child != NewState && Child->ID == Transition.State.ID;
		});
		if (!bToSibling) continue;
		Transition.State.ID = NewState->ID;
		Transition.State.Name = NewState->Name;
		++Rewired;
	}

	FStateTreeCompilerLog CompilerLog;
	FStateTreeCompiler Compiler(CompilerLog);
	if (!Compiler.Compile(*StateTree) || !StateTree->IsReadyToRun())
	{
		CompilerLog.DumpToLog(LogTemp);
		OutReport = TEXT("Compile failed after inserting the state (see Output Log). The asset was not saved.");
		return false;
	}
	UPackage* Package = StateTree->GetOutermost();
	Package->MarkPackageDirty();
	const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	const bool bSaved = UPackage::SavePackage(Package, StateTree, *Filename, SaveArgs);
	OutReport = FString::Printf(TEXT("Inserted %s after %s under %s; rewired %d completion transition(s); saved=%d"),
		*NewState->Name.ToString(), *Template->Name.ToString(), *Parent->Name.ToString(), Rewired, bSaved ? 1 : 0);
	return bSaved;
#else
	OutReport = TEXT("Editor only");
	return false;
#endif
}
