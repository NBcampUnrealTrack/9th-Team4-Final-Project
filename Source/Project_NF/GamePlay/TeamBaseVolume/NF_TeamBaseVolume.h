// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NF_TeamBaseVolume.generated.h"

class UNF_PlayerDataAsset;
class ANF_Player;
class UNavModifierComponent;
class ABlockingVolume;
class UBoxComponent;
class UBillboardComponent;

UCLASS()
class PROJECT_NF_API ANF_TeamBaseVolume : public AActor
{
	GENERATED_BODY()

public:
	ANF_TeamBaseVolume();

protected:
	virtual void BeginPlay() override;
	
public:
	UPROPERTY(EditAnywhere, Category = "NF|OverlapComp")
	TObjectPtr<UBoxComponent> TeamBaseVolumeBoxComponent;
	
	UPROPERTY(EditAnywhere, Category = "NF|OverlapComp")
	TObjectPtr<UBoxComponent> BlockingBoxComponent; 
	
	UPROPERTY(VisibleAnywhere, Category = "NF|Navigation")
	TObjectPtr<UNavModifierComponent> NavModifierComponent;
	
	UPROPERTY(EditAnywhere, Category = "NF|TeamID")
	int32 TeamBaseID = 0;
	

protected:
	UPROPERTY(VisibleAnywhere, Category = "NF|Billboard")
	TObjectPtr<UBillboardComponent> SelectBillboardComponent;
	
	UPROPERTY(EditAnywhere, Category = "NF|DevTest")
	TObjectPtr<UNF_PlayerDataAsset> NF_PlayerDataAsset;
	
private:
	UFUNCTION()
	void OnPlayerOverlap(UPrimitiveComponent* OverlappedComponent,AActor* OtherActor,UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,bool bFromSweep,const FHitResult& SweepResult);
	
	UFUNCTION()
	void OnPlayerEndOverlap(UPrimitiveComponent* OverlappedComponent,AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);
	
	bool IsMyTeamBase(ANF_Player* Player);
	
	bool IsDevTest();
};
