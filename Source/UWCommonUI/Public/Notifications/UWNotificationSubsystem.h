// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Notifications/UWNotificationTypes.h"
#include "UWNotificationSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnNotificationPushed, const FUWNotification&, Notification);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnNotificationExpired, const FUWNotification&, Notification);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnNotificationChannelCleared, EUWNotificationChannel, Channel);

/**
 * UUWNotificationSubsystem — unified notification routing and lifecycle management.
 *
 * Central hub that receives notifications from any game system (combat, quests,
 * economy, etc.), manages per-channel queues with configurable stacking limits,
 * and broadcasts delegates so UI widgets can react without polling.
 *
 * Usage:
 *   UUWNotificationSubsystem* NS = UUWNotificationSubsystem::Get(GetWorld());
 *   NS->PushSimple(EUWNotificationChannel::System, NSLOCTEXT("", "K", "Title"),
 *                  NSLOCTEXT("", "K", "Body"), EUWNotificationPriority::Normal);
 */
UCLASS()
class UWCOMMONUI_API UUWNotificationSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:

	// ========== Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ========== Static Accessor ==========

	/** Convenience accessor — returns nullptr if the world has no subsystem. */
	UFUNCTION(BlueprintPure, Category = "UW Notifications", meta = (WorldContext = "WorldContextObject"))
	static UUWNotificationSubsystem* Get(const UObject* WorldContextObject);

	// ========== Push API ==========

	/** Push a fully configured notification. */
	UFUNCTION(BlueprintCallable, Category = "UW Notifications")
	void PushNotification(const FUWNotification& Notification);

	/** Push a simple notification with minimal parameters. */
	UFUNCTION(BlueprintCallable, Category = "UW Notifications")
	void PushSimple(EUWNotificationChannel Channel, const FText& Title, const FText& Message,
	                EUWNotificationPriority Priority = EUWNotificationPriority::Normal);

	/** Push a kill-feed notification with killer/victim names and weapon tag. */
	UFUNCTION(BlueprintCallable, Category = "UW Notifications|Kill")
	void PushKillFeed(const FText& KillerName, const FText& VictimName, FGameplayTag WeaponTag);

	/** Push an achievement notification with name, description, and optional icon. */
	UFUNCTION(BlueprintCallable, Category = "UW Notifications|Achievement")
	void PushAchievement(const FText& AchievementName, const FText& Description,
	                     TSoftObjectPtr<UTexture2D> Icon = nullptr);

	/** Push a match event notification (round start, overtime, etc.). */
	UFUNCTION(BlueprintCallable, Category = "UW Notifications|Match")
	void PushMatchEvent(const FText& EventText,
	                    EUWNotificationPriority Priority = EUWNotificationPriority::High);

	// ========== Channel Management ==========

	/** Override the configuration for a specific channel. */
	UFUNCTION(BlueprintCallable, Category = "UW Notifications|Config")
	void SetChannelConfig(EUWNotificationChannel Channel, const FUWNotificationChannelConfig& Config);

	/** Get the current configuration for a channel. */
	UFUNCTION(BlueprintPure, Category = "UW Notifications|Config")
	FUWNotificationChannelConfig GetChannelConfig(EUWNotificationChannel Channel) const;

	/** Enable or disable a channel. Disabled channels silently discard incoming notifications. */
	UFUNCTION(BlueprintCallable, Category = "UW Notifications|Config")
	void EnableChannel(EUWNotificationChannel Channel, bool bEnabled);

	/** Check whether a channel is currently enabled. */
	UFUNCTION(BlueprintPure, Category = "UW Notifications|Config")
	bool IsChannelEnabled(EUWNotificationChannel Channel) const;

	// ========== Queue Queries ==========

	/** Get all currently active (visible) notifications on a given channel. */
	UFUNCTION(BlueprintPure, Category = "UW Notifications|Query")
	TArray<FUWNotification> GetActiveNotifications(EUWNotificationChannel Channel) const;

	/** Clear all notifications on a specific channel. */
	UFUNCTION(BlueprintCallable, Category = "UW Notifications|Queue")
	void ClearChannel(EUWNotificationChannel Channel);

	/** Clear all notifications on every channel. */
	UFUNCTION(BlueprintCallable, Category = "UW Notifications|Queue")
	void ClearAll();

	// ========== Delegates ==========

	/** Broadcast when a new notification is pushed (after stacking enforcement). */
	UPROPERTY(BlueprintAssignable, Category = "UW Notifications|Events")
	FUWOnNotificationPushed OnNotificationPushed;

	/** Broadcast when a notification expires due to its duration elapsing. */
	UPROPERTY(BlueprintAssignable, Category = "UW Notifications|Events")
	FUWOnNotificationExpired OnNotificationExpired;

	/** Broadcast when a channel is explicitly cleared via ClearChannel or ClearAll. */
	UPROPERTY(BlueprintAssignable, Category = "UW Notifications|Events")
	FUWOnNotificationChannelCleared OnNotificationCleared;

private:

	/** Internal entry that tracks remaining display time alongside the notification payload. */
	struct FActiveNotification
	{
		FUWNotification Notification;
		float RemainingTime;

		FActiveNotification() : RemainingTime(0.0f) {}
		FActiveNotification(const FUWNotification& InNotification, float InDuration)
			: Notification(InNotification), RemainingTime(InDuration) {}
	};

	/** Per-channel queues of active notifications. */
	TMap<EUWNotificationChannel, TArray<FActiveNotification>> NotificationQueues;

	/** Per-channel configuration. */
	TMap<EUWNotificationChannel, FUWNotificationChannelConfig> ChannelConfigs;

	/** Register default configs for all channels. */
	void InitializeDefaultChannelConfigs();

	/** Resolve the effective duration for a notification (notification override or channel default). */
	float GetEffectiveDuration(const FUWNotification& Notification) const;

	/** Enforce max stack count for a channel, evicting lowest-priority / oldest entries. */
	void EnforceStackLimit(EUWNotificationChannel Channel);
};
