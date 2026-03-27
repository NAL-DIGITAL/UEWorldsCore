// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWDownedStateComponent.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogUWBRDowned, Log, All);

/**
 * Player life state for Battle Royale DBNO (Down But Not Out) system.
 */
UENUM(BlueprintType)
enum class EUWPlayerLifeState : uint8
{
	/** Player is alive and active */
	Alive,
	/** Player is downed (DBNO) — can crawl, can be revived */
	Downed,
	/** Player is permanently dead */
	Dead,
	/** Player is spectating after death */
	Spectating
};

// ========== Delegates ==========
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnDowned, APawn*, Attacker);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnReviveStarted, APawn*, Revivor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnReviveCancelled);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnRevived, APawn*, Revivor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnPlayerDied, APawn*, Killer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnLifeStateChanged, EUWPlayerLifeState, NewState, EUWPlayerLifeState, OldState);

/**
 * UWDownedStateComponent - DBNO (Down But Not Out) system for Battle Royale.
 *
 * Attach to a character to enable the downed/revive flow:
 *   Alive -> Downed (bleedout timer) -> Dead -> Spectating
 *                  \-> Revived -> Alive
 *
 * Features:
 * - Configurable bleedout timer (DownedHealthDecayRate)
 * - Teammate revive channeling with progress
 * - Optional self-revive (longer channel time)
 * - Down count limit (MaxDownsBeforeDeath)
 * - Crawl movement at reduced speed while downed
 * - Automatic spectator transition on death
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWDownedStateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWDownedStateComponent();

	// ========== Configuration ==========

	/** Maximum health pool while downed (bleedout HP) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Downed", meta = (ClampMin = "1.0"))
	float DownedHealthMax = 100.0f;

	/** HP lost per second while downed (bleedout rate) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Downed", meta = (ClampMin = "0.0"))
	float DownedHealthDecayRate = 5.0f;

	/** Seconds a teammate must channel to revive */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Downed", meta = (ClampMin = "0.1"))
	float ReviveTime = 5.0f;

	/** Fraction of max health restored after revive (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Downed", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float ReviveHealthPercent = 0.3f;

	/** After this many downs, next down is instant death. 0 = unlimited downs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Downed", meta = (ClampMin = "0"))
	int32 MaxDownsBeforeDeath = 3;

	/** Self-revive channel time. 0 = self-revive disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Downed", meta = (ClampMin = "0.0"))
	float SelfReviveTime = 0.0f;

	/** Movement speed while downed (crawling). UE units/sec. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Downed", meta = (ClampMin = "0.0"))
	float DownedMoveSpeed = 100.0f;

	// ========== Replicated State ==========

	/** Current life state */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_LifeState, Category = "UW|BattleRoyale|Downed")
	EUWPlayerLifeState LifeState = EUWPlayerLifeState::Alive;

	/** Current downed HP (decays over time) */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Downed")
	float DownedHealthCurrent = 0.0f;

	/** How many times this player has been downed this match */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Downed")
	int32 DownCount = 0;

	/** Who is currently reviving us (null if nobody) */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Downed")
	TWeakObjectPtr<APawn> Revivor;

	// ========== Actions ==========

	/**
	 * Transition to downed state. Server only.
	 * Call this instead of Kill() when the character's health reaches 0 in BR mode.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|Downed")
	void EnterDownedState();

	/**
	 * Begin reviving this downed player.
	 * @param InRevivor The pawn performing the revive.
	 * @return true if revive started, false if invalid state.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|Downed")
	bool StartRevive(APawn* InRevivor);

	/** Cancel an in-progress revive. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|Downed")
	void CancelRevive();

	/** Permanently kill this player (skip downed, go straight to Dead). Server only. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|Downed")
	void Die();

	/** Reset the component for a new match (clears DownCount, resets to Alive). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|Downed")
	void ResetForNewMatch();

	// ========== Queries ==========

	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Downed")
	bool IsDowned() const { return LifeState == EUWPlayerLifeState::Downed; }

	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Downed")
	bool IsAlive() const { return LifeState == EUWPlayerLifeState::Alive; }

	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Downed")
	bool IsDead() const { return LifeState == EUWPlayerLifeState::Dead; }

	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Downed")
	bool IsSpectating() const { return LifeState == EUWPlayerLifeState::Spectating; }

	/** Get revive progress as 0-1 fraction. */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Downed")
	float GetReviveProgress() const;

	/** Get downed health as 0-1 fraction. */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Downed")
	float GetDownedHealthPercent() const;

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Downed|Events")
	FUWOnDowned OnDowned;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Downed|Events")
	FUWOnReviveStarted OnReviveStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Downed|Events")
	FUWOnReviveCancelled OnReviveCancelled;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Downed|Events")
	FUWOnRevived OnRevived;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Downed|Events")
	FUWOnPlayerDied OnPlayerDied;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Downed|Events")
	FUWOnLifeStateChanged OnLifeStateChanged;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Revive channel progress in seconds */
	float ReviveProgress = 0.0f;

	/** Whether someone is actively reviving us */
	bool bIsBeingRevived = false;

	/** Whether we are self-reviving (uses SelfReviveTime instead of ReviveTime) */
	bool bIsSelfReviving = false;

	/** Cached original walk speed to restore after revive */
	float CachedOriginalWalkSpeed = 0.0f;

	/** Previous life state for accurate client-side OnRep notifications */
	EUWPlayerLifeState PreviousLifeState = EUWPlayerLifeState::Alive;

	/** Set life state and broadcast change delegate */
	void SetLifeState(EUWPlayerLifeState InNewState);

	/** Complete the revive process */
	void CompleteRevive();

	/** Transition the player to spectator mode */
	void TransitionToSpectator();

	/** Apply downed movement restrictions */
	void ApplyDownedMovement();

	/** Restore normal movement after revive */
	void RestoreNormalMovement();

	UFUNCTION()
	void OnRep_LifeState();
};
