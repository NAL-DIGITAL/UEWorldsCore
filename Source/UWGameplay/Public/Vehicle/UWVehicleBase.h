// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "UWVehicleBase.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class USceneComponent;
class UFloatingPawnMovement;
class USpringArmComponent;
class UCameraComponent;

UENUM(BlueprintType)
enum class EUWVehicleType : uint8
{
	Car,
	Boat,
	Hovercraft,
	Flying,
	Custom
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWVehicleEnteredDelegate, APawn*, Driver);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWVehicleExitedDelegate, APawn*, Driver);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWVehicleBoostActivatedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWVehicleBoostEndedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWVehicleDestroyedDelegate);

/**
 * UWVehicleBase - Base drivable vehicle pawn using FloatingPawnMovement.
 * Simplified vehicle that does not depend on Chaos Vehicle physics.
 * Supports entering/exiting, acceleration, steering, boost, and damage.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWVehicleBase : public APawn
{
	GENERATED_BODY()

public:
	AUWVehicleBase();

	// ========== Components ==========

	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Vehicle visual mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> VehicleMesh;

	/** Floating pawn movement component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UFloatingPawnMovement> MovementComponent;

	/** Collision volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> VehicleCollision;

	/** Where the driver sits */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> DriverSeat;

	/** Where the driver is placed on exit */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> ExitPoint;

	/** Camera spring arm */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USpringArmComponent> SpringArm;

	/** Camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	// ========== Settings ==========

	/** The type of this vehicle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Settings")
	EUWVehicleType VehicleType = EUWVehicleType::Car;

	/** Maximum speed in UE units per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Settings", meta = (ClampMin = "100.0"))
	float MaxSpeed = 2000.0f;

	/** Acceleration rate */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Settings", meta = (ClampMin = "100.0"))
	float Acceleration = 800.0f;

	/** Deceleration rate when no input */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Settings", meta = (ClampMin = "100.0"))
	float Deceleration = 1200.0f;

	/** Turn rate in degrees per second */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Settings", meta = (ClampMin = "10.0"))
	float TurnRate = 90.0f;

	/** Maximum turn angle in degrees */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Settings", meta = (ClampMin = "5.0", ClampMax = "90.0"))
	float MaxTurnAngle = 45.0f;

	/** Whether this vehicle has a boost ability */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Boost")
	bool bHasBoost = true;

	/** Speed multiplier during boost */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Boost", meta = (ClampMin = "1.0", EditCondition = "bHasBoost"))
	float BoostMultiplier = 1.5f;

	/** How long boost lasts in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Boost", meta = (ClampMin = "0.5", EditCondition = "bHasBoost"))
	float BoostDuration = 3.0f;

	/** Cooldown between boosts in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Boost", meta = (ClampMin = "1.0", EditCondition = "bHasBoost"))
	float BoostCooldown = 8.0f;

	/** Maximum health */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Vehicle|Health", meta = (ClampMin = "1.0"))
	float HealthMax = 500.0f;

	// ========== State ==========

	/** Current forward speed */
	UPROPERTY(BlueprintReadOnly, Category = "UW Vehicle|State", Replicated)
	float CurrentSpeed = 0.0f;

	/** Whether the vehicle has a driver */
	UPROPERTY(BlueprintReadOnly, Category = "UW Vehicle|State", ReplicatedUsing = OnRep_IsOccupied)
	bool bIsOccupied = false;

	/** Weak reference to the current driver */
	UPROPERTY(BlueprintReadOnly, Category = "UW Vehicle|State", Replicated)
	TWeakObjectPtr<APawn> CurrentDriver;

	/** Current health */
	UPROPERTY(BlueprintReadOnly, Category = "UW Vehicle|State", Replicated)
	float HealthCurrent = 500.0f;

	// ========== Functions ==========

	/** Attempt to enter this vehicle as a driver */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Control")
	bool TryEnterVehicle(APawn* Driver);

	/** Exit the vehicle, returning the driver to the exit point */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Control")
	bool ExitVehicle();

	/** Apply forward/reverse input. Value: -1 (full reverse) to 1 (full forward). */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Control")
	void Accelerate(float InputValue);

	/** Apply steering input. Value: -1 (full left) to 1 (full right). */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Control")
	void Steer(float InputValue);

	/** Activate the boost if available. Returns true if boost started. */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Control")
	bool ActivateBoost();

	/** Apply damage to the vehicle. Returns remaining health. */
	UFUNCTION(BlueprintCallable, Category = "UW Vehicle|Control")
	float ApplyDamage(float Damage, AActor* DamageInstigator);

	/** Get current speed as a fraction of max speed (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Vehicle|Query")
	float GetSpeedPercent() const;

	/** Is the vehicle occupied? */
	UFUNCTION(BlueprintPure, Category = "UW Vehicle|Query")
	bool IsOccupied() const { return bIsOccupied; }

	/** Get the current driver */
	UFUNCTION(BlueprintPure, Category = "UW Vehicle|Query")
	APawn* GetDriver() const;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Vehicle|Events")
	FUWVehicleEnteredDelegate OnVehicleEntered;

	UPROPERTY(BlueprintAssignable, Category = "UW Vehicle|Events")
	FUWVehicleExitedDelegate OnVehicleExited;

	UPROPERTY(BlueprintAssignable, Category = "UW Vehicle|Events")
	FUWVehicleBoostActivatedDelegate OnBoostActivated;

	UPROPERTY(BlueprintAssignable, Category = "UW Vehicle|Events")
	FUWVehicleBoostEndedDelegate OnBoostEnded;

	UPROPERTY(BlueprintAssignable, Category = "UW Vehicle|Events")
	FUWVehicleDestroyedDelegate OnVehicleDestroyed;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Vehicle|Events", meta = (DisplayName = "On Vehicle Entered"))
	void K2_OnVehicleEntered(APawn* Driver);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Vehicle|Events", meta = (DisplayName = "On Vehicle Exited"))
	void K2_OnVehicleExited(APawn* Driver);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Vehicle|Events", meta = (DisplayName = "On Boost Activated"))
	void K2_OnBoostActivated();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Vehicle|Events", meta = (DisplayName = "On Boost Ended"))
	void K2_OnBoostEnded();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Vehicle|Events", meta = (DisplayName = "On Vehicle Destroyed"))
	void K2_OnVehicleDestroyed();

	UFUNCTION()
	void OnRep_IsOccupied();

private:
	/** Current throttle input (-1 to 1) */
	float ThrottleInput = 0.0f;

	/** Current steering input (-1 to 1) */
	float SteeringInput = 0.0f;

	/** Whether boost is currently active */
	bool bBoostActive = false;

	/** Whether boost is on cooldown */
	bool bBoostOnCooldown = false;

	/** Timer handle for boost duration */
	FTimerHandle BoostDurationHandle;

	/** Timer handle for boost cooldown */
	FTimerHandle BoostCooldownHandle;

	/** Whether the vehicle is destroyed */
	bool bIsDestroyed = false;

	/** Apply movement based on current input */
	void UpdateMovement(float DeltaTime);

	/** End the boost effect */
	void EndBoost();

	/** Reset boost cooldown */
	void ResetBoostCooldown();

	/** Handle vehicle destruction */
	void HandleDestruction();
};
