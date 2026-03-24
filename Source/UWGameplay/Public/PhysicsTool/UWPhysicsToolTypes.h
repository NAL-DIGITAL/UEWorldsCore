// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWPhysicsToolTypes.generated.h"

/**
 * Physics tool operating mode (Garry's Mod style).
 */
UENUM(BlueprintType)
enum class EUWPhysicsToolMode : uint8
{
	/** Pick up and move physics actors */
	Grab,
	/** Weld two actors together with a fixed constraint */
	Weld,
	/** Connect two points/actors with a rope */
	Rope,
	/** Apply continuous force to a physics actor */
	Thruster,
	/** Remove constraints and ropes */
	Remove,
	/** Toggle physics simulation on/off for an actor */
	Freeze
};

/**
 * Configuration for the physics manipulation tool.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWPhysicsToolConfig
{
	GENERATED_BODY()

	// ========== Grab Settings ==========

	/** Maximum trace distance for targeting objects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Grab", meta = (ClampMin = "100.0"))
	float GrabRange = 1000.0f;

	/** Distance in front of the player to hold grabbed objects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Grab", meta = (ClampMin = "50.0"))
	float GrabHoldDistance = 300.0f;

	/** Interpolation strength for grab follow (higher = snappier) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Grab", meta = (ClampMin = "100.0"))
	float GrabForce = 5000.0f;

	// ========== Weld Settings ==========

	/** Force required to break a weld (0 = permanent) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Weld", meta = (ClampMin = "0.0"))
	float WeldBreakForce = 0.0f;

	/** Maximum number of active welds per player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Weld", meta = (ClampMin = "1"))
	int32 MaxWelds = 50;

	// ========== Rope Settings ==========

	/** Default rope length in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Rope", meta = (ClampMin = "10.0"))
	float RopeLength = 500.0f;

	/** Number of physics simulation segments per rope */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Rope", meta = (ClampMin = "2", ClampMax = "50"))
	int32 RopeSegments = 10;

	/** Maximum number of active ropes per player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Rope", meta = (ClampMin = "1"))
	int32 MaxRopes = 20;

	// ========== Thruster Settings ==========

	/** Force applied per tick by thruster mode */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Thruster", meta = (ClampMin = "100.0"))
	float ThrusterForce = 10000.0f;

	// ========== Access Control ==========

	/** If true, the tool can only be used in Creator game mode */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Access")
	bool bRequireCreatorMode = true;
};
