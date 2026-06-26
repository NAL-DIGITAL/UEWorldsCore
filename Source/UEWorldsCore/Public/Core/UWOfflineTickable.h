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
 * Lives in UEWorldsCore (not UWGameplay) so that UWObjects (UWDropper, UWPetEgg)
 * can implement it without pulling in UWGameplay — UWGameplay depends on
 * UWObjects (game modes, starter kits), so the reverse dep would create a
 * cyclic DLL import that Windows cannot resolve at editor startup.
 *
 * The matching subsystem (UUWOfflineProgressionSubsystem) lives in UWGameplay
 * and discovers implementors via reflection at login time.
 *
 * When a player logs in, UUWOfflineProgressionSubsystem calculates the
 * elapsed real-world seconds since the last logout and calls FastForward()
 * on every registered implementor.
 */
UINTERFACE(MinimalAPI, Blueprintable)
class UUWOfflineTickable : public UInterface
{
	GENERATED_BODY()
};

class UEWORLDSCORE_API IUWOfflineTickable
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
