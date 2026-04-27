// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWGameplayMessageSubsystem.generated.h"

/**
 * Generic gameplay message payload.
 * Used for Blueprint-accessible messaging and as a base for typed C++ messages.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWGameplayMessage
{
	GENERATED_BODY()

	/** Channel this message was broadcast on */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Message")
	FGameplayTag Channel;

	/** Source actor (who sent this message) */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Message")
	AActor* Source = nullptr;

	/** Target actor (who is this about, if any) */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Message")
	AActor* Target = nullptr;

	/** Numeric value */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Message")
	float Value = 0.0f;

	/** Integer value (score, count, etc.) */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Message")
	int32 IntValue = 0;

	/** Boolean flag */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Message")
	bool bFlag = false;

	/** World location context */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Message")
	FVector Location = FVector::ZeroVector;

	/** Additional context tags */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Message")
	FGameplayTagContainer ContextTags;

	/** Key-value payload for extensibility */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Message")
	TMap<FName, FString> Metadata;
};

/** Delegate for message listeners */
DECLARE_DYNAMIC_DELEGATE_TwoParams(FUWMessageListenerDelegate, FGameplayTag, Channel, const FUWGameplayMessage&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWMessageMulticastDelegate, FGameplayTag, Channel, const FUWGameplayMessage&, Message);

/** Handle returned when registering a listener. Used to unregister. */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWMessageListenerHandle
{
	GENERATED_BODY()

	FUWMessageListenerHandle() = default;
	explicit FUWMessageListenerHandle(int32 InId) : Id(InId) {}

	bool IsValid() const { return Id != INDEX_NONE; }
	void Reset() { Id = INDEX_NONE; }

	bool operator==(const FUWMessageListenerHandle& Other) const { return Id == Other.Id; }
	bool operator!=(const FUWMessageListenerHandle& Other) const { return Id != Other.Id; }

private:
	int32 Id = INDEX_NONE;
	friend class UUWGameplayMessageSubsystem;
};

/**
 * UUWGameplayMessageSubsystem — Channel-based gameplay message router.
 *
 * Replaces the old FUWEventPayload/BroadcastEvent system on UUWSubsystem.
 * Uses GameplayTags as channel identifiers with hierarchical matching:
 *   - Listen on UW.Message.Kill → receives UW.Message.Kill.Headshot too
 *   - Broadcast on UW.Message.Kill.Headshot → reaches both specific and parent listeners
 *
 * Designed for GFP extensibility: GameFeatureActions can register new channels
 * and listeners without modifying core code.
 */
UCLASS()
class UEWORLDSCORE_API UUWGameplayMessageSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Get subsystem from world context */
	UFUNCTION(BlueprintPure, Category = "UW|Messages", meta = (WorldContext = "WorldContextObject"))
	static UUWGameplayMessageSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// ========== Broadcasting ==========

	/**
	 * Broadcast a message on a channel.
	 * All listeners on this channel AND parent channels will receive it.
	 * E.g., broadcasting on UW.Message.Kill.Headshot notifies listeners on:
	 *   UW.Message.Kill.Headshot, UW.Message.Kill, UW.Message
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Messages")
	void BroadcastMessage(FGameplayTag Channel, const FUWGameplayMessage& Message);

	// ========== Listening ==========

	/**
	 * Register a listener for a specific channel (Blueprint).
	 * Returns a handle that must be used to unregister.
	 * Listeners on parent tags receive messages from child tags.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Messages")
	FUWMessageListenerHandle ListenForMessage(FGameplayTag Channel, FUWMessageListenerDelegate Callback);

	/**
	 * Register a C++ listener (lambda/function).
	 * Returns a handle for unregistration.
	 */
	FUWMessageListenerHandle ListenForMessage(FGameplayTag Channel, TFunction<void(FGameplayTag, const FUWGameplayMessage&)> Callback);

	/** Stop listening for messages */
	UFUNCTION(BlueprintCallable, Category = "UW|Messages")
	void StopListening(FUWMessageListenerHandle Handle);

	/** Stop all listeners bound to a specific UObject (cleanup helper) */
	UFUNCTION(BlueprintCallable, Category = "UW|Messages")
	void StopListeningForObject(const UObject* Object);

	// ========== Queries ==========

	/** Get all channels that currently have listeners */
	UFUNCTION(BlueprintPure, Category = "UW|Messages")
	TArray<FGameplayTag> GetActiveChannels() const;

	/** Check if any listeners exist for a channel */
	UFUNCTION(BlueprintPure, Category = "UW|Messages")
	bool HasListeners(FGameplayTag Channel) const;

private:
	struct FListenerEntry
	{
		int32 Id = INDEX_NONE;
		FGameplayTag Channel;
		TFunction<void(FGameplayTag, const FUWGameplayMessage&)> Callback;
		TWeakObjectPtr<const UObject> BoundObject; // For cleanup
	};

	/** Listeners grouped by channel tag for O(1) channel lookup.
	 *  Key = listener's channel tag. Value = array of listeners on that exact channel.
	 *  During broadcast, we look up the broadcast channel and its parent tags. */
	TMap<FGameplayTag, TArray<FListenerEntry>> ChannelListeners;

	/** Flat index: listener ID → channel tag, for efficient removal by handle */
	TMap<int32, FGameplayTag> ListenerIdToChannel;

	/** Next unique listener ID */
	int32 NextListenerId = 0;

	/** Guard against re-entrant broadcasts */
	bool bIsBroadcasting = false;

	/** Listeners queued for removal during broadcast */
	TArray<int32> PendingRemovals;

	/** Listeners queued for addition during broadcast */
	TArray<FListenerEntry> PendingAdds;

	/** Process deferred removals after broadcast completes */
	void ProcessPendingRemovals();

	/** Process deferred additions after broadcast completes */
	void ProcessPendingAdds();
};
