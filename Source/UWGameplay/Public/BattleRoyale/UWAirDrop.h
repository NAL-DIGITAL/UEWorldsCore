// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWAirDrop.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogUWBRAirDrop, Log, All);

class UUWLootTable;
class AUWPickup;

/**
 * Air drop state machine.
 */
UENUM(BlueprintType)
enum class EUWAirDropState : uint8
{
	/** Flying horizontally toward drop target */
	Flying,
	/** Descending with parachute toward ground */
	Descending,
	/** Landed on ground, waiting to be opened */
	Landed,
	/** Crate has been opened, loot spawned */
	Opened,
	/** All loot has been taken */
	Empty
};

// ========== Delegates ==========
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnDropInitiated, FVector, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnAirDropLanded, FVector, Location);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnCrateOpened, APawn*, Opener);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnCrateEmpty);

/**
 * AUWAirDrop - Loot crate that flies in from the sky, descends with a parachute,
 * and lands with a signal flare. Players can open it to spawn pickup actors.
 *
 * Typical usage:
 *   1. Spawn AUWAirDrop at a high-altitude start position.
 *   2. Call InitiateDrop(TargetLocation) — it flies horizontally then descends.
 *   3. On landing, a signal flare particle/light effect marks the location.
 *   4. Player opens via OpenCrate() — loot spawns as AUWPickup actors around the crate.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API AUWAirDrop : public AActor
{
	GENERATED_BODY()

public:
	AUWAirDrop();

	// ========== Components ==========

	/** Crate visual mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> CrateMesh;

	/** Parachute mesh — visible during descent, hidden after landing */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ParachuteMesh;

	/** Interaction range sphere */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class USphereComponent> InteractionRange;

	// ========== Configuration ==========

	/** Altitude at which the crate flies horizontally (UE units) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop", meta = (ClampMin = "100.0"))
	float FlyAltitude = 5000.0f;

	/** Descent speed in units/sec (vertical, during parachute phase) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop", meta = (ClampMin = "10.0"))
	float DescentSpeed = 500.0f;

	/** Horizontal fly speed in units/sec */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop", meta = (ClampMin = "100.0"))
	float FlySpeed = 2000.0f;

	/** Loot tier tag (e.g. UW.LootTier.Legendary) — passed to the loot table for filtering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop")
	FGameplayTag LootTier;

	/** Number of items to generate when crate is opened */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop", meta = (ClampMin = "1"))
	int32 NumItems = 3;

	/** Loot table data asset for generating items */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop")
	TObjectPtr<UUWLootTable> LootTable;

	/** World location to drop the crate at (XY; Z is determined by ground trace) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop")
	FVector DropTarget = FVector::ZeroVector;

	/** Height of the signal flare above the landed crate (UE units) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop", meta = (ClampMin = "0.0"))
	float SignalFlareHeight = 500.0f;

	/** Class of pickup to spawn for loot items (defaults to AUWPickup) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop")
	TSubclassOf<AActor> PickupClass;

	/** Horizontal distance threshold to target before starting descent */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop", meta = (ClampMin = "10.0"))
	float DescentTriggerDistance = 200.0f;

	/** Radius around the crate where loot pickups are spawned */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|AirDrop", meta = (ClampMin = "50.0"))
	float LootSpawnRadius = 150.0f;

	// ========== Replicated State ==========

	/** Current state of the air drop */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_State, Category = "UW|BattleRoyale|AirDrop")
	EUWAirDropState CurrentState = EUWAirDropState::Flying;

	/** Tags of items contained in the crate (populated on generation) */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|AirDrop")
	TArray<FGameplayTag> ContainedLoot;

	// ========== Functions ==========

	/** Start the air drop sequence — fly toward target, then descend. Server only. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|AirDrop")
	void InitiateDrop(FVector InDropTarget);

	/** Open the crate and spawn loot pickups. Returns true if successfully opened. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale|AirDrop")
	bool OpenCrate(APawn* InOpener);

	/** Get current state */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale|AirDrop")
	EUWAirDropState GetState() const { return CurrentState; }

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|AirDrop|Events")
	FUWOnDropInitiated OnDropInitiated;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|AirDrop|Events")
	FUWOnAirDropLanded OnAirDropLanded;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|AirDrop|Events")
	FUWOnCrateOpened OnCrateOpened;

	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|AirDrop|Events")
	FUWOnCrateEmpty OnCrateEmpty;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Set state and fire OnRep */
	void SetState(EUWAirDropState InNewState);

	UFUNCTION()
	void OnRep_State();

	/** Generate loot from the loot table and spawn pickup actors around the crate */
	void GenerateLoot();

	/** Trace down from current position to find ground Z */
	float TraceGroundZ(const FVector& InLocation) const;

	/** Target ground Z (computed when descent begins) */
	float TargetGroundZ = 0.0f;

	/** Flying: direction toward target (normalized, 2D) */
	FVector FlyDirection = FVector::ZeroVector;

	/** Whether the signal flare effect has been activated */
	bool bSignalFlareActive = false;
};
