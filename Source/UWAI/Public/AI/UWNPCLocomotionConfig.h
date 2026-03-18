// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UWNPCTypes.h"
#include "UWNPCLocomotionConfig.generated.h"

/**
 * UWNPCLocomotionConfig — steering/movement parameters for flying and hybrid NPCs.
 *
 * Ground NPCs using NavMesh don't need this (uses CharacterMovementComponent defaults).
 * Flying/Hybrid NPCs use UWSteeringComponent driven by these parameters.
 * Mass-layer processors use the same values for lightweight steering math.
 */
UCLASS(BlueprintType)
class UWAI_API UUWNPCLocomotionConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Maximum movement speed (UU/s) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0.0"))
	float MaxSpeed = 600.0f;

	/** Maximum steering force — determines turn agility */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0.0"))
	float MaxForce = 300.0f;

	/** Inertia — higher values make turns more sluggish (dragon=5, bird=0.5) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0.1"))
	float Mass = 1.0f;

	/** Visual roll angle on turns (0 = no banking, 1 = full roll into turns) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float BankingFactor = 0.0f;

	/** Number of obstacle avoidance raycasts (5 = open sky, 9 = cluttered areas) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (ClampMin = "3", ClampMax = "15"))
	int32 AvoidanceRays = 5;

	/** Hybrid locomotion settings (used only when LocomotionType == Hybrid) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hybrid")
	FUWHybridLocomotionConfig HybridConfig;
};
