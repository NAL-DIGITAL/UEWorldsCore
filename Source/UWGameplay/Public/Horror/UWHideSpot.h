// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWHideSpot.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class USceneComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPawnHiddenDelegate, APawn*, HiddenPawn);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPawnRevealedDelegate, APawn*, RevealedPawn);

/**
 * Hiding location (closet, under table) that conceals a player from AI.
 * Manages occupancy, disables pawn collision while hidden, and optionally
 * restores sanity via UUWSanityComponent.
 */
UCLASS()
class UWGAMEPLAY_API AUWHideSpot : public AActor
{
	GENERATED_BODY()

public:
	AUWHideSpot();

	// ========== Components ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|HideSpot")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|HideSpot")
	TObjectPtr<UStaticMeshComponent> HideMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|HideSpot")
	TObjectPtr<UBoxComponent> InteractionVolume;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|HideSpot")
	TObjectPtr<USceneComponent> HiddenPosition;

	// ========== Properties ==========

	/** Whether this hide spot is currently occupied (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_bIsOccupied, BlueprintReadOnly, Category = "UW|HideSpot")
	bool bIsOccupied = false;

	/** Maximum number of pawns that can hide here simultaneously */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|HideSpot", meta = (ClampMin = "1"))
	int32 MaxOccupants = 1;

	/** Time in seconds to enter or exit the hide spot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|HideSpot", meta = (ClampMin = "0.0"))
	float EntryTime = 0.5f;

	/** If true, AI perception ignores pawns hidden here */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|HideSpot")
	bool bBlocksAIPerception = true;

	/** If true, slowly restores sanity while hiding */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|HideSpot")
	bool bRestoresSanity = true;

	/** Bonus sanity recovery rate while hiding */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|HideSpot", meta = (ClampMin = "0.0", EditCondition = "bRestoresSanity"))
	float SanityRecoveryBonus = 2.0f;

	/** Tag used by AI to identify hide spots */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|HideSpot")
	FGameplayTag HideTag;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWPawnHiddenDelegate OnPawnHidden;

	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWPawnRevealedDelegate OnPawnRevealed;

	// ========== Functions ==========

	/** Attempt to hide the given pawn. Returns true if successful. */
	UFUNCTION(BlueprintCallable, Category = "UW|HideSpot")
	bool TryHide(APawn* Pawn);

	/** Exit the hide spot for the given pawn. Returns true if the pawn was hidden here. */
	UFUNCTION(BlueprintCallable, Category = "UW|HideSpot")
	bool ExitHideSpot(APawn* Pawn);

	/** Is this hide spot currently occupied (at capacity)? */
	UFUNCTION(BlueprintPure, Category = "UW|HideSpot")
	bool IsOccupied() const;

	/** Get the current number of occupants */
	UFUNCTION(BlueprintPure, Category = "UW|HideSpot")
	int32 GetOccupantCount() const;

	/** Can the given pawn hide here? */
	UFUNCTION(BlueprintPure, Category = "UW|HideSpot")
	bool CanHide(APawn* Pawn) const;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Current number of occupants */
	int32 OccupantCount = 0;

	/** Active occupants (weak pointers for GC safety) */
	TArray<TWeakObjectPtr<APawn>> Occupants;

	/** Timer handles for entry animations per pawn */
	TMap<TWeakObjectPtr<APawn>, FTimerHandle> EntryTimers;

	/** Stored collision state per pawn for restoration on exit */
	TMap<TWeakObjectPtr<APawn>, ECollisionEnabled::Type> StoredCollisionState;

	/** Stored original locations per pawn */
	TMap<TWeakObjectPtr<APawn>, FVector> StoredLocations;

	/** Apply hide effects to pawn (disable collision, move to hidden position, set hidden) */
	void ApplyHideEffects(APawn* Pawn);

	/** Remove hide effects from pawn (restore collision, visibility) */
	void RemoveHideEffects(APawn* Pawn);

	/** Update the bIsOccupied flag based on current state */
	void UpdateOccupiedState();

	UFUNCTION()
	void OnRep_bIsOccupied();
};
