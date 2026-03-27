// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Objects/UWFishDatabase.h"
#include "UWFishingComponent.generated.h"

class AUWFishingSpot;

/**
 * State machine for the fishing loop.
 *
 *  Idle → Casting → Waiting → Hooked → Reeling → Caught
 *                                  ↓         ↓
 *                               Failed    Failed
 *
 * Any state can transition to Idle via CancelFishing().
 */
UENUM(BlueprintType)
enum class EUWFishingState : uint8
{
	/** Not fishing */
	Idle,
	/** Cast animation playing (brief, transitions to Waiting automatically) */
	Casting,
	/** Line in water, waiting for a bite */
	Waiting,
	/** Fish on the line — player must react quickly or it escapes */
	Hooked,
	/** Reel minigame active — balance tension vs progress */
	Reeling,
	/** Fish successfully caught */
	Caught,
	/** Fish escaped (line break, missed hook, etc.) */
	Failed
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWFishingStateDelegate, UUWFishingComponent*, Component, EUWFishingState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFishingBiteDelegate, UUWFishingComponent*, Component);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWFishingReelDelegate, UUWFishingComponent*, Component, float, Progress, float, Tension);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWFishingCatchDelegate, UUWFishingComponent*, Component, const FUWFishEntry&, Fish, float, Size);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWFishingEscapeDelegate, UUWFishingComponent*, Component, const FUWFishEntry&, Fish);

/**
 * UWFishingComponent - Manages the cast → wait → reel minigame loop.
 *
 * Attach to the player character. Drives the fishing state machine and provides
 * delegates for UI hookup. The reel minigame uses a tension/progress model:
 *
 *  - ReelIn(): player holds reel → progress increases, tension increases
 *  - ReleaseTension(): player releases → tension decays, but fish fights back (progress decreases)
 *  - If tension >= 1.0 → line breaks (Failed)
 *  - If progress >= 1.0 → fish caught (Caught)
 *  - If progress <= 0.0 during Reeling → fish escapes (Failed)
 *
 * Difficulty scales per-fish: higher Difficulty = stronger fish resistance,
 * faster tension build, more aggressive fight-back.
 *
 * Server-authoritative: all state transitions and RNG happen on the server.
 * Client calls RPC wrappers (StartCasting, ReelIn, ReleaseTension, CancelFishing).
 */
UCLASS(ClassGroup = (UEWorlds), meta = (BlueprintSpawnableComponent, DisplayName = "Fishing"))
class UWOBJECTS_API UUWFishingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWFishingComponent();

	// ========== Configuration ==========

	/** Duration of the cast animation phase (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Config", meta = (ClampMin = "0.1"))
	float CastDuration = 0.5f;

	/** How long the player has to react after a bite before the fish escapes (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Config", meta = (ClampMin = "0.5"))
	float HookReactionWindow = 2.0f;

	/** Rate at which reel progress increases per second while reeling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Config", meta = (ClampMin = "0.01"))
	float BaseReelSpeed = 0.15f;

	/** Rate at which tension builds per second while reeling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Config", meta = (ClampMin = "0.01"))
	float BaseTensionBuildRate = 0.25f;

	/** Rate at which tension decays per second when not reeling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Config", meta = (ClampMin = "0.01"))
	float TensionDecayRate = 0.35f;

	/** Rate at which the fish pulls progress back per second when not reeling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Config", meta = (ClampMin = "0.0"))
	float BaseFishFightBackRate = 0.08f;

	/** Random seed for this component (0 = use time-based seed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Fishing|Config")
	int32 RandomSeed = 0;

	// ========== State (Read-Only) ==========

	/** Current fishing state */
	UPROPERTY(BlueprintReadOnly, Category = "UW Fishing|State")
	EUWFishingState FishingState = EUWFishingState::Idle;

	/** The spot currently being fished at (nullptr if idle) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Fishing|State")
	TObjectPtr<AUWFishingSpot> CurrentSpot;

	/** The fish currently on the line (valid during Hooked/Reeling/Caught) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Fishing|State")
	FUWFishEntry HookedFish;

	/** Reel progress (0-1). Reaching 1.0 catches the fish. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Fishing|State")
	float ReelProgress = 0.0f;

	/** Line tension (0-1). Reaching 1.0 breaks the line. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Fishing|State")
	float ReelTension = 0.0f;

	/** Size of the hooked fish (rolled on bite, in cm) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Fishing|State")
	float CaughtFishSize = 0.0f;

	/** Total fish caught this session */
	UPROPERTY(BlueprintReadOnly, Category = "UW Fishing|State")
	int32 TotalCaught = 0;

	/** Whether the player is actively reeling (holding reel input) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Fishing|State")
	bool bIsReeling = false;

	// ========== Actions ==========

	/**
	 * Begin casting toward a fishing spot.
	 * @param Spot The fishing spot to fish at.
	 * @return true if casting started successfully.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Fishing|Actions")
	bool StartCasting(AUWFishingSpot* Spot);

	/**
	 * Set reel input state. Call with true when player holds reel button,
	 * false when released. Drives the tension/progress simulation in Tick.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Fishing|Actions")
	void SetReeling(bool bReel);

	/**
	 * Attempt to hook the fish during the Hooked state.
	 * Must be called within HookReactionWindow seconds of the bite.
	 * @return true if successfully transitioned to Reeling.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Fishing|Actions")
	bool HookFish();

	/**
	 * Cancel fishing at any point, returning to Idle.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Fishing|Actions")
	void CancelFishing();

	// ========== Queries ==========

	/** Is the component in any active fishing state (not Idle)? */
	UFUNCTION(BlueprintPure, Category = "UW Fishing|State")
	bool IsFishing() const { return FishingState != EUWFishingState::Idle; }

	/** Get the current fishing state */
	UFUNCTION(BlueprintPure, Category = "UW Fishing|State")
	EUWFishingState GetFishingState() const { return FishingState; }

	/** Get effective fish resistance for the currently hooked fish */
	UFUNCTION(BlueprintPure, Category = "UW Fishing|State")
	float GetFishResistance() const;

	// ========== Events ==========

	/** Fired when fishing state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Fishing|Events")
	FUWFishingStateDelegate OnFishingStateChanged;

	/** Fired when a fish bites (prompt the player to hook) */
	UPROPERTY(BlueprintAssignable, Category = "UW Fishing|Events")
	FUWFishingBiteDelegate OnFishBite;

	/** Fired every tick during Reeling state with current progress and tension */
	UPROPERTY(BlueprintAssignable, Category = "UW Fishing|Events")
	FUWFishingReelDelegate OnReelProgressChanged;

	/** Fired when a fish is successfully caught */
	UPROPERTY(BlueprintAssignable, Category = "UW Fishing|Events")
	FUWFishingCatchDelegate OnFishCaught;

	/** Fired when a fish escapes */
	UPROPERTY(BlueprintAssignable, Category = "UW Fishing|Events")
	FUWFishingEscapeDelegate OnFishEscaped;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ========== Blueprint Events ==========

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Fishing|Events", meta = (DisplayName = "On Fishing State Changed"))
	void K2_OnFishingStateChanged(EUWFishingState NewState);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Fishing|Events", meta = (DisplayName = "On Fish Bite"))
	void K2_OnFishBite();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Fishing|Events", meta = (DisplayName = "On Reel Progress Changed"))
	void K2_OnReelProgressChanged(float Progress, float Tension);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Fishing|Events", meta = (DisplayName = "On Fish Caught"))
	void K2_OnFishCaught(const FUWFishEntry& Fish, float Size);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Fishing|Events", meta = (DisplayName = "On Fish Escaped"))
	void K2_OnFishEscaped(const FUWFishEntry& Fish);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Fishing|Events", meta = (DisplayName = "On Cast Started"))
	void K2_OnCastStarted();

private:
	/** Random stream for deterministic fishing outcomes */
	FRandomStream FishingRNG;

	/** Timer tracking for cast phase */
	float CastTimer = 0.0f;

	/** Timer tracking for wait phase (time since cast completed) */
	float WaitTimer = 0.0f;

	/** Guaranteed bite time (random between MinWaitTime and MaxWaitTime) */
	float GuaranteedBiteTime = 0.0f;

	/** Timer for hook reaction window */
	float HookTimer = 0.0f;

	/** Timer tracking time spent in Reeling phase (for grace period) */
	float ReelTimer = 0.0f;

	/** Effective fish resistance (derived from HookedFish.Difficulty) */
	float FishResistance = 0.5f;

	/** Whether the minimum wait time has elapsed */
	bool bMinWaitElapsed = false;

	// ========== State Transitions ==========

	/** Transition to a new state, broadcasting delegates */
	void SetFishingState(EUWFishingState NewState);

	/** Called when cast phase completes → transition to Waiting */
	void OnCastComplete();

	/** Called when a bite occurs → transition to Hooked */
	void OnBite();

	/** Called when reel progress reaches 1.0 → complete the catch */
	void CompleteCatch();

	/** Called when the fish escapes (line break, missed hook, progress depleted) */
	void FishEscaped();

	// ========== Tick Phases ==========

	/** Update logic during the Casting phase */
	void TickCasting(float DeltaTime);

	/** Update logic during the Waiting phase (random bite check) */
	void TickWaiting(float DeltaTime);

	/** Update logic during the Hooked phase (reaction window countdown) */
	void TickHooked(float DeltaTime);

	/** Update logic during the Reeling phase (tension/progress minigame) */
	void TickReeling(float DeltaTime);

	/** Clean up state when transitioning to Idle */
	void CleanupFishingState();
};
