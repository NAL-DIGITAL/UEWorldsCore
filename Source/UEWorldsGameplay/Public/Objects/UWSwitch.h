// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "UWSwitch.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

UENUM(BlueprintType)
enum class EUWSwitchType : uint8
{
	/** Toggle on/off each activation */
	Toggle,
	/** On while held, off on release */
	Momentary,
	/** Activates once, cannot be toggled back */
	OneShot
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSwitchDelegate, AUWSwitch*, Switch, bool, bNewState);

/**
 * UWSwitch - Interactive switch/button primitive.
 * Supports toggle, momentary, and one-shot modes.
 * Implements IUWInteractable for player interaction.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWSwitch : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWSwitch();

	// ========== Components ==========

	/** Visual mesh for the switch */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SwitchMesh;

	/** Interaction range volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionBox;

	// ========== Settings ==========

	/** Type of switch behavior */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Switch|Settings")
	EUWSwitchType SwitchType = EUWSwitchType::Toggle;

	/** Cooldown between activations in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Switch|Settings", meta = (ClampMin = "0.0"))
	float Cooldown = 0.5f;

	/** Interaction prompt text */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Switch|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Use Switch"));

	// ========== State ==========

	/** Current on/off state */
	UPROPERTY(BlueprintReadOnly, Category = "UW Switch|State", ReplicatedUsing = OnRep_IsOn)
	bool bIsOn = false;

	/** Has this one-shot switch been used? */
	UPROPERTY(BlueprintReadOnly, Category = "UW Switch|State", Replicated)
	bool bHasBeenUsed = false;

	/** Is the switch on? */
	UFUNCTION(BlueprintPure, Category = "UW Switch|State")
	bool IsOn() const { return bIsOn; }

	/** Is the switch currently on cooldown? */
	UFUNCTION(BlueprintPure, Category = "UW Switch|State")
	bool IsOnCooldown() const;

	// ========== Events ==========

	/** Called when switch state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Switch|Events")
	FUWSwitchDelegate OnSwitched;

	// ========== Control ==========

	/** Toggle the switch state */
	UFUNCTION(BlueprintCallable, Category = "UW Switch|Control")
	bool Toggle(AActor* InteractingActor = nullptr);

	/** Force the switch to a specific state */
	UFUNCTION(BlueprintCallable, Category = "UW Switch|Control")
	bool SetState(bool bNewOn, AActor* InteractingActor = nullptr);

	/** Release for momentary switches */
	UFUNCTION(BlueprintCallable, Category = "UW Switch|Control")
	void Release(AActor* InteractingActor = nullptr);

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

	/** Blueprint event when switched */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Switch|Events", meta = (DisplayName = "On Switched"))
	void K2_OnSwitched(bool bNewState);

	/** Blueprint event for sound/VFX on activation */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Switch|Events", meta = (DisplayName = "On Switch Activated FX"))
	void K2_OnSwitchActivatedFX(bool bNewState);

	/** Blueprint event for sound/VFX on release (momentary) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Switch|Events", meta = (DisplayName = "On Switch Released FX"))
	void K2_OnSwitchReleasedFX();

	UFUNCTION()
	void OnRep_IsOn();

private:
	/** Timestamp of last activation for cooldown */
	float LastActivationTime = -100.0f;

	/** Apply the current state: send signal, broadcast delegates, fire blueprint events */
	void BroadcastStateChange();
};
