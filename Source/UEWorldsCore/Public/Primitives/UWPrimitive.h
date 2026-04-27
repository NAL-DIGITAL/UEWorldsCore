// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "GameplayTagAssetInterface.h"
#include "GameFramework/OnlineReplStructs.h"
#include "Network/UWOrphanPolicy.h"
#include "Core/UWScriptableTarget.h"
#include "UWPrimitive.generated.h"

class UUWSubsystem;
class UUWCondition;

UENUM(BlueprintType)
enum class EUWPrimitiveState : uint8
{
	Inactive,
	Active,
	Disabled
};

USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWSignalPayload
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite)
	FName SignalName;

	UPROPERTY(BlueprintReadWrite)
	float Value = 0.0f;

	UPROPERTY(BlueprintReadWrite)
	FVector Location = FVector::ZeroVector;

	/** Related actor. May be null if the actor was destroyed between signal creation
	 *  and delivery. Always check IsValid(RelatedActor) before dereferencing. */
	UPROPERTY(BlueprintReadWrite)
	TObjectPtr<AActor> RelatedActor = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bBoolValue = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer Tags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FName, float> CustomFloats;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FName, FString> CustomStrings;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPrimitiveStateChangedDelegate, AUWPrimitive*, Primitive, EUWPrimitiveState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWPrimitiveSignalDelegate, AUWPrimitive*, Sender, FName, SignalName, const FUWSignalPayload&, Payload);

/** Delegate for cross-module trust checking (bound by UWSocial, consumed by UEWorldsCore).
 *  Returns true if the player meets the required trust rank. */
DECLARE_DELEGATE_RetVal_TwoParams(bool, FUWTrustCheckDelegate, const FUniqueNetIdRepl& /*PlayerID*/, int32 /*RequiredRank*/);

/**
 * UWPrimitive - Base class for all UE Worlds primitives.
 * Primitives are the building blocks of world design.
 */
UCLASS(Abstract, Blueprintable)
class UEWORLDSCORE_API AUWPrimitive : public AActor, public IGameplayTagAssetInterface, public IUWScriptableTarget
{
	GENERATED_BODY()

public:
	AUWPrimitive();

	// ========== Identity ==========

	/** Unique identifier for this primitive.
	 *  Replicated with COND_InitialOnly — set once at spawn, immutable thereafter.
	 *  Auto-generated in BeginPlay if left as NAME_None. */
	UPROPERTY(EditAnywhere, Replicated, BlueprintReadOnly, Category = "UW Primitive|Identity")
	FName PrimitiveID;

	/** Display name for UI */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Primitive|Identity")
	FText DisplayName;

	/** Tags for categorization and filtering */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Primitive|Identity")
	FGameplayTagContainer PrimitiveTags;

	/** Get the primitive ID */
	UFUNCTION(BlueprintPure, Category = "UW Primitive")
	FName GetPrimitiveID() const { return PrimitiveID; }

	// ========== IGameplayTagAssetInterface ==========
	virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override { TagContainer = PrimitiveTags; }

	// ========== State ==========

	/** Current state of the primitive */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentState, BlueprintReadOnly, Category = "UW Primitive|State")
	EUWPrimitiveState CurrentState;

	/** Player who originally spawned this primitive (immutable after spawn) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Primitive|Authority")
	FUniqueNetIdRepl OwningPlayerId;

	/** Player currently controlling this primitive (mutable — can be transferred) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW Primitive|Authority")
	FUniqueNetIdRepl AuthorityPlayerId;

	/** What happens when authority owner disconnects in Shared mode */
	UPROPERTY(EditDefaultsOnly, Replicated, BlueprintReadOnly, Category = "UW Primitive|Authority")
	EUWOrphanPolicy OrphanPolicy = EUWOrphanPolicy::KeepAndMigrate;

	/** Is the primitive active? */
	UFUNCTION(BlueprintPure, Category = "UW Primitive|State")
	bool IsActive() const { return CurrentState == EUWPrimitiveState::Active; }

	/** Is the primitive disabled? */
	UFUNCTION(BlueprintPure, Category = "UW Primitive|State")
	bool IsDisabled() const { return CurrentState == EUWPrimitiveState::Disabled; }

	// ========== Lifecycle ==========

	/** Activate the primitive */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Lifecycle")
	virtual void Activate();

	/** Deactivate the primitive */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Lifecycle")
	virtual void Deactivate();

	/** Reset the primitive to initial state */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Lifecycle")
	virtual void Reset();

	/** Disable the primitive (cannot be activated) */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Lifecycle")
	virtual void Disable();

	// ========== Events ==========

	/** Called when state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Primitive|Events")
	FUWPrimitiveStateChangedDelegate OnStateChanged;

	/** Called when a signal is received */
	UPROPERTY(BlueprintAssignable, Category = "UW Primitive|Events")
	FUWPrimitiveSignalDelegate OnSignalReceived;

	// ========== Connections ==========

	/** Connected primitives that receive signals from this one.
	 *  Replicated with push-based dirty marking — only replicates when actually modified.
	 *  Connections can change at runtime via Lua uw.connect() or HTTP API,
	 *  so late-joining clients must receive the current state.
	 *  Uses raw object pointers (not TSoftObjectPtr) because TSoftObjectPtr does not
	 *  replicate. Signal routing is server-authoritative.
	 *
	 *  IMPORTANT: Use AddConnection / RemoveConnection / ClearConnections to modify this
	 *  array — they handle push-model dirty marking for efficient replication.
	 *  Direct writes bypass dirty marking and cause unnecessary bandwidth usage. */
	UPROPERTY(EditAnywhere, Replicated, BlueprintReadOnly, Category = "UW Primitive|Connections")
	TArray<TObjectPtr<AUWPrimitive>> ConnectedPrimitives;

	/** Add a connection to another primitive. Marks replication dirty.
	 *  @return true if the connection was added (false if already exists or Target is null). */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Connections")
	bool AddConnection(AUWPrimitive* Target);

	/** Remove a connection to another primitive. Marks replication dirty.
	 *  @return true if the connection was found and removed. */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Connections")
	bool RemoveConnection(AUWPrimitive* Target);

	/** Check if a connection to the given primitive exists. */
	UFUNCTION(BlueprintPure, Category = "UW Primitive|Connections")
	bool HasConnection(AUWPrimitive* Target) const;

	/** Remove all connections. Marks replication dirty. */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Connections")
	void ClearConnections();

	/** Maximum number of connections per primitive. 0 = unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Primitive|Connections", meta = (ClampMin = "0"))
	int32 MaxConnections = 64;

	/** Get the number of connections. */
	UFUNCTION(BlueprintPure, Category = "UW Primitive|Connections")
	int32 GetConnectionCount() const { return ConnectedPrimitives.Num(); }

	/** Get read-only access to the connected primitives array. */
	const TArray<TObjectPtr<AUWPrimitive>>& GetConnectedPrimitives() const { return ConnectedPrimitives; }

	/** Signal channels this primitive listens to (tag-based, via UUWSignalBus).
	 *  Auto-subscribes on BeginPlay, auto-unsubscribes on EndPlay.
	 *  Hierarchical: subscribing to UW.Signal.Zone receives UW.Signal.Zone.RoomA.
	 *  Replicated with COND_InitialOnly — channels are configured at level load. */
	UPROPERTY(EditAnywhere, Replicated, BlueprintReadWrite, Category = "UW Primitive|Signals")
	FGameplayTagContainer SignalChannels;

	/** Send a signal to all connected primitives */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Signals")
	void SendSignal(FName SignalName, const FUWSignalPayload& Payload);

	/** Broadcast a signal on a tag channel via UUWSignalBus. */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Signals")
	void BroadcastOnChannel(FGameplayTag Channel, const FUWSignalPayload& Payload);

	/** Receive a signal from another primitive */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Signals")
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload);

	// ========== Conditions ==========

	/** Conditions that must ALL be true for this primitive to process signals.
	 *  If empty, signals are always processed (no gating). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Instanced, Category = "UW Primitive|Conditions")
	TArray<TObjectPtr<UUWCondition>> ActiveConditions;

	/** Check if all active conditions are met for the given context actor. */
	UFUNCTION(BlueprintCallable, Category = "UW Primitive|Conditions")
	bool AreConditionsMet(AActor* Context) const;

	// ========== Trust-Gated Spawning ==========

	/** Minimum trust rank required to spawn this primitive in multiplayer.
	 *  0 = no restriction (anyone can spawn). Higher = more trusted players only.
	 *  Only enforced in multiplayer sessions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Primitive|Trust", meta = (ClampMin = "0", ClampMax = "10"))
	int32 MinTrustRank = 0;

	/** Check if a player meets the trust requirement to spawn this primitive type.
	 *  Always returns true in standalone (single-player) or if MinTrustRank == 0.
	 *  Requires UWSocial module to bind OnTrustCheck delegate for actual enforcement. */
	UFUNCTION(BlueprintPure, Category = "UW Primitive|Trust")
	static bool CanPlayerSpawnPrimitive(const UWorld* World, const FUniqueNetIdRepl& PlayerID, TSubclassOf<AUWPrimitive> PrimitiveClass);

	/** Static delegate for cross-module trust checking.
	 *  UWSocial binds this on module startup; UEWorldsCore consumes it. */
	static FUWTrustCheckDelegate OnTrustCheck;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Called when state changes on client */
	UFUNCTION()
	virtual void OnRep_CurrentState();

	/** Blueprint event for activation */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Primitive|Events", meta = (DisplayName = "On Activated"))
	void K2_OnActivated();

	/** Blueprint event for deactivation */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Primitive|Events", meta = (DisplayName = "On Deactivated"))
	void K2_OnDeactivated();

	/** Blueprint event for reset */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Primitive|Events", meta = (DisplayName = "On Primitive Reset"))
	void K2_OnPrimitiveReset();

	/** Blueprint event for signal received */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Primitive|Events", meta = (DisplayName = "On Signal Received"))
	void K2_OnSignalReceived(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload);

	// ========== Server RPCs for multiplayer authority ==========
	// Clients call the public API (Activate, SendSignal, etc.) which auto-routes
	// to the server via these RPCs when HasAuthority() is false.

	/** Validate that the calling client has authority to modify this primitive.
	 *  Checks OwningPlayerId / AuthorityPlayerId against the RPC caller.
	 *  If neither is set, allows all operations (backward compatible). */
	bool ValidateCallerAuthority() const;

	UFUNCTION(Server, Reliable)
	void ServerActivate();

	UFUNCTION(Server, Reliable)
	void ServerDeactivate();

	UFUNCTION(Server, Reliable)
	void ServerReset();

	UFUNCTION(Server, Reliable)
	void ServerDisable();

	UFUNCTION(Server, Reliable)
	void ServerSendSignal(FName SignalName, float Value, bool bBoolValue, FVector Location,
		AActor* RelatedActor, FGameplayTagContainer SignalTags,
		const TArray<FName>& CustomFloatKeys, const TArray<float>& CustomFloatValues,
		const TArray<FName>& CustomStringKeys, const TArray<FString>& CustomStringValues);

	UFUNCTION(Server, Reliable)
	void ServerAddConnection(AUWPrimitive* Target);

	UFUNCTION(Server, Reliable)
	void ServerRemoveConnection(AUWPrimitive* Target);

private:
	/** Cached reference to UWSubsystem */
	UPROPERTY()
	TObjectPtr<UUWSubsystem> CachedSubsystem;

	UUWSubsystem* GetSubsystem();
};
