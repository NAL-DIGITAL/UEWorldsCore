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
class UEWORLDSGAMEPLAY_API UUWEmoteComponent : public UActorComponent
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

	/** Called when an emote starts playing (Blueprint override) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Social|Emotes|Events", meta = (DisplayName = "On Emote Started"))
	void K2_OnEmoteStarted(FName EmoteID);

	/** Called when an emote stops playing (Blueprint override) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Social|Emotes|Events", meta = (DisplayName = "On Emote Stopped"))
	void K2_OnEmoteStopped(FName EmoteID);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ========== Server RPCs ==========

	UFUNCTION(Server, Reliable)
	void ServerPlayEmote(FName EmoteID);

	UFUNCTION(Server, Reliable)
	void ServerStopEmote();

	// ========== Multicast RPCs ==========

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayEmoteCosmetic(FName EmoteID);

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
};
