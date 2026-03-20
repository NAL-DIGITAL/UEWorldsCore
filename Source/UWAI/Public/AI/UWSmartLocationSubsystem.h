// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Containers/Ticker.h"
#include "UWSmartLocationSubsystem.generated.h"

class AUWSmartLocation;

/**
 * UUWSmartLocationSubsystem — WorldSubsystem that manages all Smart Locations.
 *
 * Provides spatial queries (find locations near a point), maintains a registry,
 * and handles proximity-based auto-activation for Script-type locations
 * (activate when player enters radius, deactivate with 1.5x hysteresis).
 *
 * Uses FTSTicker for periodic updates (1 Hz) instead of virtual Tick.
 */
UCLASS()
class UWAI_API UUWSmartLocationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Register a Smart Location (called from AUWSmartLocation::BeginPlay). */
	void RegisterLocation(AUWSmartLocation* Location);

	/** Unregister a Smart Location (called from AUWSmartLocation::EndPlay). */
	void UnregisterLocation(AUWSmartLocation* Location);

	/** Find locations near a point, optionally filtered by primitive tags. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|SmartLocation")
	TArray<AUWSmartLocation*> FindLocationsNearby(
		FVector Position, float Radius,
		const FGameplayTagContainer& FilterTags) const;

	/** Get all registered locations (raw weak pointers, not Blueprint-exposed). */
	const TArray<TWeakObjectPtr<AUWSmartLocation>>& GetRegisteredLocations() const
	{
		return RegisteredLocations;
	}

	/** Get all registered locations (Blueprint-friendly). */
	UFUNCTION(BlueprintPure, Category = "UW|AI|SmartLocation")
	TArray<AUWSmartLocation*> GetRegisteredLocationsBP() const;

	/** Get all currently active (script running) locations. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|SmartLocation")
	TArray<AUWSmartLocation*> GetActiveLocations() const;

protected:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Ticker callback — returns true to keep ticking. */
	bool TickSubsystem(float DeltaTime);

	/**
	 * Auto-activate Script-type locations when player is nearby.
	 * Auto-deactivate when player is beyond 1.5x ActivationRadius (hysteresis).
	 */
	void UpdateProximityActivation();

	TArray<TWeakObjectPtr<AUWSmartLocation>> RegisteredLocations;
	FTSTicker::FDelegateHandle TickHandle;
};
