#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/UserWidget.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameplayEffect.h"
#include "GAS/Abilities/Monster/NFGA_MonsterWaterPrison.h"
#include "GAS/Attributes/NF_MonsterAttributeSet.h"
#include "Monster/NF_Monster.h"
#include "Monster/NF_MonsterWaterPrisonComponent.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_MonsterWaterPrisonDeathTest,
	"NF.Monster.WaterPrison.ImmediateDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_MonsterWaterPrisonDeathTest::RunTest(const FString& Parameters)
{
	TGuardValue<bool> AllowActorCallbacks(GAllowActorScriptExecutionInEditor, true);
	const auto Values = UWorld::InitializationValues().AllowAudioPlayback(false)
		.CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false)
		.ShouldSimulatePhysics(false).SetTransactional(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None,
		nullptr, true, ERHIFeatureLevel::Num, &Values);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	APlayerController* ViewerController = World->SpawnActor<APlayerController>();
	ACharacter* Viewer = World->SpawnActor<ACharacter>(FVector(3000.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	// This isolated world has no game mode login or local player initialization.
	ViewerController->SetAsLocalPlayerController();
	World->AddController(ViewerController);
	ViewerController->Possess(Viewer);
	TestTrue(TEXT("The test viewer is the local player"), ViewerController->GetPawn() == Viewer);

	ANF_Monster* Monster = World->SpawnActor<ANF_Monster>();
	auto* Prison = NewObject<UNF_MonsterWaterPrisonComponent>(Monster);
	Monster->AddInstanceComponent(Prison);
	Prison->RegisterComponent();
	Monster->DispatchBeginPlay();
	const UWidgetComponent* StatusWidget = Monster->GetMonsterStatusWidgetComponent();
	UUserWidget* OriginalWidget = StatusWidget->GetUserWidgetObject();
	UAbilitySystemComponent* ASC = Monster->GetAbilitySystemComponent();
	UNF_MonsterAttributeSet* Attributes = Cast<UNF_MonsterAttributeSet>(
		Monster->GetDefaultSubobjectByName(TEXT("MonsterAttributeSet")));
	if (!TestNotNull(TEXT("Native monster attributes exist"), Attributes))
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		return false;
	}
	// This isolated world does not run the normal ASC InitializeComponent phase.
	ASC->AddAttributeSetSubobject(Attributes);

	UGameplayEffect* DamageEffect = NewObject<UGameplayEffect>();
	DamageEffect->DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayModifierInfo& Modifier = DamageEffect->Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UNF_MonsterAttributeSet::GetIncomingDamageAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;
	Modifier.ModifierMagnitude = FScalableFloat(10000.0f);

	APlayerState* FirstAttacker = World->SpawnActor<APlayerState>();
	FGameplayEffectContextHandle FirstContext = ASC->MakeEffectContext();
	FirstContext.AddInstigator(FirstAttacker, FirstAttacker);
	ASC->ApplyGameplayEffectToSelf(DamageEffect, 1.0f, FirstContext);
	TestTrue(TEXT("First lethal damage kills the monster immediately"), Monster->IsDead());
	if (TestNotNull(TEXT("Monster attributes registered"), Attributes))
	{
		TestEqual(TEXT("Health reaches zero instead of staying at one"), Attributes->GetHealth(), 0.0f);
	}
	TestTrue(TEXT("Only corpse removal is deferred"), Prison->ShouldDeferCorpseRemoval());
	TestEqual(TEXT("Corpse has no expiry during prison preparation"), Monster->GetLifeSpan(), 0.0f);
	TestFalse(TEXT("Preparation hides the shared status widget"), StatusWidget->IsVisible());

	APlayerState* SecondAttacker = World->SpawnActor<APlayerState>();
	ViewerController->PlayerState = SecondAttacker;
	FGameplayEffectContextHandle SecondContext = ASC->MakeEffectContext();
	SecondContext.AddInstigator(SecondAttacker, SecondAttacker);
	ASC->ApplyGameplayEffectToSelf(DamageEffect, 1.0f, SecondContext);
	TestTrue(TEXT("Preparation consumes post-death damage"), Prison->TryHandleDamage(10000.0f));

	// Advance the component's real preparation timer, then damage through GAS again.
	++GFrameCounter;
	World->GetTimerManager().Tick(0.01f);
	++GFrameCounter;
	World->GetTimerManager().Tick(3.1f);
	TestFalse(TEXT("Active prison hides its health from distant players"), StatusWidget->IsVisible());
	Viewer->SetActorLocation(FVector(400.0f, 0.0f, 0.0f));
	++GFrameCounter;
	World->GetTimerManager().Tick(0.21f);
	TestTrue(TEXT("Approaching the prison shows the shared status widget"), StatusWidget->IsVisible());
	Viewer->SetActorLocation(FVector(3000.0f, 0.0f, 0.0f));
	++GFrameCounter;
	World->GetTimerManager().Tick(0.21f);
	TestFalse(TEXT("Leaving the status range hides the shared status widget"), StatusWidget->IsVisible());
	TestTrue(TEXT("Active prison reuses the monster's widget instance"), StatusWidget->GetUserWidgetObject() == OriginalWidget);
	TestTrue(TEXT("Active prison reuses the configured widget class"), StatusWidget->GetWidgetClass() == Monster->GetMonsterStatusWidgetClass());
	if (TestNotNull(TEXT("The shared widget is initialized"), OriginalWidget))
	{
		const UTextBlock* Name = Cast<UTextBlock>(OriginalWidget->GetWidgetFromName(TEXT("TXT_MonsterName")));
		if (TestNotNull(TEXT("Prison uses the existing name label"), Name))
		{
			TestEqual(TEXT("Name identifies the prison"), Name->GetText().ToString(), FString(TEXT("물감옥")));
		}
		const UProgressBar* Bar = Cast<UProgressBar>(OriginalWidget->GetWidgetFromName(TEXT("PB_Health")));
		if (TestNotNull(TEXT("Prison uses the existing health bar"), Bar))
		{
			TestEqual(TEXT("The bar starts full"), Bar->GetPercent(), 1.0f);
			TestTrue(TEXT("The active prison accepts damage"), Prison->TryHandleDamage(25.0f, FirstAttacker));
			TestFalse(TEXT("Another player's hit does not reveal the bar"), StatusWidget->IsVisible());
			TestTrue(TEXT("The active prison accepts additional damage"), Prison->TryHandleDamage(25.0f, SecondAttacker));
			TestTrue(TEXT("Only the local attacker sees the shared bar beyond its range"), StatusWidget->IsVisible());
			TestEqual(TEXT("Nonlethal damage updates the bar"), Bar->GetPercent(), 0.75f);
		}
	}
	ASC->ApplyGameplayEffectToSelf(DamageEffect, 1.0f, SecondContext);
	TestFalse(TEXT("Breaking the prison hides the shared widget"), StatusWidget->IsVisible());
	TestFalse(TEXT("Prison damage still works after the death flag was set"),
		Prison->ShouldDeferCorpseRemoval());
	TestTrue(TEXT("Breaking the prison starts corpse removal"), Monster->GetLifeSpan() > 0.0f);
	TestEqual(TEXT("Prison destruction does not resurrect the monster"), Attributes->GetHealth(), 0.0f);
	TestTrue(TEXT("Breaking the prison does not replace the original killer"),
		Attributes->GetLethalDamageInstigatorPlayerState() == FirstAttacker);

	Viewer->SetActorLocation(FVector(400.0f, 0.0f, 0.0f));
	ANF_Monster* TimeoutMonster = World->SpawnActor<ANF_Monster>(
		FVector(1000.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	auto* TimeoutPrison = NewObject<UNF_MonsterWaterPrisonComponent>(TimeoutMonster);
	TimeoutMonster->AddInstanceComponent(TimeoutPrison);
	TimeoutPrison->RegisterComponent();
	TimeoutMonster->DispatchBeginPlay();
	UAbilitySystemComponent* TimeoutASC = TimeoutMonster->GetAbilitySystemComponent();
	auto* TimeoutAttributes = Cast<UNF_MonsterAttributeSet>(
		TimeoutMonster->GetDefaultSubobjectByName(TEXT("MonsterAttributeSet")));
	TimeoutASC->AddAttributeSetSubobject(TimeoutAttributes);
	TimeoutASC->GiveAbility(FGameplayAbilitySpec(UNFGA_MonsterWaterPrison::StaticClass(), 1));
	FClassProperty* AbilityProperty = FindFProperty<FClassProperty>(
		UNF_MonsterWaterPrisonComponent::StaticClass(), TEXT("ExplosionAbilityClass"));
	AbilityProperty->SetPropertyValue_InContainer(
		TimeoutPrison, UNFGA_MonsterWaterPrison::StaticClass());
	TimeoutASC->ApplyGameplayEffectToSelf(DamageEffect, 1.0f, TimeoutASC->MakeEffectContext());
	++GFrameCounter;
	World->GetTimerManager().Tick(0.01f);
	++GFrameCounter;
	World->GetTimerManager().Tick(3.1f);
	TestEqual(TEXT("Corpse remains until the active prison expires"), TimeoutMonster->GetLifeSpan(), 0.0f);
	const UWidgetComponent* TimeoutWidget = TimeoutMonster->GetMonsterStatusWidgetComponent();
	if (TestNotNull(TEXT("A prison that will expire also displays its health"), TimeoutWidget))
	{
		TestTrue(TEXT("Health is visible before the timeout"), TimeoutWidget->IsVisible());
	}
	++GFrameCounter;
	World->GetTimerManager().Tick(5.1f);
	if (TimeoutWidget)
	{
		TestFalse(TEXT("Timeout hides the widget"), TimeoutWidget->IsVisible());
	}
	TestFalse(TEXT("Timeout resolves the prison after death"), TimeoutPrison->ShouldDeferCorpseRemoval());
	TestTrue(TEXT("Timeout begins corpse removal"), TimeoutMonster->GetLifeSpan() > 0.0f);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
