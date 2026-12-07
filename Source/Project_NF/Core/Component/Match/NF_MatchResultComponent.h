// Core/Component/NF_MatchResultComponent.h
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Common/Data/Struct/NF_MatchResult.h"
#include "NF_MatchResultComponent.generated.h"

class ANF_GameState;
class ANF_PlayerState;

UCLASS()
class PROJECT_NF_API UNF_MatchResultComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void CaptureLeavingPlayer(ANF_PlayerState* PlayerState);

	void BuildPlayerResults(const ANF_GameState& GameState, FNF_MatchResult& OutResult) const;

private:
	FNF_MatchPlayerResult MakePlayerResult(ANF_PlayerState* PlayerState) const;
	float GetMatchBossDamage(ANF_PlayerState* PlayerState) const;

	TMap<int32, FNF_MatchPlayerResult> DepartedPlayerResults;
};