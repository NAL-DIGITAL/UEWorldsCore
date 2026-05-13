// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "UWFlightPawnBase.generated.h"

class UStaticMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UUWFlightComponent;

/**
 * AUWFlightPawnBase — minimal pawn wiring for the 6-DoF flight stack.
 *
 * Composed of:
 *   * UStaticMeshComponent root (physics-simulating, can be replaced by BP child)
 *   * USpringArmComponent + UCameraComponent for third-person view
 *   * UUWFlightComponent that drives the simulation
 *
 * Input binding is left intentionally empty here — gameplay code (typically
 * Blueprint or a higher-level controller) wires Enhanced Input actions to
 * the flight component's SetThrottle/SetYaw/SetPitch/SetRoll/EngageBoost
 * functions. This base is suitable for both player- and AI-controlled craft.
 */
UCLASS(BlueprintType, Blueprintable)
class UWGAMEPLAY_API AUWFlightPawnBase : public APawn
{
	GENERATED_BODY()

public:
	AUWFlightPawnBase();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// ===== Component accessors =====

	UFUNCTION(BlueprintPure, Category = "UW|Flight|Pawn")
	UStaticMeshComponent* GetBodyMesh() const { return BodyMesh; }

	UFUNCTION(BlueprintPure, Category = "UW|Flight|Pawn")
	USpringArmComponent* GetSpringArm() const { return SpringArm; }

	UFUNCTION(BlueprintPure, Category = "UW|Flight|Pawn")
	UCameraComponent* GetCamera() const { return Camera; }

	UFUNCTION(BlueprintPure, Category = "UW|Flight|Pawn")
	UUWFlightComponent* GetFlight() const { return FlightComponent; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Flight|Pawn")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Flight|Pawn")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Flight|Pawn")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Flight|Pawn")
	TObjectPtr<UUWFlightComponent> FlightComponent;

	// ===== Convenience BlueprintCallable input wrappers =====
	// These exist so Blueprints can bind Enhanced Input actions directly to
	// the pawn without resolving FlightComponent each time.

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void Input_Throttle(float Value);

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void Input_Yaw(float Value);

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void Input_Pitch(float Value);

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void Input_Roll(float Value);

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void Input_BoostPressed();

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void Input_BoostReleased();
};
