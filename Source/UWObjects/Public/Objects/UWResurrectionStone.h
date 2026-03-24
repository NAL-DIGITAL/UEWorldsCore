// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "UWResurrectionStone.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWResurrectionStoneActivatedDelegate, AUWResurrectionStone*, Stone, AActor*, ActivatingActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPlayerResurrectedDelegate, AUWResurrectionStone*, Stone, AActor*, ResurrectedActor);

/**
 * UWResurrectionStone - Respawn checkpoint with lore support.
 * Must be activated by interaction before it can serve as a respawn point.
 * On death, the player respawns at their last activated stone.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWResurrectionStone : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWResurrectionStone();

	// ========== Components ==========

	/** Visual mesh for the stone */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> StoneMesh;

	/** Interaction volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionBox;

	// ========== Settings ==========

	/** If true, stone must be activated by interacting before it becomes a spawn point */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ResurrectionStone|Settings")
	bool bRequiresActivation = true;

	/** Currency cost to activate (0 = free). Uses the economy system's default currency. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ResurrectionStone|Settings", meta = (ClampMin = "0"))
	int32 ActivationCost = 0;

	/** Health percentage to restore on respawn (0.0 - 1.0) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ResurrectionStone|Settings", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float RespawnHealthPercent = 0.5f;

	/** If true, grants brief invulnerability after respawn */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ResurrectionStone|Settings")
	bool bGrantInvulnerability = true;

	/** Duration of invulnerability after respawn */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ResurrectionStone|Settings", meta = (EditCondition = "bGrantInvulnerability", ClampMin = "0.0"))
	float InvulnerabilityDuration = 3.0f;

	/** Interaction prompt */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ResurrectionStone|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Activate Stone"));

	// ========== State ==========

	/** Whether this stone has been activated */
	UPROPERTY(BlueprintReadOnly, Category = "UW ResurrectionStone|State", ReplicatedUsing = OnRep_IsActivated)
	bool bIsActivated = false;

	/** ID of the player who activated this stone */
	UPROPERTY(BlueprintReadOnly, Category = "UW ResurrectionStone|State", Replicated)
	int32 ActivatedByPlayerID = -1;

	/** Is the stone activated? */
	UFUNCTION(BlueprintPure, Category = "UW ResurrectionStone|State")
	bool IsActivated() const { return bIsActivated; }

	/** Get the spawn point location (slightly above the stone) */
	UFUNCTION(BlueprintPure, Category = "UW ResurrectionStone|State")
	FVector GetSpawnLocation() const;

	/** Get the spawn rotation */
	UFUNCTION(BlueprintPure, Category = "UW ResurrectionStone|State")
	FRotator GetSpawnRotation() const;

	// ========== Events ==========

	/** Called when the stone is activated */
	UPROPERTY(BlueprintAssignable, Category = "UW ResurrectionStone|Events")
	FUWResurrectionStoneActivatedDelegate OnStoneActivated;

	/** Called when a player is resurrected here */
	UPROPERTY(BlueprintAssignable, Category = "UW ResurrectionStone|Events")
	FUWPlayerResurrectedDelegate OnPlayerResurrected;

	// ========== Control ==========

	/** Attempt to resurrect an actor at this stone */
	UFUNCTION(BlueprintCallable, Category = "UW ResurrectionStone|Control")
	bool ResurrectPlayer(AActor* PlayerActor);

	/** Force activate the stone (bypasses cost/interaction) */
	UFUNCTION(BlueprintCallable, Category = "UW ResurrectionStone|Control")
	void ForceActivate(int32 PlayerID = -1);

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
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW ResurrectionStone|Events", meta = (DisplayName = "On Stone Activated"))
	void K2_OnStoneActivated(AActor* ActivatingActor);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW ResurrectionStone|Events", meta = (DisplayName = "On Player Resurrected"))
	void K2_OnPlayerResurrected(AActor* ResurrectedActor);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW ResurrectionStone|Events", meta = (DisplayName = "On Activation Visual"))
	void K2_OnActivationVisual();

	UFUNCTION()
	void OnRep_IsActivated();

private:
	/** Timer for removing invulnerability */
	FTimerHandle InvulnerabilityTimerHandle;

	/** Activate the stone for a specific player */
	bool ActivateStone(AActor* InstigatorActor);

	/** Get player ID from actor */
	int32 GetPlayerIDFromActor(AActor* Actor) const;

	/** Remove invulnerability tag from actor */
	void RemoveInvulnerability(TWeakObjectPtr<AActor> WeakActor);
};
