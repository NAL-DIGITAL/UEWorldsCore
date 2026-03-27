// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Creator/UWLevelLink.h"
#include "UWTransitionZone.generated.h"

class USphereComponent;
class ULevelStreamingDynamic;

UENUM(BlueprintType)
enum class EUWTransitionState : uint8
{
	Idle,
	Preloading,
	Ready,
	Streaming,
	Unloading
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTransitionStateChanged,
	EUWTransitionState, OldState, EUWTransitionState, NewState);

/**
 * Overlap volume that seamlessly streams a linked level when a player approaches.
 *
 * Two radii:
 * - Outer (PreloadDistance): begins async PAK download + mount
 * - Inner (StreamDistance): streams the level into the world
 *
 * Sends "LevelLoaded"/"LevelUnloaded" signals to connected primitives
 * (e.g., a door blocking the passage opens when the level is ready).
 */
UCLASS(Blueprintable, meta = (DisplayName = "Transition Zone"))
class UWOBJECTS_API AUWTransitionZone : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWTransitionZone();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** The level link configuration */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Transition")
	FUWLevelLink LevelLink;

	/** Current transition state */
	UPROPERTY(BlueprintReadOnly, Category = "Transition")
	EUWTransitionState TransitionState = EUWTransitionState::Idle;

	/** Loading progress (0.0 - 1.0) */
	UPROPERTY(BlueprintReadOnly, Category = "Transition")
	float LoadProgress = 0.0f;

	/** Fired when transition state changes */
	UPROPERTY(BlueprintAssignable)
	FOnTransitionStateChanged OnTransitionStateChanged;

	/** Get the closest player distance to this zone */
	UFUNCTION(BlueprintCallable, Category = "Transition")
	float GetClosestPlayerDistance() const;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void SetTransitionState(EUWTransitionState NewState);
	void UpdateTransition(float DeltaTime);
	void BeginPreload();
	void BeginStreaming();
	void BeginUnloading();
	void UnloadTarget();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> PreloadSphere;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USphereComponent> StreamSphere;

	FTimerHandle UnloadTimerHandle;
	bool bTargetMounted = false;
	bool bTargetStreamed = false;

	/** Optional level name for local UE level streaming (derived from TargetWorldId) */
	UPROPERTY()
	FString ResolvedLevelName;

	/** Streaming level instance (when using UE level streaming) */
	UPROPERTY()
	TObjectPtr<ULevelStreamingDynamic> StreamingLevel;

	/** Callback bound to streaming level OnLoaded */
	UFUNCTION()
	void OnLevelLoaded();

	/** Try to resolve TargetWorldId to a local UE level name. Returns true if resolved. */
	bool TryResolveLevelName();
};
