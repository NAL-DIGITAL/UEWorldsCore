// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWWardVolume.generated.h"

class USphereComponent;

/**
 * AUWWardVolume — Static vision-providing primitive placed by a player.
 *
 * On placement, schedules its own destruction after LifetimeSeconds and
 * registers itself with UWMOBASubsystem::ActiveWards.  Per-team visibility
 * queries union all active wards' GetVisibleActors() with each hero's natural
 * vision radius.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWWardVolume : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWWardVolume();

	// ========== Components ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> VisionSphere;

	// ========== Configuration ==========

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Ward", meta = (ClampMin = "100.0"))
	float VisionRadius = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MOBA|Ward", meta = (ClampMin = "1.0"))
	float LifetimeSeconds = 90.f;

	/** Replicated InitialOnly — ward team is fixed at placement. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW MOBA|Ward")
	int32 PlacingTeamID = 0;

	/** Server timestamp (seconds since match start) at which this ward auto-destroys.
	 *  Replicated so clients can drive expiry-clock UI without a per-tick query. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW MOBA|Ward")
	float bExpiresAtTime = 0.f;

	// ========== Lifecycle ==========

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server-side query.  Returns all Pawn / tower / minion actors within VisionRadius. */
	UFUNCTION(BlueprintCallable, Category = "UW MOBA|Ward")
	TArray<AActor*> GetVisibleActors() const;

protected:
	/** Server timer handle that destroys the ward after LifetimeSeconds. */
	FTimerHandle ExpiryTimer;
};
