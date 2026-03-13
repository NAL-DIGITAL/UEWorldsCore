// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWTeamSubsystem.generated.h"

class APlayerState;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTeamScoreChanged, int32, TeamId, int32, NewScore);

/**
 * Manages team assignments, membership queries, and team scores.
 * Integrates with IUWTeamMember interface on pawns for per-actor team identity.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWTeamSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Assign a player to a team. Also sets IUWTeamMember on the player's pawn if supported. */
	UFUNCTION(BlueprintCallable, Category = "UW|Teams")
	void AssignTeam(APlayerState* Player, int32 TeamId);

	/** Get all valid players currently on a team. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Teams")
	TArray<APlayerState*> GetTeamMembers(int32 TeamId) const;

	/** Get the current score for a team. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Teams")
	int32 GetTeamScore(int32 TeamId) const;

	/** Add points to a team's score. Broadcasts OnTeamScoreChanged. */
	UFUNCTION(BlueprintCallable, Category = "UW|Teams")
	void AddTeamScore(int32 TeamId, int32 Points);

	/** Get the team ID with the fewest valid members. Returns -1 if no teams exist. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Teams")
	int32 GetSmallestTeam() const;

	/** Get total number of registered teams. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Teams")
	int32 GetTeamCount() const;

	/** Remove a player from their current team. */
	UFUNCTION(BlueprintCallable, Category = "UW|Teams")
	void RemoveFromTeam(APlayerState* Player);

	/** Reset all team scores to zero. */
	UFUNCTION(BlueprintCallable, Category = "UW|Teams")
	void ResetScores();

	/** Broadcast when any team's score changes. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Teams")
	FUWTeamScoreChanged OnTeamScoreChanged;

protected:
	/** Map of TeamId to array of weak player references. */
	TMap<int32, TArray<TWeakObjectPtr<APlayerState>>> Teams;

	/** Map of TeamId to accumulated score. */
	TMap<int32, int32> TeamScores;

	/** Count valid (non-null, non-stale) members for a team. */
	int32 CountValidMembers(int32 TeamId) const;
};
