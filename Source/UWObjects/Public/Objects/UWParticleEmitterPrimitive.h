// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWParticleEmitterPrimitive.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWParticleEmitterDelegate, AUWParticleEmitterPrimitive*, Emitter, bool, bActive);

/**
 * UWParticleEmitterPrimitive - Scriptable Niagara particle spawner.
 * Can be activated/deactivated via the signal system.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWParticleEmitterPrimitive : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWParticleEmitterPrimitive();

	// ========== Components ==========

	/** Niagara particle component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> NiagaraComponent;

	// ========== Settings ==========

	/** Niagara system to spawn */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ParticleEmitter|Settings")
	TObjectPtr<UNiagaraSystem> NiagaraSystemAsset;

	/** Whether to activate on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ParticleEmitter|Settings")
	bool bAutoActivate = true;

	/** Whether the effect should loop */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ParticleEmitter|Settings")
	bool bLoop = true;

	/** Scale of the emitter */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ParticleEmitter|Settings", meta = (ClampMin = "0.01"))
	float EmitterScale = 1.0f;

	/** Override lifetime (0 = use system default) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW ParticleEmitter|Settings", meta = (ClampMin = "0.0"))
	float LifetimeOverride = 0.0f;

	// ========== State ==========

	/** Whether the emitter is currently active */
	UPROPERTY(BlueprintReadOnly, Category = "UW ParticleEmitter|State", ReplicatedUsing = OnRep_IsEmitterActive)
	bool bIsEmitterActive = false;

	/** Is the emitter active? */
	UFUNCTION(BlueprintPure, Category = "UW ParticleEmitter|State")
	bool IsEmitterActive() const { return bIsEmitterActive; }

	// ========== Events ==========

	/** Called when emitter state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW ParticleEmitter|Events")
	FUWParticleEmitterDelegate OnEmitterStateChanged;

	// ========== Control ==========

	/** Activate the emitter */
	UFUNCTION(BlueprintCallable, Category = "UW ParticleEmitter|Control")
	void ActivateEmitter();

	/** Deactivate the emitter */
	UFUNCTION(BlueprintCallable, Category = "UW ParticleEmitter|Control")
	void DeactivateEmitter();

	/** Toggle the emitter */
	UFUNCTION(BlueprintCallable, Category = "UW ParticleEmitter|Control")
	void ToggleEmitter();

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW ParticleEmitter|Events", meta = (DisplayName = "On Emitter Activated"))
	void K2_OnEmitterActivated();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW ParticleEmitter|Events", meta = (DisplayName = "On Emitter Deactivated"))
	void K2_OnEmitterDeactivated();

	UFUNCTION()
	void OnRep_IsEmitterActive();

private:
	/** Timer for lifetime override */
	FTimerHandle LifetimeTimerHandle;

	/** Apply Niagara system settings */
	void ConfigureNiagaraComponent();
};
