// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWTimeRewindSubsystem.generated.h"

class UUWTimeRewindComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnWorldRewindStarted, float, Duration, FVector, Epicenter);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnWorldRewindEnded);

/**
 * UWTimeRewindSubsystem — coordinates global "freeze world & rewind affected actors"
 * effects.
 *
 * Two cooperating concerns:
 *  1. RegisterRewindingActor / UnregisterRewindingActor are called by the per-actor
 *     UUWTimeRewindComponent on its own StartRewind/StopRewind. The subsystem tracks
 *     them so it knows when ALL rewinding actors are done.
 *  2. StartWorldRewind broadcasts a localized rewind effect: every actor inside
 *     Radius of Epicenter that has a UUWTimeRewindComponent is told to rewind.
 *     While at least one actor is rewinding the subsystem can optionally set
 *     world time dilation to 0 for everyone else (frozen world feel).
 */
UCLASS()
class UWGAMEPLAY_API UUWTimeRewindSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== Subsystem Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** Convenience accessor. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind", meta = (WorldContext = "WorldContext"))
	static UUWTimeRewindSubsystem* Get(const UObject* WorldContext);

	// ========== Config ==========

	/** When at least one actor is rewinding, slow the rest of the world to this dilation.
	 *  0 = frozen, 1 = unaffected. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind|World")
	float FrozenWorldTimeDilation = 0.0f;

	/** If false, never touches global time dilation (per-actor effects only). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind|World")
	bool bFreezeWorldDuringRewind = true;

	// ========== Tracking API ==========

	/** Called by UWTimeRewindComponent::StartRewind. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	void RegisterRewindingActor(AActor* Actor);

	/** Called by UWTimeRewindComponent::StopRewind. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	void UnregisterRewindingActor(AActor* Actor);

	/** Is any actor currently rewinding (and therefore is the world frozen)? */
	UFUNCTION(BlueprintPure, Category = "UW TimeRewind")
	bool IsWorldRewinding() const { return bIsWorldRewinding; }

	/** Number of actors actively rewinding. */
	UFUNCTION(BlueprintPure, Category = "UW TimeRewind")
	int32 GetActiveRewindCount() const { return RewindingActors.Num(); }

	// ========== Trigger API ==========

	/** Tell every UWTimeRewindComponent within Radius of Epicenter to rewind for Duration. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	int32 StartWorldRewind(float Duration, FVector EpicenterPos, float Radius);

	/** Force-stop all in-progress rewinds. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	void StopAllRewinds();

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW TimeRewind|Events")
	FUWOnWorldRewindStarted OnWorldRewindStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW TimeRewind|Events")
	FUWOnWorldRewindEnded OnWorldRewindEnded;

private:
	/** Set of actors currently rewinding (weak — auto-clears destroyed entries). */
	TSet<TWeakObjectPtr<AActor>> RewindingActors;

	bool bIsWorldRewinding = false;

	/** Cached prior dilation value so we can restore it. */
	float CachedWorldDilation = 1.0f;

	void EnterFrozenWorld();
	void LeaveFrozenWorld();
};
