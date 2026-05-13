// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FogOfWar/UWFogOfWarTypes.h"
#include "UWFogRevealerComponent.generated.h"

class UUWFogOfWarSubsystem;

/**
 * UWFogRevealerComponent — attaches to any actor (unit, building, scout pulse)
 * and registers a FUWFogRevealer with the world's UWFogOfWarSubsystem.
 *
 * Lifecycle:
 *  - BeginPlay → register with current params.
 *  - EndPlay   → unregister.
 *
 * Runtime parameter changes (radius, team) re-register if AutoRefreshOnChange
 * is on, otherwise call Refresh() manually.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWFogRevealerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWFogRevealerComponent();

	// ========== Configuration ==========

	/** Sight radius (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW FogOfWar|Revealer", meta = (ClampMin = "0.0"))
	float RevealRadius = 1500.0f;

	/** Team to reveal for. -1 = use owner's team from any IGenericTeamAgentInterface
	 *  (else fall back to 0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW FogOfWar|Revealer")
	int32 TeamIDOverride = -1;

	/** If true, cells revealed by this revealer remain Explored permanently. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW FogOfWar|Revealer")
	bool bRevealsForever = false;

	/** If true, also leaves Explored trail; if false, cells go straight back to prior state on leave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW FogOfWar|Revealer")
	bool bRevealsTerrain = true;

	/** Start revealing on BeginPlay (sets bAutoActivate from UActorComponent in constructor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW FogOfWar|Revealer")
	bool bAutoStartRevealing = true;

	// ========== Runtime API ==========

	/** Register with the subsystem (or refresh if already registered). */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Revealer")
	void RegisterRevealer();

	/** Unregister from the subsystem. */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Revealer")
	void UnregisterRevealer();

	/** Re-register with current parameters. Use after changing radius/team at runtime. */
	UFUNCTION(BlueprintCallable, Category = "UW FogOfWar|Revealer")
	void Refresh();

	/** Returns true if this revealer is currently registered. */
	UFUNCTION(BlueprintPure, Category = "UW FogOfWar|Revealer")
	bool IsRevealerActive() const { return RegisteredHandle != 0; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Resolve which team this component belongs to. */
	int32 ResolveTeamID() const;

	UPROPERTY()
	TWeakObjectPtr<UUWFogOfWarSubsystem> CachedSubsystem;

	/** Handle from RegisterRevealer; 0 = not registered. */
	int32 RegisteredHandle = 0;
};
