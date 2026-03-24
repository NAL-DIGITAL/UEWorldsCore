// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Social/UWEmoteTypes.h"
#include "UWEmoteComponent.generated.h"

/**
 * UWEmoteComponent - Gives an actor the ability to play emotes.
 * Manages emote library, cooldowns, animation playback, and replication.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWSOCIAL_API UUWEmoteComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWEmoteComponent();

	// ========== Emote Library ==========

	/** All emote definitions available to this actor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Social|Emotes")
	TArray<FUWEmoteDefinition> EmoteLibrary;

	/** Currently playing emote state */
	UPROPERTY(BlueprintReadOnly, Category = "UW Social|Emotes", ReplicatedUsing = OnRep_EmoteState)
	FUWEmoteState CurrentEmoteState;

	// ========== Public API ==========

	/** Play an emote by ID */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Emotes")
	bool PlayEmote(FName EmoteID);

	/** Stop the currently playing emote */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Emotes")
	void StopEmote();

	/** Check if a specific emote can be played right now */
	UFUNCTION(BlueprintPure, Category = "UW Social|Emotes")
	bool CanPlayEmote(FName EmoteID) const;

	/** Check if any emote is currently playing */
	UFUNCTION(BlueprintPure, Category = "UW Social|Emotes")
	bool IsPlayingEmote() const;

	/** Get the definition for an emote by ID */
	UFUNCTION(BlueprintPure, Category = "UW Social|Emotes")
	bool GetEmoteDefinition(FName EmoteID, FUWEmoteDefinition& OutDefinition) const;

	/** Get all available (unlocked) emotes */
	UFUNCTION(BlueprintPure, Category = "UW Social|Emotes")
	TArray<FUWEmoteDefinition> GetAvailableEmotes() const;

	/** Unlock an emote */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Emotes")
	void UnlockEmote(FName EmoteID);

	/** Check if an emote is unlocked */
	UFUNCTION(BlueprintPure, Category = "UW Social|Emotes")
	bool IsEmoteUnlocked(FName EmoteID) const;

	/** Get emotes by category */
	UFUNCTION(BlueprintPure, Category = "UW Social|Emotes")
	TArray<FUWEmoteDefinition> GetEmotesByCategory(EUWEmoteCategory Category) const;

	// ========== Emote Wheel ==========

	/** Assigned emotes for the quick-select wheel (8 slots) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social|Emotes")
	TArray<FName> EmoteWheelSlots;

	/** Set an emote in a wheel slot */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Emotes")
	void SetEmoteWheelSlot(int32 SlotIndex, FName EmoteID);

	// ========== Events ==========

	/** Fired when an emote starts playing */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Emotes|Events")
	FUWOnEmoteStarted OnEmoteStarted;

	/** Fired when an emote stops playing */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Emotes|Events")
	FUWOnEmoteStopped OnEmoteStopped;

	/** Fired when a new emote is unlocked */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Emotes|Events")
	FUWOnEmoteUnlocked OnEmoteUnlocked;

	/** Fired when a paired emote request is received from another player (for UI prompt) */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Emotes|Events")
	FUWOnEmoteRequestReceived OnEmoteRequestReceived;

	/** Fired when a paired emote begins with a partner */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Emotes|Events")
	FUWOnPairedEmoteStarted OnPairedEmoteStarted;

	/** Fired when a group emote begins with participants */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Emotes|Events")
	FUWOnGroupEmoteStarted OnGroupEmoteStarted;

	/** Called when an emote starts playing (Blueprint override) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Social|Emotes|Events", meta = (DisplayName = "On Emote Started"))
	void K2_OnEmoteStarted(FName EmoteID);

	/** Called when an emote stops playing (Blueprint override) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Social|Emotes|Events", meta = (DisplayName = "On Emote Stopped"))
	void K2_OnEmoteStopped(FName EmoteID);

	// ========== Paired / Group Emote API ==========

	/**
	 * Request a paired emote. Broadcasts to nearby players within ProximityRadius.
	 * Sets bIsWaitingForPartner and starts a timeout timer.
	 * @return true if the request was initiated (emote is valid and paired type)
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Emotes|Paired")
	bool RequestPairedEmote(FName EmoteID);

	/**
	 * Accept an incoming paired emote request from another player.
	 * Validates range, then starts synced playback — requester plays main montage,
	 * accepter plays PartnerMontage. Both actors face each other.
	 * @return true if accepted and emote started
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Emotes|Paired")
	bool AcceptEmoteRequest(AActor* Requester, FName EmoteID);

	/**
	 * Start a group emote. Finds all willing participants in ProximityRadius.
	 * If >= RequiredParticipants: starts synced playback for all.
	 * @return true if enough participants found and emote started
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Emotes|Group")
	bool StartGroupEmote(FName EmoteID);

	/**
	 * Check if the current location satisfies the context tags for a contextual emote.
	 * Queries overlapping actors/volumes for matching tags.
	 * @return true if context requirements are met (or emote has no context requirements)
	 */
	UFUNCTION(BlueprintPure, Category = "UW Emotes|Context")
	bool CheckEmoteContext(FName EmoteID) const;

	/** Cancel a pending paired emote request (e.g. no partner found before timeout) */
	UFUNCTION(BlueprintCallable, Category = "UW Emotes|Paired")
	void CancelEmoteRequest();

	/** Whether this component is currently waiting for a partner to accept */
	UFUNCTION(BlueprintPure, Category = "UW Emotes|Paired")
	bool IsWaitingForPartner() const { return bIsWaitingForPartner; }

	/** Get the current emote partners */
	UFUNCTION(BlueprintPure, Category = "UW Emotes|Paired")
	TArray<AActor*> GetEmotePartners() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ========== Server RPCs ==========

	UFUNCTION(Server, Reliable)
	void ServerPlayEmote(FName EmoteID);

	UFUNCTION(Server, Reliable)
	void ServerStopEmote();

	// ========== Paired / Group Server RPCs ==========

	/** Client requests a paired emote — server validates and broadcasts to nearby actors */
	UFUNCTION(Server, Reliable)
	void ServerRequestPairedEmote(FName EmoteID);

	/** Client accepts a paired emote request — server validates and starts synced playback */
	UFUNCTION(Server, Reliable)
	void ServerAcceptEmoteRequest(AActor* Requester, FName EmoteID);

	/** Client requests a group emote — server gathers participants and starts */
	UFUNCTION(Server, Reliable)
	void ServerStartGroupEmote(FName EmoteID);

	// ========== Multicast RPCs ==========

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayEmoteCosmetic(FName EmoteID);

	/** Play a synced emote on all clients for the given participants */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlaySyncedEmote(FName EmoteID, const TArray<AActor*>& Participants);

	/** Notify all clients of an incoming paired emote request (for UI prompts) */
	UFUNCTION(Client, Reliable)
	void ClientReceiveEmoteRequest(AActor* Requester, FName EmoteID);

	// ========== Replication Callbacks ==========

	UFUNCTION()
	void OnRep_EmoteState();

	// ========== Internal ==========

	/** Set of unlocked emote IDs */
	UPROPERTY()
	TSet<FName> UnlockedEmotes;

	/** Cooldown end times per emote ID */
	TMap<FName, float> EmoteCooldowns;

	/** Timer handle for emote duration */
	FTimerHandle EmoteDurationHandle;

	/** Find emote definition by ID in the library */
	const FUWEmoteDefinition* FindEmoteDefinition(FName EmoteID) const;

	/** Start the animation and sound for an emote */
	void PlayEmoteCosmetic(const FUWEmoteDefinition& Emote);

	/** Stop the animation and sound */
	void StopEmoteCosmetic();

	/** Called when emote duration expires */
	void OnEmoteDurationExpired();

	/** Check if cooldown has expired for an emote */
	bool IsCooldownExpired(FName EmoteID) const;

	/** Set cooldown for an emote */
	void SetCooldown(FName EmoteID, float CooldownSeconds);

	// ========== Paired / Group Internal State ==========

	/** Emote ID of the pending paired emote request (waiting for partner) */
	UPROPERTY()
	FName PendingEmoteRequest;

	/** Current partners in an active paired/group emote */
	TArray<TWeakObjectPtr<AActor>> EmotePartners;

	/** True while waiting for a partner to accept a paired emote */
	bool bIsWaitingForPartner = false;

	/** Timer handle for paired emote request timeout */
	FTimerHandle PendingRequestTimerHandle;

	/** Called when the paired emote request times out with no partner */
	void OnPairedEmoteRequestTimeout();

	/**
	 * Find all UWEmoteComponent owners within a radius that are willing to join.
	 * For group emotes with bAutoJoin, all non-busy actors within range are included.
	 * @return Array of actors with UWEmoteComponents within range
	 */
	TArray<AActor*> FindNearbyEmoteActors(float Radius) const;

	/** Make two actors face each other by adjusting their rotation */
	static void FaceActorsTowardEachOther(AActor* A, AActor* B);

	/** Play a specific montage on an actor's skeletal mesh */
	static void PlayMontageOnActor(AActor* Actor, UAnimMontage* Montage);
};
