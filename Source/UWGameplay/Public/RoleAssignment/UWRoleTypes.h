// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayAbilitySpec.h"
#include "UWRoleTypes.generated.h"

class UGameplayAbility;
class UTexture2D;

// ============================================================================
// Enums
// ============================================================================

/** Which faction a role belongs to. Determines win conditions and visibility. */
UENUM(BlueprintType)
enum class EUWRoleTeam : uint8
{
	/** Majority team: crew / villagers / innocents. Win by eliminating all impostors. */
	Innocent,
	/** Minority team: killers / wolves / impostors. Win by reaching parity with innocents. */
	Impostor,
	/** Independent: jester, serial killer, etc. Each neutral role has its own win condition. */
	Neutral,
	/** Dead / eliminated. Moved here on death. */
	Spectator,
	/** Match decided in a draw (no team won, e.g. all players dead simultaneously). */
	Undecided
};

/** Phase of the voting round. Drives the UI state machine. */
UENUM(BlueprintType)
enum class EUWVotingPhase : uint8
{
	/** No active voting round. */
	None,
	/** Players discuss before casting votes. */
	Discussion,
	/** Players cast votes (or skip). */
	Voting,
	/** Votes have been tallied; showing the results breakdown. */
	Results,
	/** Ejected player reveal / animation window. */
	Execution
};

// ============================================================================
// Structs
// ============================================================================

/**
 * Defines a role that can be assigned in a social-deduction match.
 * Configured per match via data assets or runtime setup.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWRoleDefinition
{
	GENERATED_BODY()

	/** Unique identifier for this role (e.g. "Impostor", "Sheriff", "Jester"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles")
	FName RoleID;

	/** Localised display name shown in the role reveal UI. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles")
	FText DisplayName;

	/** Flavour text / tooltip description. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles")
	FText Description;

	/** Which faction this role belongs to. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles")
	EUWRoleTeam Team = EUWRoleTeam::Innocent;

	/** Optional icon shown in HUD / role reveal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles")
	TSoftObjectPtr<UTexture2D> Icon;

	/** GAS abilities granted when a player receives this role. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles")
	TArray<TSubclassOf<UGameplayAbility>> Abilities;

	/** Whether this role can participate in the voting phase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles")
	bool bCanVote = true;

	/** Whether other players may vote to eject this role. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles")
	bool bCanBeVoted = true;

	/** Whether this role can perform kill actions (impostor ability). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles")
	bool bCanKill = false;

	/** Whether this role can see other members of the Impostor team. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles")
	bool bSeesOtherImpostors = false;

	/** Minimum total player count for this role to appear in the pool. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles", meta = (ClampMin = "0"))
	int32 MinPlayers = 0;

	/** Maximum number of players that may receive this role in a single match. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles", meta = (ClampMin = "1"))
	int32 MaxCount = 1;

	/** Priority when assigning from the pool. Higher = assigned first. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Roles", meta = (ClampMin = "0"))
	int32 AssignmentPriority = 0;

	bool IsValid() const { return !RoleID.IsNone(); }

	bool operator==(const FUWRoleDefinition& Other) const { return RoleID == Other.RoleID; }
	bool operator!=(const FUWRoleDefinition& Other) const { return RoleID != Other.RoleID; }
};

/**
 * Runtime state for a single player's role assignment.
 * Server-authoritative: only the server holds the full set.
 * Clients receive a filtered view through GetVisibleRoleForPlayer().
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWRoleAssignment
{
	GENERATED_BODY()

	/** The player controller that owns this assignment. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Roles")
	TWeakObjectPtr<APlayerController> Player;

	/** The assigned role definition. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Roles")
	FUWRoleDefinition Role;

	/** Whether the player is still alive this match. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Roles")
	bool bAlive = true;

	/** Whether the role has been publicly revealed (death reveal, vote eject, etc.). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Roles")
	bool bRevealed = false;

	/** GAS ability handles granted for this role (for cleanup on role change / elimination). */
	TArray<FGameplayAbilitySpecHandle> GrantedAbilityHandles;
};

/**
 * Result entry from a voting round's tally.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWVoteResult
{
	GENERATED_BODY()

	/** The player who was voted for. Null/invalid = skip-vote bucket. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Roles|Voting")
	TWeakObjectPtr<APlayerController> Target;

	/** Number of votes this target received. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Roles|Voting")
	int32 VoteCount = 0;

	/** Whether this target was ejected as a result of the vote. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Roles|Voting")
	bool bEjected = false;
};
