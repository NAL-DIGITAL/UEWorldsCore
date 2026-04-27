// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWBrainSubsystem.generated.h"

class AUWNPCCharacter;

/**
 * UUWBrainSubsystem — NPC lifecycle and cognitive tier management.
 *
 * Registers NPCs and assigns cognitive tiers based on distance to the nearest player:
 *   Tier 0 (Reactive):   > 5000 units — minimal AI, perception only
 *   Tier 1 (Emotional):  3000–5000 — perception + emotion
 *   Tier 2 (Tactical):   1000–3000 — full RPAI + personality modulation
 *   Tier 3 (Strategic):  500–1000 — goal evaluation + optional graph queries
 *   Tier 4 (Reflective): < 500 — memory analysis + personality drift
 *
 * Higher-tier components tick more frequently. Lower-tier components are paused
 * to save CPU on distant NPCs.
 */
UCLASS()
class UWAI_API UUWBrainSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	/** Register an NPC for brain lifecycle management. */
	void RegisterNPC(AUWNPCCharacter* NPC);

	/** Unregister an NPC. */
	void UnregisterNPC(AUWNPCCharacter* NPC);

	/** Get all registered NPCs within range of a point. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Brain")
	TArray<AUWNPCCharacter*> GetNPCsInRange(FVector Location, float Range) const;

	/** Get current cognitive tier for an NPC (0–4). */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Brain")
	int32 GetNPCTier(AUWNPCCharacter* NPC) const;

	/** Get number of registered NPCs. */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Brain")
	int32 GetRegisteredNPCCount() const { return RegisteredNPCs.Num(); }

	/** Tier update interval in seconds. */
	UPROPERTY(EditAnywhere, Category = "UW|AI|Brain")
	float TierUpdateInterval = 2.0f;

	/** Distance thresholds for cognitive tier transitions (units). */
	UPROPERTY(EditAnywhere, Category = "UW|AI|Brain", meta = (ClampMin = "100.0"))
	float TierReflectiveDistance = 500.0f;   // < this = Tier 4

	UPROPERTY(EditAnywhere, Category = "UW|AI|Brain", meta = (ClampMin = "100.0"))
	float TierStrategicDistance = 1000.0f;   // < this = Tier 3

	UPROPERTY(EditAnywhere, Category = "UW|AI|Brain", meta = (ClampMin = "100.0"))
	float TierTacticalDistance = 3000.0f;    // < this = Tier 2

	UPROPERTY(EditAnywhere, Category = "UW|AI|Brain", meta = (ClampMin = "100.0"))
	float TierEmotionalDistance = 5000.0f;   // < this = Tier 1, >= = Tier 0

private:
	TArray<TWeakObjectPtr<AUWNPCCharacter>> RegisteredNPCs;

	/** Cached tier per NPC. Updated periodically. */
	TMap<TWeakObjectPtr<AUWNPCCharacter>, int32> NPCTiers;

	/** Update tier assignments for all registered NPCs. */
	void UpdateTierAssignments();

	FTimerHandle TierUpdateTimer;

	/** Calculate tier based on distance to nearest player. */
	int32 CalculateTier(const FVector& NPCLocation) const;
};
