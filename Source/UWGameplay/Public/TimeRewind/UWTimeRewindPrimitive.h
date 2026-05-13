// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWTimeRewindPrimitive.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTimeRewindPrimitiveDelegate, AActor*, Primitive, int32, NumAffected);

/**
 * AUWTimeRewindPrimitive — placeable primitive that, on incoming "Trigger" signal,
 * rewinds every actor with a UUWTimeRewindComponent within EffectRadius for
 * RewindDuration seconds.
 *
 * Wiring:
 *   IN  signals: "Trigger" / "Activate" / "Activated"  → triggers a world rewind
 *   IN  signals: "Stop" / "Cancel"                     → stops all in-progress rewinds
 *   OUT signals: "OnRewindStarted" with Value=NumAffected
 *                "OnRewindEnded"   when the global frozen-world ends
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWTimeRewindPrimitive : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWTimeRewindPrimitive();

	// ========== Settings ==========

	/** Sphere radius (cm) in which actors with UWTimeRewindComponent will rewind. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind|Settings", meta = (ClampMin = "1.0"))
	float EffectRadius = 1500.0f;

	/** How long the rewind playback lasts (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind|Settings", meta = (ClampMin = "0.1"))
	float RewindDuration = 3.0f;

	/** Cooldown between successive triggers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind|Settings", meta = (ClampMin = "0.0"))
	float Cooldown = 5.0f;

	/** Begin already armed (vs needing the first signal to enable). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind|Settings")
	bool bStartArmed = true;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW TimeRewind|Events")
	FUWTimeRewindPrimitiveDelegate OnRewindTriggered;

	UPROPERTY(BlueprintAssignable, Category = "UW TimeRewind|Events")
	FUWTimeRewindPrimitiveDelegate OnRewindEnded;

	// ========== API ==========

	/** Manually trigger the rewind effect. Respects cooldown. Returns affected actor count. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	int32 TriggerRewind();

	/** Cancel all in-progress rewinds tracked by the subsystem. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	void CancelRewind();

	UFUNCTION(BlueprintPure, Category = "UW TimeRewind")
	bool IsOnCooldown() const { return CooldownRemaining > 0.0f; }

	// ========== Primitive overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

private:
	UFUNCTION()
	void HandleWorldRewindEnded();

	bool bArmed = false;
	float CooldownRemaining = 0.0f;
};
