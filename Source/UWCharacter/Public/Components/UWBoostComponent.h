// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWBoostComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWBoostChangedDelegate, float, NewBoostPercent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWBoostDepletedDelegate);

/**
 * UUWBoostComponent — Rocket League-style boost meter for characters.
 *
 * Provides a fuel-based boost that accelerates the character beyond normal speed.
 * Boost fuel is consumed while active and refilled by UWBoostPad actors.
 * Supports ground acceleration and aerial thrust (launch character upward).
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWCHARACTER_API UUWBoostComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWBoostComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	// ========== Settings ==========

	/** Maximum boost fuel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Boost")
	float MaxBoost = 100.0f;

	/** Starting boost fuel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Boost")
	float StartingBoost = 33.0f;

	/** Boost fuel consumed per second while boosting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Boost")
	float BoostConsumptionRate = 33.0f;

	/** Additional acceleration applied while boosting (cm/s²) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Boost")
	float BoostAcceleration = 2400.0f;

	/** Max walk speed override while boosting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Boost")
	float BoostMaxSpeed = 1400.0f;

	/** Upward thrust when boosting in air (cm/s²) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Boost")
	float AerialBoostForce = 1200.0f;

	// ========== State ==========

	/** Current boost fuel (replicated) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Boost|State")
	float CurrentBoost;

	// ========== Functions ==========

	UFUNCTION(BlueprintCallable, Category = "UW|Boost")
	void StartBoost();

	UFUNCTION(BlueprintCallable, Category = "UW|Boost")
	void StopBoost();

	/** Add boost fuel (from boost pad, etc.) */
	UFUNCTION(BlueprintCallable, Category = "UW|Boost")
	void AddBoost(float Amount);

	/** Set boost to max */
	UFUNCTION(BlueprintCallable, Category = "UW|Boost")
	void FillBoost();

	UFUNCTION(BlueprintPure, Category = "UW|Boost")
	bool IsBoosting() const { return bIsBoosting; }

	UFUNCTION(BlueprintPure, Category = "UW|Boost")
	float GetBoostPercent() const;

	UFUNCTION(BlueprintPure, Category = "UW|Boost")
	bool HasBoost() const { return CurrentBoost > 0.0f; }

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Boost|Events")
	FUWBoostChangedDelegate OnBoostChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Boost|Events")
	FUWBoostDepletedDelegate OnBoostDepleted;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(Replicated)
	bool bIsBoosting = false;

	/** Cached default walk speed to restore after boost ends */
	float CachedDefaultMaxSpeed = 0.0f;
};
