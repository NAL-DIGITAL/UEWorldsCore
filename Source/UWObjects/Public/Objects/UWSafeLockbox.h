// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "UWSafeLockbox.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UUWLootTable;
struct FUWItemStack;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSafeLockboxUnlockedDelegate, AUWSafeLockbox*, Lockbox, AActor*, Unlocker);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSafeLockboxFailedDelegate, AUWSafeLockbox*, Lockbox, int32, AttemptsRemaining);

/**
 * UWSafeLockbox - Code-locked container primitive.
 * Players must enter the correct combination code to unlock.
 * Supports lockout after max failed attempts and loot generation.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWSafeLockbox : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWSafeLockbox();

	// ========== Components ==========

	/** Visual mesh for the lockbox */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> LockboxMesh;

	/** Interaction range volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionBox;

	// ========== Settings ==========

	/** The combination code required to unlock */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SafeLockbox|Settings")
	FString CombinationCode = TEXT("1234");

	/** Maximum number of failed attempts before lockout */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SafeLockbox|Settings", meta = (ClampMin = "1"))
	int32 MaxAttempts = 3;

	/** Duration of lockout in seconds (0 = permanent until reset) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SafeLockbox|Settings", meta = (ClampMin = "0.0"))
	float LockoutDuration = 30.0f;

	/** Loot table to generate items from when unlocked */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SafeLockbox|Settings")
	TObjectPtr<UUWLootTable> LootTable;

	/** Interaction prompt text */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SafeLockbox|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Enter Code"));

	// ========== State ==========

	/** Number of failed attempts so far */
	UPROPERTY(BlueprintReadOnly, Category = "UW SafeLockbox|State", ReplicatedUsing = OnRep_CurrentAttempts)
	int32 CurrentAttempts = 0;

	/** Is the lockbox currently locked? */
	UPROPERTY(BlueprintReadOnly, Category = "UW SafeLockbox|State", ReplicatedUsing = OnRep_IsLocked)
	bool bIsLocked = true;

	/** Is the lockbox in lockout state? */
	UPROPERTY(BlueprintReadOnly, Category = "UW SafeLockbox|State", Replicated)
	bool bIsLockedOut = false;

	/** Is the lockbox locked? */
	UFUNCTION(BlueprintPure, Category = "UW SafeLockbox|State")
	bool IsLocked() const { return bIsLocked; }

	/** Is the lockbox in lockout? */
	UFUNCTION(BlueprintPure, Category = "UW SafeLockbox|State")
	bool IsLockedOut() const { return bIsLockedOut; }

	/** Get remaining attempts */
	UFUNCTION(BlueprintPure, Category = "UW SafeLockbox|State")
	int32 GetRemainingAttempts() const { return FMath::Max(0, MaxAttempts - CurrentAttempts); }

	// ========== Events ==========

	/** Called when successfully unlocked */
	UPROPERTY(BlueprintAssignable, Category = "UW SafeLockbox|Events")
	FUWSafeLockboxUnlockedDelegate OnUnlocked;

	/** Called when a code attempt fails */
	UPROPERTY(BlueprintAssignable, Category = "UW SafeLockbox|Events")
	FUWSafeLockboxFailedDelegate OnAttemptFailed;

	// ========== Control ==========

	/** Attempt to unlock with a code */
	UFUNCTION(BlueprintCallable, Category = "UW SafeLockbox|Control")
	bool TryUnlock(const FString& Code, AActor* Unlocker);

	/** Generate and return loot from the loot table */
	UFUNCTION(BlueprintCallable, Category = "UW SafeLockbox|Control")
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

	/** Blueprint event when unlocked */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW SafeLockbox|Events", meta = (DisplayName = "On Unlocked"))
	void K2_OnUnlocked(AActor* Unlocker);

	/** Blueprint event when attempt fails */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW SafeLockbox|Events", meta = (DisplayName = "On Attempt Failed"))
	void K2_OnAttemptFailed(int32 AttemptsRemaining);

	/** Blueprint event when lockout begins */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW SafeLockbox|Events", meta = (DisplayName = "On Lockout Started"))
	void K2_OnLockoutStarted();

	UFUNCTION()
	void OnRep_CurrentAttempts();

	UFUNCTION()
	void OnRep_IsLocked();

private:
	/** Timer handle for lockout */
	FTimerHandle LockoutTimerHandle;

	/** Handle lockout expiry */
	void HandleLockoutExpired();
};
