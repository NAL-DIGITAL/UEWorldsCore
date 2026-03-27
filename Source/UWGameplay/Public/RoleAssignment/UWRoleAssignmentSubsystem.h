// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RoleAssignment/UWRoleTypes.h"
#include "UWRoleAssignmentSubsystem.generated.h"

class APlayerController;
class UAbilitySystemComponent;

// ============================================================================
// Delegates
// ============================================================================

/** Broadcast after AssignRoles() distributes roles to all players. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnRolesAssigned);

/** Broadcast when a player is eliminated (kill or vote-eject). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FUWOnPlayerEliminated,
	APlayerController*, Player,
	FUWRoleDefinition, Role,
	bool, bRevealed);

/** Broadcast when a player's role is publicly revealed. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FUWOnRoleRevealed,
	APlayerController*, Player,
	FUWRoleDefinition, Role);

/** Broadcast when a team achieves its win condition. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FUWOnTeamWins,
	EUWRoleTeam, WinningTeam);

// ============================================================================
// Subsystem
// ============================================================================

/**
 * Server-authoritative role assignment for social-deduction game modes
 * (Among Us, Werewolf, Murder Mystery, Prop Hunt, Mafia, etc.).
 *
 * Roles exist ONLY on the server. Clients query visibility through
 * GetVisibleRoleForPlayer() which enforces information asymmetry:
 * - You always see your own role.
 * - Impostors with bSeesOtherImpostors see fellow impostors.
 * - Revealed roles are visible to everyone.
 * - Everything else returns an empty "Unknown" definition.
 *
 * GAS abilities listed in FUWRoleDefinition::Abilities are automatically
 * granted on assignment and removed on elimination.
 */
UCLASS()
class UWGAMEPLAY_API UUWRoleAssignmentSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	// ========== Configuration ==========

	/**
	 * Set the pool of roles available for assignment this match.
	 * Must be called before AssignRoles(). Order does not matter;
	 * assignment respects AssignmentPriority, MinPlayers, and MaxCount.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles")
	void SetRolePool(const TArray<FUWRoleDefinition>& Roles);

	/** Get the currently configured role pool. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles")
	const TArray<FUWRoleDefinition>& GetRolePool() const { return RolePool; }

	// ========== Assignment ==========

	/**
	 * Randomly assign roles from the pool to the given players.
	 * Uses FRandomStream (seeded) for reproducible assignments (useful for replays).
	 * Respects MinPlayers / MaxCount constraints.
	 * Players not covered by a special role receive a default Innocent role.
	 * Grants GAS abilities listed in each role definition.
	 *
	 * @param Players      Active player controllers to assign roles to.
	 * @param RandomSeed   Seed for the random stream. 0 = use FMath::Rand().
	 * @return true if roles were successfully assigned.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles")
	bool AssignRoles(const TArray<APlayerController*>& Players, int32 RandomSeed = 0);

	/** Whether roles have been assigned this match. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles")
	bool AreRolesAssigned() const { return bRolesAssigned; }

	// ========== Queries (Server-Only for secret data) ==========

	/**
	 * Get a player's actual role. SERVER ONLY.
	 * Returns false if the player has no assignment.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles")
	bool GetPlayerRole(APlayerController* Player, FUWRoleDefinition& OutRole) const;

	/**
	 * What a Viewer can see about a Target's role (information asymmetry).
	 * Safe to call on clients — returns appropriately filtered data.
	 *
	 * Visibility rules:
	 *  - Same player: own role.
	 *  - bSeesOtherImpostors + same team (Impostor): sees role.
	 *  - bRevealed: everyone sees.
	 *  - Otherwise: returns empty role (RoleID = NAME_None, DisplayName = "Unknown").
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Roles")
	FUWRoleDefinition GetVisibleRoleForPlayer(APlayerController* Viewer, APlayerController* Target) const;

	/** Get the full assignment record for a player. SERVER ONLY. */
	const FUWRoleAssignment* GetAssignment(APlayerController* Player) const;

	/** Get all current role assignments. SERVER ONLY. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles")
	const TArray<FUWRoleAssignment>& GetAllAssignments() const { return Assignments; }

	// ========== State Changes ==========

	/**
	 * Eliminate a player (kill or vote-eject).
	 * Marks them dead, optionally reveals their role, removes GAS abilities,
	 * then checks win conditions.
	 *
	 * @param Player      The player to eliminate.
	 * @param bRevealRole If true, role becomes visible to all players.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles")
	void EliminatePlayer(APlayerController* Player, bool bRevealRole = true);

	/**
	 * Publicly reveal a player's role without eliminating them.
	 * Useful for detective abilities or end-of-game reveals.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles")
	void RevealRole(APlayerController* Player);

	/**
	 * Reveal all roles (end-of-game). Broadcasts OnRoleRevealed for each.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles")
	void RevealAllRoles();

	// ========== Win Conditions ==========

	/**
	 * Check if any team has met its win condition.
	 * Automatically called after each elimination.
	 *
	 * Default rules:
	 *  - Innocents win when all Impostors are eliminated.
	 *  - Impostors win when alive Impostors >= alive Innocents.
	 *
	 * @return The winning team, or EUWRoleTeam::Spectator if no winner yet.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles")
	EUWRoleTeam CheckWinConditions();

	/** Count alive players belonging to a specific team. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles")
	int32 GetAlivePlayerCount(EUWRoleTeam Team) const;

	/** Count total alive players across all teams. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles")
	int32 GetTotalAlivePlayerCount() const;

	/** Is a specific player still alive? */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Roles")
	bool IsPlayerAlive(APlayerController* Player) const;

	// ========== Reset ==========

	/** Clear all assignments and role state. Call between matches. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Roles")
	void ResetRoles();

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Roles|Events")
	FUWOnRolesAssigned OnRolesAssigned;

	UPROPERTY(BlueprintAssignable, Category = "UW|Roles|Events")
	FUWOnPlayerEliminated OnPlayerEliminated;

	UPROPERTY(BlueprintAssignable, Category = "UW|Roles|Events")
	FUWOnRoleRevealed OnRoleRevealed;

	UPROPERTY(BlueprintAssignable, Category = "UW|Roles|Events")
	FUWOnTeamWins OnTeamWins;

protected:
	/** All active role assignments. Authoritative on server only. */
	UPROPERTY()
	TArray<FUWRoleAssignment> Assignments;

	/** Available roles for this match, configured via SetRolePool(). */
	UPROPERTY()
	TArray<FUWRoleDefinition> RolePool;

	/** Whether AssignRoles() has been called this match. */
	bool bRolesAssigned = false;

	/** Whether a winner has been declared (prevents re-checking). */
	bool bMatchDecided = false;

private:
	/** Find a mutable assignment for a player. Returns nullptr if not found. */
	FUWRoleAssignment* FindAssignment(APlayerController* Player);

	/** Find a const assignment for a player. Returns nullptr if not found. */
	const FUWRoleAssignment* FindAssignment(APlayerController* Player) const;

	/** Grant GAS abilities from the role definition to the player's ASC. */
	void GrantRoleAbilities(FUWRoleAssignment& Assignment);

	/** Remove GAS abilities previously granted by GrantRoleAbilities(). */
	void RemoveRoleAbilities(FUWRoleAssignment& Assignment);

	/** Try to find the player's AbilitySystemComponent. */
	UAbilitySystemComponent* GetASCForPlayer(APlayerController* PC) const;

	/** Build the default "Innocent" role used as fallback. */
	static FUWRoleDefinition MakeDefaultInnocentRole();

	/** Build the "Unknown" placeholder returned for hidden roles. */
	static FUWRoleDefinition MakeUnknownRole();
};
