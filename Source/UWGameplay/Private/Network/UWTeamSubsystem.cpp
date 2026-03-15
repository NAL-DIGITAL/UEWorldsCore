// Copyright NALWorlds Team. All Rights Reserved.

#include "Network/UWTeamSubsystem.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "Interfaces/UWTeamMember.h"

void UUWTeamSubsystem::AssignTeam(APlayerState* Player, int32 TeamId)
{
	if (!Player)
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWTeamSubsystem::AssignTeam - Null PlayerState."));
		return;
	}

	// Remove from any existing team first
	RemoveFromTeam(Player);

	// Ensure the team array exists
	TArray<TWeakObjectPtr<APlayerState>>& Members = Teams.FindOrAdd(TeamId);
	Members.Add(Player);

	// Ensure the team has a score entry
	if (!TeamScores.Contains(TeamId))
	{
		TeamScores.Add(TeamId, 0);
	}

	// Try to set the team on the player's pawn via IUWTeamMember
	APawn* Pawn = Player->GetPawn();
	if (Pawn && Pawn->Implements<UUWTeamMember>())
	{
		IUWTeamMember::Execute_SetTeamId(Pawn, TeamId);
	}

	UE_LOG(LogTemp, Log, TEXT("UUWTeamSubsystem: Assigned player '%s' to team %d."),
		*Player->GetPlayerName(), TeamId);
}

TArray<APlayerState*> UUWTeamSubsystem::GetTeamMembers(int32 TeamId) const
{
	TArray<APlayerState*> Result;

	const TArray<TWeakObjectPtr<APlayerState>>* Members = Teams.Find(TeamId);
	if (!Members)
	{
		return Result;
	}

	for (const TWeakObjectPtr<APlayerState>& WeakPlayer : *Members)
	{
		if (APlayerState* Player = WeakPlayer.Get())
		{
			Result.Add(Player);
		}
	}
	return Result;
}

int32 UUWTeamSubsystem::GetTeamScore(int32 TeamId) const
{
	const int32* Score = TeamScores.Find(TeamId);
	return Score ? *Score : 0;
}

void UUWTeamSubsystem::AddTeamScore(int32 TeamId, int32 Points)
{
	int32& Score = TeamScores.FindOrAdd(TeamId);
	Score += Points;
	OnTeamScoreChanged.Broadcast(TeamId, Score);
}

int32 UUWTeamSubsystem::GetSmallestTeam() const
{
	if (Teams.Num() == 0)
	{
		return -1;
	}

	int32 SmallestTeamId = -1;
	int32 SmallestCount = TNumericLimits<int32>::Max();

	for (const auto& Pair : Teams)
	{
		const int32 Count = CountValidMembers(Pair.Key);
		if (Count < SmallestCount)
		{
			SmallestCount = Count;
			SmallestTeamId = Pair.Key;
		}
	}

	return SmallestTeamId;
}

int32 UUWTeamSubsystem::GetTeamCount() const
{
	return Teams.Num();
}

void UUWTeamSubsystem::RemoveFromTeam(APlayerState* Player)
{
	if (!Player)
	{
		return;
	}

	for (auto& Pair : Teams)
	{
		TArray<TWeakObjectPtr<APlayerState>>& Members = Pair.Value;
		for (int32 i = Members.Num() - 1; i >= 0; --i)
		{
			if (Members[i].Get() == Player)
			{
				Members.RemoveAt(i);
				return;
			}
		}
	}
}

void UUWTeamSubsystem::ResetScores()
{
	for (auto& Pair : TeamScores)
	{
		Pair.Value = 0;
		OnTeamScoreChanged.Broadcast(Pair.Key, 0);
	}
}

int32 UUWTeamSubsystem::CountValidMembers(int32 TeamId) const
{
	const TArray<TWeakObjectPtr<APlayerState>>* Members = Teams.Find(TeamId);
	if (!Members)
	{
		return 0;
	}

	int32 Count = 0;
	for (const TWeakObjectPtr<APlayerState>& WeakPlayer : *Members)
	{
		if (WeakPlayer.IsValid())
		{
			++Count;
		}
	}
	return Count;
}
