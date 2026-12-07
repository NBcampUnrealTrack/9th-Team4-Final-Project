#pragma once
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "GenericTeamAgentInterface.h"
#include "Player/State/NF_PlayerState.h"
#include "Enemy/Monster/Character/NF_Monster.h"

inline bool NFIsTacticalEnemy(const AActor* Source, const AActor* Target)
{
 if (!Source || !Target || Source == Target) return false;
 const auto* SourcePawn = Cast<APawn>(Source);
 const auto* TargetPawn = Cast<APawn>(Target);
 const auto* A = SourcePawn ? SourcePawn->GetPlayerState<ANF_PlayerState>() : nullptr;
 const auto* B = TargetPawn ? TargetPawn->GetPlayerState<ANF_PlayerState>() : nullptr;
 if (A && B && A->NF_TeamID >= 1 && B->NF_TeamID >= 1) return A->NF_TeamID != B->NF_TeamID;
 if (A && Cast<ANF_Monster>(Target)) return true;
 auto SourceTeam = FGenericTeamId::GetTeamIdentifier(Source);
 auto TargetTeam = FGenericTeamId::GetTeamIdentifier(Target);
 if (SourceTeam == FGenericTeamId::NoTeam && SourcePawn) SourceTeam = FGenericTeamId::GetTeamIdentifier(SourcePawn->GetController());
 if (TargetTeam == FGenericTeamId::NoTeam && TargetPawn) TargetTeam = FGenericTeamId::GetTeamIdentifier(TargetPawn->GetController());
 return SourceTeam != FGenericTeamId::NoTeam && TargetTeam != FGenericTeamId::NoTeam
  && FGenericTeamId::GetAttitude(SourceTeam, TargetTeam) == ETeamAttitude::Hostile;
}
