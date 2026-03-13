// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWTeleporter.generated.h"

UENUM(BlueprintType)
enum class EUWTeleportMode : uint8
{
	/** Instant teleport */
	Instant,
	/** Teleport with fade transition */
	Fade,
	/** Teleport with portal effect */
	Portal,
	/** Custom transition (Blueprint) */
	Custom
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWTeleportDelegate, AUWTeleporter*, Teleporter, AActor*, Actor, FVector, Destination);

/**
 * UWTeleporter - Teleportation primitive.
 * Transports actors to destination with configurable effects.
 * Supports linked teleporters (two-way), destinations, and cooldowns.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWTeleporter : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWTeleporter();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Teleporter volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UBoxComponent> TeleportVolume;

	/** Visual mesh/effect */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> TeleporterMesh;

	/** Arrival point marker */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> ArrivalPoint;

	// ========== Destination ==========

	/** Linked teleporter (for two-way teleport) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Teleporter|Destination")
	TSoftObjectPtr<AUWTeleporter> LinkedTeleporter;

	/** Destination transform (if no linked teleporter) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Teleporter|Destination", meta = (EditCondition = "LinkedTeleporter == nullptr", MakeEditWidget = true))
	FTransform DestinationTransform;

	/** If true, preserves relative velocity after teleport */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Destination")
	bool bPreserveVelocity = false;

	/** If true, preserves actor rotation */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Destination")
	bool bPreserveRotation = false;

	// ========== Teleport Settings ==========

	/** Teleport transition mode */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Settings")
	EUWTeleportMode TeleportMode = EUWTeleportMode::Fade;

	/** Fade duration (for Fade mode) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Settings", meta = (EditCondition = "TeleportMode == EUWTeleportMode::Fade", ClampMin = "0.0"))
	float FadeDuration = 0.5f;

	/** Fade color */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Settings", meta = (EditCondition = "TeleportMode == EUWTeleportMode::Fade"))
	FLinearColor FadeColor = FLinearColor::Black;

	/** Cooldown between teleports for same actor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Settings", meta = (ClampMin = "0.0"))
	float Cooldown = 1.0f;

	/** If true, teleports on overlap */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Settings")
	bool bTeleportOnOverlap = true;

	/** If true, requires interaction to teleport */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Settings")
	bool bRequireInteraction = false;

	// ========== Filter ==========

	/** If true, only teleports players */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Filter")
	bool bPlayersOnly = true;

	/** Actor classes that can be teleported (empty = all) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Filter")
	TArray<TSubclassOf<AActor>> AllowedClasses;

	/** Required tags to teleport */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Teleporter|Filter")
	FGameplayTagContainer RequiredTags;

	// ========== Events ==========

	/** Called before teleport (can be cancelled) */
	UPROPERTY(BlueprintAssignable, Category = "UW Teleporter|Events")
	FUWTeleportDelegate OnPreTeleport;

	/** Called after teleport */
	UPROPERTY(BlueprintAssignable, Category = "UW Teleporter|Events")
	FUWTeleportDelegate OnPostTeleport;

	// ========== Control ==========

	/** Teleport an actor */
	UFUNCTION(BlueprintCallable, Category = "UW Teleporter|Control")
	bool TeleportActor(AActor* Actor);

	/** Get destination location */
	UFUNCTION(BlueprintPure, Category = "UW Teleporter|Control")
	FTransform GetDestination() const;

	/** Check if actor can be teleported */
	UFUNCTION(BlueprintPure, Category = "UW Teleporter|Control")
	bool CanTeleport(AActor* Actor) const;

	/** Check if actor is on cooldown */
	UFUNCTION(BlueprintPure, Category = "UW Teleporter|Control")
	bool IsOnCooldown(AActor* Actor) const;

protected:
	virtual void BeginPlay() override;

	/** Blueprint event before teleport */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Teleporter|Events", meta = (DisplayName = "On Pre Teleport"))
	bool K2_OnPreTeleport(AActor* Actor);

	/** Blueprint event after teleport */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Teleporter|Events", meta = (DisplayName = "On Post Teleport"))
	void K2_OnPostTeleport(AActor* Actor);

	/** Custom teleport transition (for Custom mode) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Teleporter|Events", meta = (DisplayName = "Custom Teleport Transition"))
	void K2_CustomTeleportTransition(AActor* Actor, const FTransform& Destination);

	/** Handle overlap */
	UFUNCTION()
	void OnTeleportOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	/** Cooldown tracking per actor */
	TMap<TWeakObjectPtr<AActor>, float> CooldownMap;

	/** Actors currently in teleport transition */
	TSet<TWeakObjectPtr<AActor>> TeleportingActors;

	/** Execute the actual teleport */
	void ExecuteTeleport(AActor* Actor, const FTransform& Destination);

	/** Handle fade teleport */
	void ExecuteFadeTeleport(AActor* Actor, const FTransform& Destination);

	/** Apply cooldown to actor */
	void ApplyCooldown(AActor* Actor);

	/** Check if actor passes filter */
	bool PassesFilter(AActor* Actor) const;
};
