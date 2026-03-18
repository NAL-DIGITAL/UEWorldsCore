// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWSeatableObject.generated.h"

class UStaticMeshComponent;
class USphereComponent;

/**
 * Describes a single seat slot on a seatable object.
 */
USTRUCT(BlueprintType)
struct UWOBJECTS_API FUWSeatSlot
{
	GENERATED_BODY()

	/** Offset from the furniture origin to the seat position */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW SeatableObject|Seat")
	FVector SeatOffset = FVector(0.0f, 0.0f, 45.0f);

	/** Rotation for the seated pawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW SeatableObject|Seat")
	FRotator SeatRotation = FRotator::ZeroRotator;

	/** Whether this seat is currently occupied */
	UPROPERTY(BlueprintReadOnly, Category = "UW SeatableObject|Seat")
	bool bIsOccupied = false;

	/** Weak reference to the current occupant */
	UPROPERTY(BlueprintReadOnly, Category = "UW SeatableObject|Seat")
	TWeakObjectPtr<APawn> Occupant;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSeatableObjectSatDelegate, APawn*, Pawn, int32, SeatIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSeatableObjectStoodUpDelegate, APawn*, Pawn, int32, SeatIndex);

/**
 * UWSeatableObject - Furniture that characters can sit on (chairs, benches, thrones).
 * Supports multiple seats with configurable offsets, optional movement/camera lock,
 * and auto-detection of mesh sockets for seat positions.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWSeatableObject : public AActor
{
	GENERATED_BODY()

public:
	AUWSeatableObject();

	// ========== Components ==========

	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Furniture visual mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> FurnitureMesh;

	/** Interaction detection volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> InteractionVolume;

	// ========== Settings ==========

	/** Array of seat slots — supports multiple seats for benches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SeatableObject|Settings", ReplicatedUsing = OnRep_Seats)
	TArray<FUWSeatSlot> Seats;

	/** Default seat offset if no custom slots are defined */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SeatableObject|Settings")
	FVector DefaultSeatOffset = FVector(0.0f, 0.0f, 45.0f);

	/** If true, scans mesh sockets named Seat_0, Seat_1 etc. on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SeatableObject|Settings")
	bool bAutoDetectSeats = false;

	/** Gameplay tag for the sit animation to play */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SeatableObject|Settings")
	FGameplayTag SitAnimationTag;

	/** Whether to freeze character movement while seated */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SeatableObject|Settings")
	bool bLockMovement = true;

	/** Whether to lock camera while seated */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SeatableObject|Settings")
	bool bLockCamera = false;

	/** Text displayed for the interaction prompt */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SeatableObject|Settings")
	FText InteractionText = FText::FromString(TEXT("Sit"));

	// ========== Functions ==========

	/** Attempt to sit a pawn on a seat. SeatIndex -1 auto-selects first available. */
	UFUNCTION(BlueprintCallable, Category = "UW SeatableObject|Control")
	bool TrySit(APawn* Pawn, int32 SeatIndex = -1);

	/** Stand up a pawn from whichever seat they occupy */
	UFUNCTION(BlueprintCallable, Category = "UW SeatableObject|Control")
	bool StandUp(APawn* Pawn);

	/** Get the index of the first available seat, or -1 if none */
	UFUNCTION(BlueprintPure, Category = "UW SeatableObject|Query")
	int32 GetAvailableSeatIndex() const;

	/** Get the number of currently occupied seats */
	UFUNCTION(BlueprintPure, Category = "UW SeatableObject|Query")
	int32 GetOccupantCount() const;

	/** Is any seat available? */
	UFUNCTION(BlueprintPure, Category = "UW SeatableObject|Query")
	bool IsAnySeatAvailable() const;

	// ========== Events ==========

	/** Fired when a pawn sits down */
	UPROPERTY(BlueprintAssignable, Category = "UW SeatableObject|Events")
	FUWSeatableObjectSatDelegate OnPawnSat;

	/** Fired when a pawn stands up */
	UPROPERTY(BlueprintAssignable, Category = "UW SeatableObject|Events")
	FUWSeatableObjectStoodUpDelegate OnPawnStoodUp;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SeatableObject|Events", meta = (DisplayName = "On Pawn Sat"))
	void K2_OnPawnSat(APawn* Pawn, int32 SeatIndex);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SeatableObject|Events", meta = (DisplayName = "On Pawn Stood Up"))
	void K2_OnPawnStoodUp(APawn* Pawn, int32 SeatIndex);

	UFUNCTION()
	void OnRep_Seats();

private:
	/** Original transforms of seated pawns, keyed by pawn pointer, used for restoring on stand-up */
	TMap<TWeakObjectPtr<APawn>, FTransform> OriginalTransforms;

	/** Scan the furniture mesh for sockets named Seat_0, Seat_1 etc. and populate Seats */
	void AutoDetectSeatSockets();

	/** Ensure at least one default seat slot exists */
	void EnsureDefaultSeat();

	/** Find which seat index a pawn occupies, or -1 if not seated */
	int32 FindSeatIndexForPawn(APawn* Pawn) const;

	/** Disable movement input on a pawn */
	void DisableMovementInput(APawn* Pawn);

	/** Restore movement input on a pawn */
	void RestoreMovementInput(APawn* Pawn);
};
