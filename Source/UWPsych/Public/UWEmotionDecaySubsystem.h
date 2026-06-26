// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWEmotionDecaySubsystem — central tick aggregator for emotion decay.
// Replaces per-component TickComponent decay (which was per-frame and burned
// GAS replication bandwidth at ~48,000 attribute writes/sec for 100 NPCs).
// Frame-budgeted, significance-gated: components near a local player camera
// tick at NearTickRateHz, far components tick at FarTickRateHz.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWEmotionDecaySubsystem.generated.h"

class UUWPsychEmotionComponent;

UCLASS()
class UWPSYCH_API UUWEmotionDecaySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Register a component for centralized decay. Safe to call multiple times. */
	void RegisterComponent(UUWPsychEmotionComponent* Component);

	/** Unregister a component (called from EndPlay or when destroyed). */
	void UnregisterComponent(UUWPsychEmotionComponent* Component);

	/** Near-player decay rate (Hz). Default 5 Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emotion")
	float NearTickRateHz = 5.0f;

	/** Far / non-significant decay rate (Hz). Default 1 Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emotion")
	float FarTickRateHz = 1.0f;

	/** Distance (cm) for "near player" classification. Default 5000 cm = 50 m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Emotion")
	float NearDistanceCm = 5000.0f;

protected:
	/** Whether this subsystem should exist for the given world (only gameplay worlds). */
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

	/** Near-LOD timer callback — processes components within NearDistanceCm of any player. */
	void TickNear();

	/** Far-LOD timer callback — processes components beyond NearDistanceCm of every player. */
	void TickFar();

	/** Returns the minimum distance from Actor to any local/remote player pawn. */
	float MinDistanceSqToAnyPlayer(const AActor* Actor) const;

private:
	UPROPERTY()
	TArray<TWeakObjectPtr<UUWPsychEmotionComponent>> Registered;

	FTimerHandle NearTimer;
	FTimerHandle FarTimer;
};
