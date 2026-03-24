// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Building/UWPermissionTypes.h"
#include "UWOwnershipComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOwnerChangedDelegate, const FUniqueNetIdRepl&, OldOwner, const FUniqueNetIdRepl&, NewOwner);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPermissionChangedDelegate, const FUniqueNetIdRepl&, PlayerID, EUWPermissionLevel, NewLevel);

/**
 * UWOwnershipComponent - Tracks ownership and per-player permissions on an actor.
 * Attach to any placed building piece, vehicle, or interactable to enforce
 * who can view, interact, build upon, or destroy it.
 *
 * All mutations go through Server RPCs to ensure authoritative validation.
 * The OwnershipInfo struct is replicated as a whole for atomic client updates.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWOwnershipComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWOwnershipComponent();

	// ========== State ==========

	/** Full ownership/permission data (replicated) */
	UPROPERTY(ReplicatedUsing = OnRep_OwnershipInfo, BlueprintReadOnly, Category = "UW Building|Ownership")
	FUWOwnershipInfo OwnershipInfo;

	// ========== Queries ==========

	/** Get the owner's net ID */
	UFUNCTION(BlueprintPure, Category = "UW Building|Ownership")
	FUniqueNetIdRepl GetOwnerPlayerID() const;

	/** Check if a player has at least the required permission */
	UFUNCTION(BlueprintPure, Category = "UW Building|Ownership")
	bool HasPermission(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Required) const;

	/** Get the effective permission for a player (accounting for owner, overrides, public flag) */
	UFUNCTION(BlueprintPure, Category = "UW Building|Ownership")
	EUWPermissionLevel GetEffectivePermission(const FUniqueNetIdRepl& PlayerID) const;

	/** Check if a specific player is the owner */
	UFUNCTION(BlueprintPure, Category = "UW Building|Ownership")
	bool IsOwner(const FUniqueNetIdRepl& PlayerID) const;

	// ========== Control (call from any client, executed on server) ==========

	/** Set the owner of this actor. Only current owner or Admin can do this. */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Ownership")
	void SetOwnerPlayer(const FUniqueNetIdRepl& NewOwnerID);

	/** Grant a permission level to a specific player. Requires Admin. */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Ownership")
	void GrantPermission(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Level);

	/** Revoke a player's override (they revert to default permission). Requires Admin. */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Ownership")
	void RevokePermission(const FUniqueNetIdRepl& PlayerID);

	/** Set the default permission level for non-listed players. Requires Admin. */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Ownership")
	void SetDefaultPermission(EUWPermissionLevel Level);

	/** Set whether the object is publicly accessible. Requires Admin. */
	UFUNCTION(BlueprintCallable, Category = "UW Building|Ownership")
	void SetPublic(bool bPublic);

	// ========== Events ==========

	/** Fired when the owner changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Building|Ownership|Events")
	FUWOwnerChangedDelegate OnOwnerChanged;

	/** Fired when any player's permission is changed */
	UPROPERTY(BlueprintAssignable, Category = "UW Building|Ownership|Events")
	FUWPermissionChangedDelegate OnPermissionChanged;

	// ========== Blueprint Events ==========

	/** Blueprint hook: called when ownership changes */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Building|Ownership|Events", meta = (DisplayName = "On Owner Changed"))
	void K2_OnOwnerChanged(const FUniqueNetIdRepl& OldOwner, const FUniqueNetIdRepl& NewOwner);

	/** Blueprint hook: called when a permission changes */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Building|Ownership|Events", meta = (DisplayName = "On Permission Changed"))
	void K2_OnPermissionChanged(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel NewLevel);

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ========== Server RPCs ==========

	UFUNCTION(Server, Reliable)
	void ServerSetOwnerPlayer(const FUniqueNetIdRepl& NewOwnerID);

	UFUNCTION(Server, Reliable)
	void ServerGrantPermission(const FUniqueNetIdRepl& PlayerID, EUWPermissionLevel Level);

	UFUNCTION(Server, Reliable)
	void ServerRevokePermission(const FUniqueNetIdRepl& PlayerID);

	UFUNCTION(Server, Reliable)
	void ServerSetDefaultPermission(EUWPermissionLevel Level);

	UFUNCTION(Server, Reliable)
	void ServerSetPublic(bool bPublic);

	// ========== Replication Callbacks ==========

	UFUNCTION()
	void OnRep_OwnershipInfo();

private:
	/** Cached previous owner for delegate broadcasting on rep notify */
	FUniqueNetIdRepl PreviousOwnerID;

	/** Get the calling player's net ID from the component's owner actor */
	FUniqueNetIdRepl GetCallingPlayerID() const;
};
