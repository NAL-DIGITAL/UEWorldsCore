// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UWRespawnBeacon.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogUWBRBeacon, Log, All);

// ========== Delegates ==========
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnRespawnStarted, APlayerController*, User, APlayerController*, DeadPlayer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnRespawnCompleted, APlayerController*, RespawnedPlayer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnRespawnCancelled);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnBeaconCooldownComplete);

/**
 * AUWRespawnBeacon - Apex Legends-style respawn point for dead teammates.
 *
 * A living teammate channels the beacon for RespawnTime seconds to bring back
 * a dead teammate at the RespawnPoint location. The beacon then goes on cooldown
 * (or is consumed if bOneTimeUse). Respawned players return with a basic loadout.
 *
 * Usage:
 *   1. Place beacons around the map.
 *   2. When a teammate dies, a living player approaches and calls StartRespawn().
 *   3. After channeling completes, the dead player is respawned at the beacon.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API AUWRespawnBeacon : public AActor
{
	GENERATED_BODY()

public:
	AUWRespawnBeacon();

	// ========== Components ==========

	/** Visual mesh for the beacon */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BeaconMesh;

	/** Interaction range sphere */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class USphereComponent> InteractionRange;

	/** Scene component marking where respawned player appears */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> RespawnPoint;

	// ========== Configuration ==========

	/** Seconds to channel the beacon to trigger a respawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Beacon", meta = (ClampMin = "0.1"))
	float RespawnTime = 7.0f;

	/** Cooldown in seconds after successful use before it can be used again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Beacon", meta = (ClampMin = "0.0"))
	float Cooldown = 120.0f;

	/** If true, beacon is destroyed/disabled after one use (no cooldown) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Beacon")
	bool bOneTimeUse = false;

	// ========== Replicated State ==========

	/** Is the beacon available for use? */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Beacon")
	bool bIsAvailable = true;

	/** Is someone currently channeling this beacon? */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Beacon")
	bool bIsInUse = false;

	/** Controller of the player using the beacon */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|Beacon")
	TWeakObjectPtr<APlayerController> UsingPlayer;

	// ========== Functions ==========

	/**
	 * Begin channeling the beacon to respawn a dead teammate.
	 * @param InUser The living player's controller.
	 * @param InDeadTeammate The dead player's controller.
	 * @return true if channeling started, false if beacon unavailable or invalid params.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|Beacon")
	bool StartRespawn(APlayerController* InUser, APlayerController* InDeadTeammate);

	/** Cancel an in-progress respawn channel. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|Beacon")
	void CancelRespawn();

	/** Is the beacon currently available? */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Beacon")
	bool IsAvailable() const { return bIsAvailable && !bIsInUse; }

	/** Get channel progress as 0-1 fraction. */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Beacon")
	float GetUseProgress() const;

	/** Get remaining cooldown time. */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|Beacon")
	float GetCooldownRemaining() const { return CooldownTimer; }

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Beacon|Events")
	FUWOnRespawnStarted OnRespawnStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Beacon|Events")
	FUWOnRespawnCompleted OnRespawnCompleted;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Beacon|Events")
	FUWOnRespawnCancelled OnRespawnCancelled;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Beacon|Events")
	FUWOnBeaconCooldownComplete OnBeaconCooldownComplete;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Channel progress in seconds */
	float UseProgress = 0.0f;

	/** Remaining cooldown time */
	float CooldownTimer = 0.0f;

	/** The dead player being respawned */
	TWeakObjectPtr<APlayerController> DeadTeammate;

	/** Complete the respawn process */
	void CompleteRespawn();

	/** Start cooldown after a successful use */
	void StartCooldown();

	/** Validate that the user is still valid, alive, and in range */
	bool ValidateUser() const;

	/** Maximum distance from beacon for channeling (units) */
	static constexpr float MaxChannelDistance = 350.0f;
};
