// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "GameplayTagContainer.h"
#include "UWSpikeTrap.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSpikeTrapDelegate, AUWSpikeTrap*, Trap, bool, bExtended);

/**
 * UWSpikeTrap - Periodic spike damage trap primitive.
 * Extends spikes that damage overlapping actors, then retracts.
 * Can be triggered by signal or auto-activate on a timer.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWSpikeTrap : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWSpikeTrap();

	// ========== Components ==========

	/** Visual mesh for the trap base */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> TrapMesh;

	/** Damage zone (spikes area) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> DamageZone;

	// ========== Settings ==========

	/** Damage dealt per spike extension */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpikeTrap|Settings", meta = (ClampMin = "0.0"))
	float Damage = 25.0f;

	/** Delay before spikes extend after activation (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpikeTrap|Settings", meta = (ClampMin = "0.0"))
	float ActivationDelay = 0.5f;

	/** Time spikes remain extended before retracting (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpikeTrap|Settings", meta = (ClampMin = "0.1"))
	float RetractDelay = 1.0f;

	/** Cooldown between activations (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpikeTrap|Settings", meta = (ClampMin = "0.0"))
	float Cooldown = 2.0f;

	/** If true, only activates when a signal is received */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpikeTrap|Settings")
	bool bTriggeredBySignal = false;

	/** If true, auto-activates on a repeating timer */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpikeTrap|Settings", meta = (EditCondition = "!bTriggeredBySignal"))
	bool bAutoActivate = true;

	/** Damage type gameplay tag */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SpikeTrap|Settings")
	FGameplayTag DamageTypeTag;

	// ========== State ==========

	/** Are the spikes currently extended? */
	UPROPERTY(BlueprintReadOnly, Category = "UW SpikeTrap|State", ReplicatedUsing = OnRep_IsExtended)
	bool bIsExtended = false;

	/** Are the spikes extended? */
	UFUNCTION(BlueprintPure, Category = "UW SpikeTrap|State")
	bool IsExtended() const { return bIsExtended; }

	// ========== Events ==========

	/** Called when spikes extend or retract */
	UPROPERTY(BlueprintAssignable, Category = "UW SpikeTrap|Events")
	FUWSpikeTrapDelegate OnSpikesChanged;

	// ========== Control ==========

	/** Trigger the spike trap */
	UFUNCTION(BlueprintCallable, Category = "UW SpikeTrap|Control")
	void Trigger();

	/** Force retract spikes */
	UFUNCTION(BlueprintCallable, Category = "UW SpikeTrap|Control")
	void Retract();

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when spikes extend */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW SpikeTrap|Events", meta = (DisplayName = "On Spikes Extended"))
	void K2_OnSpikesExtended();

	/** Blueprint event when spikes retract */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW SpikeTrap|Events", meta = (DisplayName = "On Spikes Retracted"))
	void K2_OnSpikesRetracted();

	UFUNCTION()
	void OnRep_IsExtended();

private:
	/** Timer handles */
	FTimerHandle ActivationTimerHandle;
	FTimerHandle RetractTimerHandle;
	FTimerHandle CooldownTimerHandle;

	/** Is on cooldown */
	bool bOnCooldown = false;

	/** Extend the spikes and deal damage */
	void ExtendSpikes();

	/** Retract and start cooldown */
	void RetractSpikes();

	/** Cooldown expired, ready for next activation */
	void CooldownExpired();

	/** Apply damage to all actors in the damage zone */
	void ApplyDamageToOverlapping();

	/** Start the auto-activation cycle */
	void StartAutoCycle();
};
