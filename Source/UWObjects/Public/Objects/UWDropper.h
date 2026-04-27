// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "OfflineProgression/UWOfflineTickable.h"
#include "UWDropper.generated.h"

class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWDropperDropDelegate, AUWDropper*, Dropper, AActor*, SpawnedDrop);

/**
 * UWDropper - Tycoon-genre primitive that periodically drops actors (usually pickups)
 * onto a conveyor belt or into a collector zone. Implements offline progression so
 * accumulated drops are awarded when the player returns.
 *
 * Wiring:
 *   IN  : any signal -> toggle Active
 *   OUT : "OnDrop" emitted on every successful drop (Value = DropValue, RelatedActor = drop)
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWDropper : public AUWPrimitive, public IUWOfflineTickable
{
	GENERATED_BODY()

public:
	AUWDropper();

	// ========== Components ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> DropperRoot;

	/** Where drops are spawned (offset above the dropper). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SpawnPoint;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> DropperMesh;

	// ========== Settings ==========

	/** Class to drop. Usually AUWPickup. Async loaded on demand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dropper|Settings")
	TSoftClassPtr<AActor> DropClassPath;

	/** Seconds between drops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dropper|Settings", meta = (ClampMin = "0.05"))
	float DropInterval = 1.0f;

	/** Currency / point value awarded per drop. Routed via the drop's MetricValue / signal payload. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dropper|Settings", meta = (ClampMin = "0.0"))
	float DropValue = 1.0f;

	/** If true, starts dropping on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dropper|Settings")
	bool bAutoStart = true;

	/** Hard cap on drops produced per fast-forward / catch-up burst to prevent flooding. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dropper|Settings", meta = (ClampMin = "1"))
	int32 MaxBufferedDrops = 50;

	/** Initial linear velocity applied to physics-simulating drops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dropper|Settings")
	FVector InitialDropVelocity = FVector::ZeroVector;

	/** Vertical offset from root where drops appear. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dropper|Settings", meta = (ClampMin = "0.0"))
	float SpawnHeightOffset = 50.0f;

	/** Max offline seconds this dropper accumulates (default 7 days). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dropper|Offline", meta = (ClampMin = "0.0"))
	float MaxOfflineSeconds = 86400.f * 7.f;

	// ========== Replicated State ==========

	UPROPERTY(ReplicatedUsing = OnRep_IsActive, BlueprintReadOnly, Category = "UW Dropper|State")
	bool bIsActive = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Dropper|Telemetry")
	int32 DropCount = 0;

	// ========== Control ==========

	/** Server only. Begin periodic dropping. */
	UFUNCTION(BlueprintCallable, Category = "UW Dropper|Control")
	void StartDropping();

	/** Server only. Halt periodic dropping. */
	UFUNCTION(BlueprintCallable, Category = "UW Dropper|Control")
	void StopDropping();

	UFUNCTION(BlueprintPure, Category = "UW Dropper|State")
	bool IsDropperActive() const { return bIsActive; }

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Dropper|Events")
	FUWDropperDropDelegate OnDropSpawned;

	// ========== AUWPrimitive overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;

	// ========== IUWOfflineTickable ==========
	virtual void FastForward_Implementation(float ElapsedSeconds) override;
	virtual float GetMaxOfflineSeconds_Implementation() const override { return MaxOfflineSeconds; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_IsActive();

	/** Spawn one drop now. Server only. */
	void SpawnDrop();

	/** Resolve DropClassPath synchronously if already loaded; otherwise async-load and retry next tick. */
	UClass* ResolveDropClass();

private:
	FTimerHandle DropTimerHandle;

	/** Pending async-load handle for DropClassPath. */
	TSharedPtr<struct FStreamableHandle> ClassLoadHandle;
};
