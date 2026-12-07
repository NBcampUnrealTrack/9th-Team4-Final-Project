#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "NF_BuildUISubsystem.generated.h"

class UNF_BuildShopViewModel;
class UNF_BuildShopScreenWidget;
class UNF_BuildComponent;
class UWorld;

UCLASS()
class PROJECT_NF_API UNF_BuildUISubSystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	UFUNCTION(BlueprintCallable, Category = "NF|Build|UI")
	void ConfigureScreen(TSubclassOf<UNF_BuildShopScreenWidget> InScreenClass);

	virtual void Deinitialize() override;

private:

	void HandleBuildSourceChanged(UNF_BuildComponent* NewBuild);

	void RefreshScreen();
	void CloseScreen();
	void HandleWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);
	FDelegateHandle WorldCleanupHandle;
	TWeakObjectPtr<UWorld> BoundWorld;

	UPROPERTY(Transient)
	TObjectPtr<UNF_BuildShopViewModel> ShopViewModel;

	UPROPERTY(Transient)
	TSubclassOf<UNF_BuildShopScreenWidget> ScreenClass;

	UPROPERTY(Transient)
	TObjectPtr<UNF_BuildShopScreenWidget> Screen;

};
