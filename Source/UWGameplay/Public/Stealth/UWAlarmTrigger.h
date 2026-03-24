// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "GameplayTagContainer.h"
#include "UWAlarmTrigger.generated.h"

class UStaticMeshComponent;
class UAudioComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWAlarmDelegate, AUWAlarmTrigger*, Alarm);

/**
 * AUWAlarmTrigger - An alarm that broadcasts an alert to all AI agents in radius.
 * Receives trigger signals (typically from UWSecurityCamera or UWLaserGridTrap),
 * activates for a configurable duration, and can be disabled by players.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWAlarmTrigger : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWAlarmTrigger();

	// ========== Components ==========

	/** Visual mesh (alarm siren, light, etc.) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> AlarmMesh;

	/** Alarm sound (plays while alarming) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UAudioComponent> AlarmAudio;

	// ========== Settings ==========

	/** Duration of the alarm in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Alarm|Settings", meta = (ClampMin = "1.0"))
	float AlarmDuration = 30.0f;

	/** Radius within which AI agents are alerted */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Alarm|Settings", meta = (ClampMin = "100.0"))
	float AlertRadius = 5000.0f;

	/** Whether the alarm can be disabled by players */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Alarm|Settings")
	bool bCanBeDisabled = true;

	/** Time required to disable the alarm (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Alarm|Settings", meta = (ClampMin = "0.0", EditCondition = "bCanBeDisabled"))
	float DisableTime = 3.0f;

	/** Tag broadcast to AI agents as the alert reason */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Alarm|Settings")
	FGameplayTag AlertTag;

	// ========== State ==========

	/** Whether the alarm is currently active */
	UPROPERTY(ReplicatedUsing = OnRep_bIsAlarming, BlueprintReadOnly, Category = "UW Alarm|State")
	bool bIsAlarming = false;

	/** World time when the alarm will end */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Alarm|State")
	float AlarmEndTime = 0.0f;

	/** Get remaining alarm time */
	UFUNCTION(BlueprintPure, Category = "UW Alarm|State")
	float GetRemainingAlarmTime() const;

	/** Is the alarm currently active? */
	UFUNCTION(BlueprintPure, Category = "UW Alarm|State")
	bool IsAlarming() const { return bIsAlarming; }

	// ========== Functions ==========

	/** Trigger the alarm */
	UFUNCTION(BlueprintCallable, Category = "UW Alarm")
	void TriggerAlarm(AActor* Trigger = nullptr);

	/** Silence the alarm */
	UFUNCTION(BlueprintCallable, Category = "UW Alarm")
	void SilenceAlarm();

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Alarm|Events")
	FUWAlarmDelegate OnAlarmActivated;

	UPROPERTY(BlueprintAssignable, Category = "UW Alarm|Events")
	FUWAlarmDelegate OnAlarmDeactivated;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Alarm|Events", meta = (DisplayName = "On Alarm Activated"))
	void K2_OnAlarmActivated();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Alarm|Events", meta = (DisplayName = "On Alarm Deactivated"))
	void K2_OnAlarmDeactivated();

	UFUNCTION()
	void OnRep_bIsAlarming();

private:
	/** Timer for auto-deactivation */
	FTimerHandle AlarmTimerHandle;

	/** Called when alarm duration expires */
	void OnAlarmExpired();

	/** Alert all AI agents within radius */
	void AlertNearbyAI(AActor* TriggerActor);

	/** Start alarm effects (sound, visual) */
	void StartAlarmEffects();

	/** Stop alarm effects */
	void StopAlarmEffects();
};
