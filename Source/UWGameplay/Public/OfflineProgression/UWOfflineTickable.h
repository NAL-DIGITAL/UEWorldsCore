// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "UWOfflineTickable.generated.h"

/**
 * Interface for objects that can fast-forward their state after a player's
 * offline period.  Any UObject (component, actor, subsystem) can implement
 * this to participate in the offline-progression pipeline.
 *
 * When a player logs in, UUWOfflineProgressionSubsystem calculates the
 * elapsed real-world seconds since the last logout and calls FastForward()
 * on every registered implementor.
 *
 * Integration examples (do NOT modify these files -- implementors add the
 * interface to their own class declarations):
 *
 *   UWFarmPlot::FastForward       -- advance crop growth stages based on
 *                                    elapsed time, clamped by growth rate
 *   UWProcessingComponent::FastForward -- complete queued recipes that would
 *                                         have finished during offline time
 *   UWPetCompanion::FastForward   -- apply hunger/loyalty decay scaled by
 *                                    elapsed hours
 *   UWResourceNode::FastForward   -- regenerate resources at natural rate
 *   UWFactoryLine::FastForward    -- produce output items for the elapsed
 *                                    period (input consumed proportionally)
 */
UINTERFACE(MinimalAPI, Blueprintable)
class UUWOfflineTickable : public UInterface
{
	GENERATED_BODY()
};

class UWGAMEPLAY_API IUWOfflineTickable
{
	GENERATED_BODY()

public:
	/**
	 * Called when a player logs in after an offline period.
	 *
	 * Implementations should fast-forward their internal state as if
	 * ElapsedSeconds of real time had passed (grow crops, process recipes,
	 * decay stats, produce resources, etc.).
	 *
	 * The subsystem already clamps ElapsedSeconds to GetMaxOfflineSeconds()
	 * before calling this, so implementors do not need to clamp again.
	 *
	 * @param ElapsedSeconds  Real-world seconds since last logout (already
	 *                        clamped to this object's max offline time).
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|OfflineProgression")
	void FastForward(float ElapsedSeconds);

	/**
	 * Maximum offline time this object supports, in seconds.
	 *
	 * The subsystem clamps the elapsed time to this value before calling
	 * FastForward().  Override to set per-object caps:
	 *
	 *   - Crops might cap at 24 hours (86400)
	 *   - Pet hunger might cap at 48 hours (172800)
	 *   - Factory lines might cap at 7 days (604800)
	 *
	 * Default: 86400 (24 hours).
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|OfflineProgression")
	float GetMaxOfflineSeconds() const;
};
