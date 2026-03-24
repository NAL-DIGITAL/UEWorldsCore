// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "UWHidingSpot.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWHidingSpotDelegate, AUWHidingSpot*, HidingSpot, AActor*, Occupant);

/**
 * AUWHidingSpot - A location where characters can hide from AI and/or players.
 * When a character interacts, they enter a hidden state and receive the UW.State.Hidden tag.
 * Supports multiple occupants and configurable visibility.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWHidingSpot : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWHidingSpot();

	// ========== Components ==========

	/** Visual mesh (barrel, closet, hay pile, etc.) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SpotMesh;

	/** Interaction and containment volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionBox;

	// ========== Settings ==========

	/** Maximum number of actors that can hide simultaneously */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW HidingSpot|Settings", meta = (ClampMin = "1"))
	int32 MaxOccupants = 1;

	/** If true, hidden actors are invisible to AI perception */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW HidingSpot|Settings")
	bool bHidesFromAI = true;

	/** If true, hidden actors are invisible to other players */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW HidingSpot|Settings")
	bool bHidesFromPlayers = false;

	/** Delay before the character can exit once hidden (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW HidingSpot|Settings", meta = (ClampMin = "0.0"))
	float ExitDelay = 0.5f;

	/** Interaction prompt text */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW HidingSpot|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Hide"));

	// ========== State ==========

	/** Currently hidden occupants */
	UPROPERTY(ReplicatedUsing = OnRep_Occupants, BlueprintReadOnly, Category = "UW HidingSpot|State")
	TArray<TObjectPtr<AActor>> Occupants;

	/** Is the hiding spot full? */
	UFUNCTION(BlueprintPure, Category = "UW HidingSpot|State")
	bool IsFull() const { return Occupants.Num() >= MaxOccupants; }

	/** Is the given actor currently hiding here? */
	UFUNCTION(BlueprintPure, Category = "UW HidingSpot|State")
	bool IsHiding(AActor* Actor) const;

	// ========== Functions ==========

	/** Enter the hiding spot */
	UFUNCTION(BlueprintCallable, Category = "UW HidingSpot")
	bool EnterHidingSpot(AActor* Actor);

	/** Exit the hiding spot */
	UFUNCTION(BlueprintCallable, Category = "UW HidingSpot")
	bool ExitHidingSpot(AActor* Actor);

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW HidingSpot|Events")
	FUWHidingSpotDelegate OnOccupantEntered;

	UPROPERTY(BlueprintAssignable, Category = "UW HidingSpot|Events")
	FUWHidingSpotDelegate OnOccupantExited;

	// ========== IUWInteractable ==========
	virtual bool CanInteract_Implementation(AActor* InInstigator) const override;
	virtual bool Interact_Implementation(AActor* InInstigator) override;
	virtual FText GetInteractionText_Implementation() const override;
	virtual int32 GetInteractionPriority_Implementation() const override { return 15; }

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW HidingSpot|Events", meta = (DisplayName = "On Occupant Entered"))
	void K2_OnOccupantEntered(AActor* Occupant);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW HidingSpot|Events", meta = (DisplayName = "On Occupant Exited"))
	void K2_OnOccupantExited(AActor* Occupant);

	UFUNCTION()
	void OnRep_Occupants();

private:
	/** Map of occupant enter times (for exit delay tracking) */
	TMap<TWeakObjectPtr<AActor>, float> OccupantEnterTimes;

	/** Apply hidden state to the actor (tag, visibility, AI perception) */
	void ApplyHiddenState(AActor* Actor);

	/** Remove hidden state from the actor */
	void RemoveHiddenState(AActor* Actor);

	/** Check if enough time has passed for the actor to exit */
	bool CanExit(AActor* Actor) const;
};
