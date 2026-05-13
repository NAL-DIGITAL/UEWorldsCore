// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWFlightAssistantSubsystem.generated.h"

class APawn;
class AActor;
class UUWFlightComponent;

/**
 * Per-pawn autopilot configuration. Stored inside the assistant subsystem.
 */
USTRUCT()
struct FUWFlightAutopilotEntry
{
	GENERATED_BODY()

	UPROPERTY()
	TWeakObjectPtr<APawn> Pawn;

	UPROPERTY()
	FVector TargetWaypoint = FVector::ZeroVector;

	UPROPERTY()
	TWeakObjectPtr<AActor> TrackedTarget;

	/** Throttle scalar 0..1 requested during the assist (combat: 0.8, cruise: 0.6). */
	UPROPERTY()
	float DesiredThrottleNorm = 0.6f;

	/** Tolerance (cm) for declaring "waypoint reached". */
	UPROPERTY()
	float AcceptanceRadius = 300.0f;

	UPROPERTY()
	bool bActive = false;
};

/**
 * UUWFlightAssistantSubsystem — world-scoped autopilot service. Drives any
 * pawn carrying a UUWFlightComponent toward a waypoint or auto-aim target by
 * adjusting throttle / yaw / pitch / roll each tick.
 *
 * The subsystem is intentionally simple (no full PID per axis) — it produces
 * proportional inputs in the [-1,1] range based on heading error, which the
 * flight component clamps. Good enough for AI ships, queue-jumping waypoint
 * playback, or "follow me" behaviours.
 *
 * One entry per pawn. Stops automatically when the pawn or target is
 * destroyed.
 */
UCLASS()
class UWGAMEPLAY_API UUWFlightAssistantSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// ===== USubsystem =====
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ===== UTickableWorldSubsystem =====
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;

	// ===== Autopilot API =====

	/**
	 * Set / replace the autopilot waypoint for a pawn.  Uses DesiredThrottleNorm=0.6.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Autopilot")
	void SetTargetWaypoint(APawn* Pawn, FVector Destination);

	/**
	 * Fly Pawn toward Destination, requesting (SpeedNorm in 0..1) of MaxThrottle.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Autopilot")
	void FlyTo(APawn* Pawn, FVector Destination, float SpeedNorm = 0.6f);

	/**
	 * Continually rotate Pawn so its forward vector aligns with Target.
	 * Translates to combat / look-at behaviour.  Throttle is left at whatever
	 * value the controller last set — assistant only rotates.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Autopilot")
	void TrackTarget(APawn* Pawn, AActor* Target);

	/**
	 * Cancel all autopilot for Pawn. Pawn keeps last manual inputs.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Autopilot")
	void StopAutopilot(APawn* Pawn);

	UFUNCTION(BlueprintPure, Category = "UW|Flight|Autopilot")
	bool IsAutopilotActive(APawn* Pawn) const;

private:
	UPROPERTY()
	TArray<FUWFlightAutopilotEntry> Entries;

	FUWFlightAutopilotEntry* FindEntry(APawn* Pawn);
	FUWFlightAutopilotEntry& FindOrAddEntry(APawn* Pawn);
	void GarbageCollect();

	/** Returns flight component or nullptr. */
	static UUWFlightComponent* GetFlight(APawn* Pawn);

	/**
	 * Steers Pawn toward TargetWorld. Sets yaw/pitch/throttle on Flight.
	 * Returns true if pawn is within entry.AcceptanceRadius (waypoint done).
	 */
	bool SteerToward(APawn* Pawn, UUWFlightComponent* Flight,
		const FVector& TargetWorld, const FUWFlightAutopilotEntry& Entry,
		bool bSetThrottle) const;
};
