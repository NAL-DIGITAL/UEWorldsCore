// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "UWZipline.generated.h"

class USplineComponent;
class UBoxComponent;
class UCableComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWZiplineRiderDelegate, AUWZipline*, Zipline, AActor*, Rider);

/**
 * AUWZipline - Spline-based zipline primitive.
 * Characters interact at the start or end point to attach and ride along the line.
 * Supports bidirectional travel and multiple simultaneous riders.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWZipline : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWZipline();

	// ========== Components ==========

	/** Spline defining the zipline path */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USplineComponent> ZiplineSpline;

	/** Interaction volume at the start */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> StartInteractionBox;

	/** Interaction volume at the end */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> EndInteractionBox;

	// ========== Settings ==========

	/** Speed of travel along the zipline (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Zipline|Settings", meta = (ClampMin = "100.0"))
	float Speed = 800.0f;

	/** Whether the zipline can be used in both directions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Zipline|Settings")
	bool bBidirectional = true;

	/** Whether riders auto-detach at the end */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Zipline|Settings")
	bool bAutoDetach = true;

	/** Interaction prompt text */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Zipline|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Use Zipline"));

	// ========== State ==========

	/** All actors currently riding this zipline */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Zipline|State")
	TArray<TObjectPtr<AActor>> Riders;

	/** Get rider count */
	UFUNCTION(BlueprintPure, Category = "UW Zipline|State")
	int32 GetRiderCount() const { return Riders.Num(); }

	// ========== Functions ==========

	/** Attach a rider at the start of the zipline */
	UFUNCTION(BlueprintCallable, Category = "UW Zipline")
	bool AttachRider(AActor* Rider, bool bFromEnd = false);

	/** Detach a rider from the zipline */
	UFUNCTION(BlueprintCallable, Category = "UW Zipline")
	void DetachRider(AActor* Rider);

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Zipline|Events")
	FUWZiplineRiderDelegate OnRiderAttached;

	UPROPERTY(BlueprintAssignable, Category = "UW Zipline|Events")
	FUWZiplineRiderDelegate OnRiderDetached;

	// ========== IUWInteractable ==========
	virtual bool CanInteract_Implementation(AActor* InInstigator) const override;
	virtual bool Interact_Implementation(AActor* InInstigator) override;
	virtual FText GetInteractionText_Implementation() const override;
	virtual int32 GetInteractionPriority_Implementation() const override { return 10; }

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when rider attaches */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Zipline|Events", meta = (DisplayName = "On Rider Attached"))
	void K2_OnRiderAttached(AActor* Rider);

	/** Blueprint event when rider detaches */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Zipline|Events", meta = (DisplayName = "On Rider Detached"))
	void K2_OnRiderDetached(AActor* Rider);

private:
	/** Per-rider tracking data */
	struct FRiderState
	{
		TWeakObjectPtr<AActor> Actor;
		float CurrentDistance = 0.0f;
		bool bForward = true; // true = start→end, false = end→start
	};

	/** Active rider states (server only) */
	TArray<FRiderState> RiderStates;

	/** Move all riders along the spline */
	void UpdateRiders(float DeltaTime);

	/** Determine if the rider is closer to the start or end */
	bool IsCloserToStart(AActor* Rider) const;

	/** Send a usage signal */
	void BroadcastZiplineUsed(AActor* Rider);
};
