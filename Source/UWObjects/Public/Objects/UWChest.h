// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "UWChest.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UUWLootTable;
struct FUWItemStack;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWChestDelegate, AUWChest*, Chest, AActor*, Opener);

/**
 * UWChest - Openable loot container primitive.
 * Generates loot from a LootTable on interaction. Supports key requirements,
 * auto-close, and loot respawning.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWChest : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWChest();

	// ========== Components ==========

	/** Visual mesh for the chest */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ChestMesh;

	/** Interaction range volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionBox;

	// ========== Settings ==========

	/** Loot table to generate items from */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Chest|Settings")
	TObjectPtr<UUWLootTable> LootTable;

	/** If true, the chest closes automatically after a delay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Chest|Settings")
	bool bAutoClose = false;

	/** Delay before auto-close (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Chest|Settings", meta = (EditCondition = "bAutoClose", ClampMin = "0.0"))
	float AutoCloseDelay = 3.0f;

	/** If true, requires a key to open */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Chest|Settings")
	bool bRequiresKey = false;

	/** Key ID required to open (checked against player inventory) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Chest|Settings", meta = (EditCondition = "bRequiresKey"))
	FName RequiredKeyID;

	/** If true, loot respawns after being collected and chest is closed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Chest|Settings")
	bool bRespawnsLoot = false;

	/** Delay before loot respawns (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Chest|Settings", meta = (EditCondition = "bRespawnsLoot", ClampMin = "0.0"))
	float RespawnDelay = 30.0f;

	/** Interaction prompt text */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Chest|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Open Chest"));

	// ========== State ==========

	/** Is the chest currently open? */
	UPROPERTY(BlueprintReadOnly, Category = "UW Chest|State", ReplicatedUsing = OnRep_IsOpen)
	bool bIsOpen = false;

	/** Has the loot been collected? */
	UPROPERTY(BlueprintReadOnly, Category = "UW Chest|State", Replicated)
	bool bLootCollected = false;

	/** Is the chest open? */
	UFUNCTION(BlueprintPure, Category = "UW Chest|State")
	bool IsOpen() const { return bIsOpen; }

	// ========== Events ==========

	/** Called when the chest is opened */
	UPROPERTY(BlueprintAssignable, Category = "UW Chest|Events")
	FUWChestDelegate OnChestOpened;

	/** Called when the chest is closed */
	UPROPERTY(BlueprintAssignable, Category = "UW Chest|Events")
	FUWChestDelegate OnChestClosed;

	// ========== Control ==========

	/** Open the chest */
	UFUNCTION(BlueprintCallable, Category = "UW Chest|Control")
	bool Open(AActor* Opener);

	/** Close the chest */
	UFUNCTION(BlueprintCallable, Category = "UW Chest|Control")
	void Close();

	/** Generate and return loot from the loot table */
	UFUNCTION(BlueprintCallable, Category = "UW Chest|Control")
	TArray<FUWItemStack> GenerateLoot();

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

	/** Blueprint event when chest opens */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Chest|Events", meta = (DisplayName = "On Chest Opened"))
	void K2_OnChestOpened(AActor* Opener);

	/** Blueprint event when chest closes */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Chest|Events", meta = (DisplayName = "On Chest Closed"))
	void K2_OnChestClosed();

	/** Blueprint event for loot generation (visual/audio) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Chest|Events", meta = (DisplayName = "On Loot Generated"))
	void K2_OnLootGenerated();

	UFUNCTION()
	void OnRep_IsOpen();

private:
	/** Timer handle for auto-close */
	FTimerHandle AutoCloseTimerHandle;

	/** Timer handle for loot respawn */
	FTimerHandle LootRespawnTimerHandle;

	/** Handle auto-close timer */
	void HandleAutoClose();

	/** Handle loot respawn timer */
	void HandleLootRespawn();
};
