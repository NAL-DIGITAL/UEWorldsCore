// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UWLanePath.generated.h"

class USplineComponent;
class AUWMinion;

/**
 * Which side of the map this lane belongs to.  Drives spawn direction along
 * the spline (TeamA spawns at distance=0 and walks toward 1; TeamB walks the
 * other way) and visibility queries.
 */
UENUM(BlueprintType)
enum class EUWLaneSide : uint8
{
	TeamA UMETA(DisplayName = "Team A"),
	TeamB UMETA(DisplayName = "Team B")
};

/**
 * AUWLanePath — A spline-driven lane that periodically spawns waves of minions
 * and pushes them toward the enemy nexus.  Stand-alone actor (not an
 * AUWPrimitive — it does not participate in signal wiring; lanes are
 * simulation-side state owned by the MOBA subsystem).
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWLanePath : public AActor
{
	GENERATED_BODY()

public:
	AUWLanePath();

	// ========== Components ==========

	/** Path the minions follow.  Place control points in the editor. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USplineComponent> WaypointSpline;

	// ========== Configuration ==========

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Lane")
	EUWLaneSide SpawnSide = EUWLaneSide::TeamA;

	/** Seconds between minion waves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Lane", meta = (ClampMin = "1.0"))
	float MinionSpawnInterval = 30.f;

	/** Number of minions in each wave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Lane", meta = (ClampMin = "1"))
	int32 WaveSize = 6;

	/** Minion class to instance on each wave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Lane")
	TSubclassOf<AUWMinion> MinionClass;

	/** Identifier for the lane (top=0, mid=1, bot=2 by convention). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Lane")
	int32 LaneIndex = 0;

	// ========== Lifecycle ==========

	/** Server-only.  Begins the wave timer. */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA|Lane")
	void StartSpawning();

	/** Server-only.  Stops the wave timer.  Existing minions persist. */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA|Lane")
	void StopSpawning();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Server-only.  Spawns WaveSize minions at spline distance 0. */
	void SpawnWave();

	FTimerHandle WaveTimerHandle;
};
