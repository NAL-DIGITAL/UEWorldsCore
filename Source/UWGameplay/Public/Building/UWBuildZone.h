// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Building/UWPermissionTypes.h"
#include "UWBuildZone.generated.h"

class UBoxComponent;
class USceneComponent;
class UUWOwnershipComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWBuildZoneEnteredDelegate, AUWBuildZone*, Zone, AActor*, Actor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWBuildZoneExitedDelegate, AUWBuildZone*, Zone, AActor*, Actor);

/**
 * AUWBuildZone - Spatial volume that governs building permissions.
 *
 * Place in the level to define an area where only authorized players can
 * place or destroy structures. Supports nested zones with optional
 * permission inheritance from a parent zone.
 *
 * The zone stores its own FUWOwnershipInfo for zone-level permissions.
 * Actors spawned inside the zone can additionally have their own
 * UUWOwnershipComponent for per-object overrides.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWBuildZone : public AActor
{
	GENERATED_BODY()

public:
	AUWBuildZone();

	// ========== Components ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW Building|Zone")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Defines the spatial bounds of the zone */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW Building|Zone")
	TObjectPtr<UBoxComponent> ZoneVolume;

	// ========== Settings ==========

	/** Display name for this zone (shown in UI) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Zone|Settings")
	FText ZoneName = FText::FromString(TEXT("Build Zone"));

	/** Zone-level ownership and permission data (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_ZoneOwnership, EditAnywhere, BlueprintReadWrite, Category = "UW Building|Zone|Settings")
	FUWOwnershipInfo ZoneOwnership;

	/** If true, inherit permissions from the parent zone when this zone has no explicit override */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Zone|Settings")
	bool bInheritFromParentZone = false;

	/** Parent zone for permission inheritance. Cleared if this zone is a top-level zone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Zone|Settings")
	TSoftObjectPtr<AUWBuildZone> ParentZone;

	/** Maximum nesting depth when walking the parent chain (prevents infinite loops) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Building|Zone|Settings", meta = (ClampMin = "1", ClampMax = "16"))
	int32 MaxInheritanceDepth = 8;

	// ========== State ==========

	/** Actors currently overlapping this zone (server only, not replicated) */
	TArray<TWeakObjectPtr<AActor>> ActorsInZone;

	// ========== Events ==========

	/** Fired when an actor enters the zone */
	UPROPERTY(BlueprintAssignable, Category = "UW Building|Zone|Events")
	FUWBuildZoneEnteredDelegate OnActorEnteredZone;

	/** Fired when an actor exits the zone */
	UPROPERTY(BlueprintAssignable, Category = "UW Building|Zone|Events")
	FUWBuildZoneExitedDelegate OnActorExitedZone;

	// ========== Permission Queries ==========

	/** Check if a player can build in this zone (Place level required) */
	UFUNCTION(BlueprintPure, Category = "UW Building|Zone")
	bool CanPlayerBuild(const FUniqueNetIdRepl& PlayerID) const;

	/** Check if a player can destroy structures in this zone (Destroy level required) */
	UFUNCTION(BlueprintPure, Category = "UW Building|Zone")
	bool CanPlayerDestroy(const FUniqueNetIdRepl& PlayerID) const;

	/** Check if a player can interact with objects in this zone (Interact level required) */
	UFUNCTION(BlueprintPure, Category = "UW Building|Zone")
	bool CanPlayerInteract(const FUniqueNetIdRepl& PlayerID) const;

	/**
	 * Get the effective permission for a player, walking the parent chain if
	 * bInheritFromParentZone is true and this zone has no explicit override.
	 */
	UFUNCTION(BlueprintPure, Category = "UW Building|Zone")
	EUWPermissionLevel GetEffectivePermission(const FUniqueNetIdRepl& PlayerID) const;

	/** Check if a world-space point is inside this zone's volume */
	UFUNCTION(BlueprintPure, Category = "UW Building|Zone")
	bool IsPointInZone(FVector WorldPoint) const;

	/** Check if an actor's location is inside this zone */
	UFUNCTION(BlueprintPure, Category = "UW Building|Zone")
	bool IsActorInZone(AActor* Actor) const;

	// ========== Zone Management ==========

	/** Set the zone owner */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Zone")
	void SetZoneOwner(const FUniqueNetIdRepl& NewOwnerID);

	/** Grant a player permission in this zone */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Zone")
	void GrantZonePermission(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Level);

	/** Revoke a player's zone permission override */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Zone")
	void RevokeZonePermission(const FUniqueNetIdRepl& PlayerID);

	// ========== Blueprint Events ==========

	/** Blueprint hook: called when an actor enters the zone */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Building|Zone|Events", meta = (DisplayName = "On Actor Entered Zone"))
	void K2_OnActorEnteredZone(AActor* Actor);

	/** Blueprint hook: called when an actor exits the zone */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Building|Zone|Events", meta = (DisplayName = "On Actor Exited Zone"))
	void K2_OnActorExitedZone(AActor* Actor);

	// ========== Static Utility ==========

	/** Find the innermost UWBuildZone at a world location. Returns nullptr if no zone contains the point. */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Zone", meta = (WorldContext = "WorldContextObject"))
	static AUWBuildZone* FindZoneAtLocation(const UObject* WorldContextObject, FVector Location);

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	// ========== Server RPCs ==========

	UFUNCTION(Server, Reliable)
	void ServerSetZoneOwner(const FUniqueNetIdRepl& NewOwnerID);

	UFUNCTION(Server, Reliable)
	void ServerGrantZonePermission(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Level);

	UFUNCTION(Server, Reliable)
	void ServerRevokeZonePermission(const FUniqueNetIdRepl& PlayerID);

	// ========== Replication Callbacks ==========

	UFUNCTION()
	void OnRep_ZoneOwnership();

private:
	/** Overlap begin callback */
	UFUNCTION()
	void OnVolumeBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
		bool bFromSweep, const FHitResult& SweepResult);

	/** Overlap end callback */
	UFUNCTION()
	void OnVolumeEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	/** Clean up stale (destroyed) actors from the overlap list */
	void CleanupStaleActors();

	/** Walk the parent chain to resolve permission, respecting MaxInheritanceDepth */
	EUWPermissionLevel ResolvePermissionWithInheritance(const FUniqueNetIdRepl& PlayerID, int32 Depth) const;

	/** Get the calling player's net ID from the first player controller found */
	FUniqueNetIdRepl GetCallingPlayerID() const;
};
