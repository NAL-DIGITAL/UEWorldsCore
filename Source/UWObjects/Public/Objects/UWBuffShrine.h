// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "GameplayTagContainer.h"
#include "UWBuffShrine.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UGameplayEffect;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWBuffShrineActivatedDelegate, AUWBuffShrine*, Shrine, AActor*, ActivatingActor);

/**
 * UWBuffShrine - Interactive shrine that applies a temporary GAS buff.
 * Has a cooldown between uses. Sends signals when activated.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWBuffShrine : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWBuffShrine();

	// ========== Components ==========

	/** Visual mesh for the shrine */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ShrineMesh;

	/** Interaction volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionBox;

	// ========== Settings ==========

	/** GameplayEffect class to apply as a buff */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BuffShrine|Settings")
	TSubclassOf<UGameplayEffect> BuffEffectClass;

	/** Duration of the buff in seconds (overrides the GE duration if > 0) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BuffShrine|Settings", meta = (ClampMin = "0.0"))
	float BuffDuration = 60.0f;

	/** Cooldown between activations in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BuffShrine|Settings", meta = (ClampMin = "0.0"))
	float Cooldown = 120.0f;

	/** Tag applied to the actor while buffed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BuffShrine|Settings")
	FGameplayTag BuffTag;

	/** Interaction prompt text */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BuffShrine|Settings")
	FText InteractionPrompt = FText::FromString(TEXT("Activate Shrine"));

	/** GE level to apply */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW BuffShrine|Settings", meta = (ClampMin = "1"))
	int32 EffectLevel = 1;

	// ========== State ==========

	/** Whether the shrine is on cooldown */
	UPROPERTY(BlueprintReadOnly, Category = "UW BuffShrine|State", ReplicatedUsing = OnRep_OnCooldown)
	bool bOnCooldown = false;

	/** Server time when cooldown ends */
	UPROPERTY(BlueprintReadOnly, Category = "UW BuffShrine|State", Replicated)
	float CooldownEndTime = 0.0f;

	/** Is the shrine on cooldown? */
	UFUNCTION(BlueprintPure, Category = "UW BuffShrine|State")
	bool IsOnCooldown() const { return bOnCooldown; }

	/** Get remaining cooldown time */
	UFUNCTION(BlueprintPure, Category = "UW BuffShrine|State")
	float GetCooldownRemaining() const;

	// ========== Events ==========

	/** Called when the shrine is activated */
	UPROPERTY(BlueprintAssignable, Category = "UW BuffShrine|Events")
	FUWBuffShrineActivatedDelegate OnShrineActivated;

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

	UFUNCTION(BlueprintImplementableEvent, Category = "UW BuffShrine|Events", meta = (DisplayName = "On Shrine Activated"))
	void K2_OnShrineActivated(AActor* ActivatingActor);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW BuffShrine|Events", meta = (DisplayName = "On Cooldown Started"))
	void K2_OnCooldownStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW BuffShrine|Events", meta = (DisplayName = "On Cooldown Ended"))
	void K2_OnCooldownEnded();

	UFUNCTION()
	void OnRep_OnCooldown();

private:
	/** Timer for cooldown */
	FTimerHandle CooldownTimerHandle;

	/** Apply the buff to the actor */
	bool ApplyBuff(AActor* TargetActor);

	/** End cooldown */
	void EndCooldown();
};
