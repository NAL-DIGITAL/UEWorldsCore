// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Components/ShapeComponent.h"
#include "UWZone.generated.h"

UENUM(BlueprintType)
enum class EUWZoneShape : uint8
{
	Box,
	Sphere,
	Capsule
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWZoneActorDelegate, AUWZone*, Zone, AActor*, Actor);

/**
 * UWZone - Spatial zone primitive.
 * Tracks actors entering/exiting a volume.
 */
UCLASS(Blueprintable)
class UEWORLDSCORE_API AUWZone : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWZone();

	// ========== Shape Configuration ==========

	/** Shape of the zone */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Zone|Shape")
	EUWZoneShape ZoneShape;

	/** Extent for box shape */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Zone|Shape", meta = (EditCondition = "ZoneShape == EUWZoneShape::Box"))
	FVector BoxExtent;

	/** Radius for sphere shape */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Zone|Shape", meta = (EditCondition = "ZoneShape == EUWZoneShape::Sphere"))
	float SphereRadius;

	/** Radius for capsule shape */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Zone|Shape", meta = (EditCondition = "ZoneShape == EUWZoneShape::Capsule"))
	float CapsuleRadius;

	/** Half height for capsule shape */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Zone|Shape", meta = (EditCondition = "ZoneShape == EUWZoneShape::Capsule"))
	float CapsuleHalfHeight;

	// ========== Filtering ==========

	/** Actor classes to track (empty = all) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Zone|Filtering")
	TArray<TSubclassOf<AActor>> TrackedClasses;

	/** Required tags for tracking */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Zone|Filtering")
	FGameplayTagContainer RequiredTags;

	// ========== State ==========

	/** Get all actors currently in the zone */
	UFUNCTION(BlueprintPure, Category = "UW Zone|State")
	TArray<AActor*> GetActorsInZone() const;

	/** Get count of actors in zone */
	UFUNCTION(BlueprintPure, Category = "UW Zone|State")
	int32 GetActorCount() const;

	/** Check if actor is in zone */
	UFUNCTION(BlueprintPure, Category = "UW Zone|State")
	bool ContainsActor(AActor* Actor) const;

	// ========== Events ==========

	/** Called when an actor enters the zone */
	UPROPERTY(BlueprintAssignable, Category = "UW Zone|Events")
	FUWZoneActorDelegate OnActorEntered;

	/** Called when an actor exits the zone */
	UPROPERTY(BlueprintAssignable, Category = "UW Zone|Events")
	FUWZoneActorDelegate OnActorExited;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Check if an actor should be tracked */
	UFUNCTION(BlueprintNativeEvent, Category = "UW Zone")
	bool ShouldTrackActor(AActor* Actor) const;

	/** Blueprint event for actor entered */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Zone|Events", meta = (DisplayName = "On Actor Entered"))
	void K2_OnActorEntered(AActor* Actor);

	/** Blueprint event for actor exited */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Zone|Events", meta = (DisplayName = "On Actor Exited"))
	void K2_OnActorExited(AActor* Actor);

private:
	/** Shape component for collision */
	UPROPERTY(VisibleAnywhere, Category = "UW Zone")
	TObjectPtr<UShapeComponent> ShapeComponent;

	/** Currently tracked actors */
	UPROPERTY()
	TSet<TWeakObjectPtr<AActor>> OverlappingActors;

	UFUNCTION()
	void OnComponentBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnComponentEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	void UpdateShapeComponent();
};
