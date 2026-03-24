// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "UWCodeLock.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCodeLockUnlockedDelegate, AUWCodeLock*, CodeLock);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCodeLockFailedDelegate, AUWCodeLock*, CodeLock, int32, AttemptsRemaining);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCodeLockLockedOutDelegate, AUWCodeLock*, CodeLock);

/**
 * UWCodeLock - Digit code entry lock (safe/door lock).
 * Players enter digits one at a time. When the code length is reached,
 * it auto-checks against the stored Code. Locks out after MaxAttempts failures.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWCodeLock : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWCodeLock();

	// ========== Components ==========

	/** Visual mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> LockMesh;

	/** Interaction volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionBox;

	// ========== Settings ==========

	/** The correct code (digits as string, e.g. "1234") */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW CodeLock|Settings")
	FString Code = TEXT("1234");

	/** Maximum failed attempts before lockout */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW CodeLock|Settings", meta = (ClampMin = "1"))
	int32 MaxAttempts = 5;

	/** Lockout duration in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW CodeLock|Settings", meta = (ClampMin = "0.0"))
	float LockoutTime = 30.0f;

	/** If true, lock re-engages after successful unlock */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW CodeLock|Settings")
	bool bResetOnSuccess = false;

	/** Interaction prompt */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW CodeLock|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Enter Code"));

	// ========== State ==========

	/** Currently entered digits */
	UPROPERTY(BlueprintReadOnly, Category = "UW CodeLock|State", ReplicatedUsing = OnRep_EnteredCode)
	FString EnteredCode;

	/** Number of failed attempts */
	UPROPERTY(BlueprintReadOnly, Category = "UW CodeLock|State", Replicated)
	int32 FailedAttempts = 0;

	/** Whether the lock is in lockout mode */
	UPROPERTY(BlueprintReadOnly, Category = "UW CodeLock|State", ReplicatedUsing = OnRep_LockedOut)
	bool bLockedOut = false;

	/** Whether the lock has been successfully unlocked */
	UPROPERTY(BlueprintReadOnly, Category = "UW CodeLock|State", ReplicatedUsing = OnRep_Unlocked)
	bool bUnlocked = false;

	/** Is the lock unlocked? */
	UFUNCTION(BlueprintPure, Category = "UW CodeLock|State")
	bool IsUnlocked() const { return bUnlocked; }

	/** Is the lock in lockout? */
	UFUNCTION(BlueprintPure, Category = "UW CodeLock|State")
	bool IsLockedOut() const { return bLockedOut; }

	/** Get remaining attempts */
	UFUNCTION(BlueprintPure, Category = "UW CodeLock|State")
	int32 GetRemainingAttempts() const { return FMath::Max(0, MaxAttempts - FailedAttempts); }

	// ========== Events ==========

	/** Called when code is correctly entered */
	UPROPERTY(BlueprintAssignable, Category = "UW CodeLock|Events")
	FUWCodeLockUnlockedDelegate OnCodeUnlocked;

	/** Called when an incorrect code is entered */
	UPROPERTY(BlueprintAssignable, Category = "UW CodeLock|Events")
	FUWCodeLockFailedDelegate OnCodeFailed;

	/** Called when lockout begins */
	UPROPERTY(BlueprintAssignable, Category = "UW CodeLock|Events")
	FUWCodeLockLockedOutDelegate OnLockout;

	// ========== Control ==========

	/** Enter a single digit (0-9) */
	UFUNCTION(BlueprintCallable, Category = "UW CodeLock|Control")
	void EnterDigit(int32 Digit);

	/** Clear the currently entered code */
	UFUNCTION(BlueprintCallable, Category = "UW CodeLock|Control")
	void ClearEntry();

	/** Force unlock (bypasses code check) */
	UFUNCTION(BlueprintCallable, Category = "UW CodeLock|Control")
	void ForceUnlock();

	/** Force lock (re-engage) */
	UFUNCTION(BlueprintCallable, Category = "UW CodeLock|Control")
	void ForceLock();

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

	UFUNCTION(BlueprintImplementableEvent, Category = "UW CodeLock|Events", meta = (DisplayName = "On Digit Entered"))
	void K2_OnDigitEntered(int32 Digit, const FString& CurrentEntry);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW CodeLock|Events", meta = (DisplayName = "On Code Unlocked"))
	void K2_OnCodeUnlocked();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW CodeLock|Events", meta = (DisplayName = "On Code Failed"))
	void K2_OnCodeFailed(int32 AttemptsRemaining);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW CodeLock|Events", meta = (DisplayName = "On Lockout Started"))
	void K2_OnLockoutStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW CodeLock|Events", meta = (DisplayName = "On Lockout Ended"))
	void K2_OnLockoutEnded();

	UFUNCTION()
	void OnRep_EnteredCode();

	UFUNCTION()
	void OnRep_LockedOut();

	UFUNCTION()
	void OnRep_Unlocked();

private:
	/** Timer for lockout expiry */
	FTimerHandle LockoutTimerHandle;

	/** Current digit index for interaction-based entry */
	int32 CurrentDigitCycle = 0;

	/** Check the entered code against the solution */
	void CheckCode();

	/** End lockout state */
	void EndLockout();
};
