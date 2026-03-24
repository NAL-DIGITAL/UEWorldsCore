// Copyright NALWorlds Team. All Rights Reserved.

#include "Notifications/UWNotificationSubsystem.h"
#include "UWCommonUI.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWNotificationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	InitializeDefaultChannelConfigs();

	UE_LOG(LogUWCommonUI, Log, TEXT("UWNotificationSubsystem initialized with %d channel configs."),
	       ChannelConfigs.Num());
}

void UUWNotificationSubsystem::Deinitialize()
{
	NotificationQueues.Empty();
	ChannelConfigs.Empty();

	UE_LOG(LogUWCommonUI, Log, TEXT("UWNotificationSubsystem deinitialized."));
	Super::Deinitialize();
}

TStatId UUWNotificationSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWNotificationSubsystem, STATGROUP_Tickables);
}

// ============================================================================
// Tick — expire old notifications
// ============================================================================

void UUWNotificationSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	for (auto& Pair : NotificationQueues)
	{
		TArray<FActiveNotification>& Queue = Pair.Value;

		for (int32 i = Queue.Num() - 1; i >= 0; --i)
		{
			Queue[i].RemainingTime -= DeltaTime;
			if (Queue[i].RemainingTime <= 0.0f)
			{
				FUWNotification Expired = Queue[i].Notification;
				Queue.RemoveAt(i);
				OnNotificationExpired.Broadcast(Expired);
			}
		}
	}
}

// ============================================================================
// Static Accessor
// ============================================================================

UUWNotificationSubsystem* UUWNotificationSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	return World->GetSubsystem<UUWNotificationSubsystem>();
}

// ============================================================================
// Push API
// ============================================================================

void UUWNotificationSubsystem::PushNotification(const FUWNotification& Notification)
{
	const FUWNotificationChannelConfig* Config = ChannelConfigs.Find(Notification.Channel);
	if (Config && !Config->bEnabled)
	{
		UE_LOG(LogUWCommonUI, Verbose, TEXT("Notification discarded — channel %d is disabled."),
		       static_cast<int32>(Notification.Channel));
		return;
	}

	// Build the active entry with resolved duration
	const float EffectiveDuration = GetEffectiveDuration(Notification);
	FActiveNotification Active(Notification, EffectiveDuration);

	// Apply channel defaults to display mode if the notification uses Toast (the struct default)
	// and the channel has a different default
	if (Config && Notification.DisplayMode == EUWNotificationDisplay::Toast
	    && Config->DefaultDisplayMode != EUWNotificationDisplay::Toast)
	{
		Active.Notification.DisplayMode = Config->DefaultDisplayMode;
	}

	TArray<FActiveNotification>& Queue = NotificationQueues.FindOrAdd(Notification.Channel);
	Queue.Add(MoveTemp(Active));

	// Enforce stacking limit
	EnforceStackLimit(Notification.Channel);

	OnNotificationPushed.Broadcast(Notification);

	UE_LOG(LogUWCommonUI, Verbose, TEXT("Notification pushed: [%s] %s (%.1fs)"),
	       *UEnum::GetValueAsString(Notification.Channel),
	       *Notification.Title.ToString(),
	       EffectiveDuration);
}

void UUWNotificationSubsystem::PushSimple(EUWNotificationChannel Channel, const FText& Title,
                                          const FText& Message, EUWNotificationPriority Priority)
{
	FUWNotification Notification;
	Notification.Channel = Channel;
	Notification.Title = Title;
	Notification.Message = Message;
	Notification.Priority = Priority;
	// Duration 0 = resolved from channel default in PushNotification
	PushNotification(Notification);
}

void UUWNotificationSubsystem::PushKillFeed(const FText& KillerName, const FText& VictimName,
                                            FGameplayTag WeaponTag)
{
	FUWNotification Notification;
	Notification.Channel = EUWNotificationChannel::Kill;
	Notification.Priority = EUWNotificationPriority::Normal;
	Notification.DisplayMode = EUWNotificationDisplay::KillFeed;
	Notification.Title = KillerName;
	Notification.Message = VictimName;

	if (WeaponTag.IsValid())
	{
		Notification.RelatedTags.AddTag(WeaponTag);
		Notification.CustomData.Add(FName(TEXT("WeaponTag")), WeaponTag.ToString());
	}

	Notification.CustomData.Add(FName(TEXT("KillerName")), KillerName.ToString());
	Notification.CustomData.Add(FName(TEXT("VictimName")), VictimName.ToString());

	PushNotification(Notification);
}

void UUWNotificationSubsystem::PushAchievement(const FText& AchievementName, const FText& Description,
                                               TSoftObjectPtr<UTexture2D> Icon)
{
	FUWNotification Notification;
	Notification.Channel = EUWNotificationChannel::Achievement;
	Notification.Priority = EUWNotificationPriority::High;
	Notification.DisplayMode = EUWNotificationDisplay::Banner;
	Notification.Title = AchievementName;
	Notification.Message = Description;
	Notification.Icon = Icon;
	PushNotification(Notification);
}

void UUWNotificationSubsystem::PushMatchEvent(const FText& EventText, EUWNotificationPriority Priority)
{
	FUWNotification Notification;
	Notification.Channel = EUWNotificationChannel::Match;
	Notification.Priority = Priority;
	Notification.DisplayMode = EUWNotificationDisplay::CenterScreen;
	Notification.Title = EventText;
	PushNotification(Notification);
}

// ============================================================================
// Channel Management
// ============================================================================

void UUWNotificationSubsystem::SetChannelConfig(EUWNotificationChannel Channel,
                                                const FUWNotificationChannelConfig& Config)
{
	FUWNotificationChannelConfig StoredConfig = Config;
	StoredConfig.Channel = Channel; // Ensure channel field matches the key
	ChannelConfigs.Add(Channel, StoredConfig);
}

FUWNotificationChannelConfig UUWNotificationSubsystem::GetChannelConfig(EUWNotificationChannel Channel) const
{
	if (const FUWNotificationChannelConfig* Found = ChannelConfigs.Find(Channel))
	{
		return *Found;
	}

	// Return a sensible default if the channel was never configured
	FUWNotificationChannelConfig Default;
	Default.Channel = Channel;
	return Default;
}

void UUWNotificationSubsystem::EnableChannel(EUWNotificationChannel Channel, bool bEnabled)
{
	FUWNotificationChannelConfig& Config = ChannelConfigs.FindOrAdd(Channel);
	Config.Channel = Channel;
	Config.bEnabled = bEnabled;

	if (!bEnabled)
	{
		UE_LOG(LogUWCommonUI, Log, TEXT("Notification channel %s disabled."),
		       *UEnum::GetValueAsString(Channel));
	}
}

bool UUWNotificationSubsystem::IsChannelEnabled(EUWNotificationChannel Channel) const
{
	if (const FUWNotificationChannelConfig* Found = ChannelConfigs.Find(Channel))
	{
		return Found->bEnabled;
	}
	return true; // Unknown channels default to enabled
}

// ============================================================================
// Queue Queries
// ============================================================================

TArray<FUWNotification> UUWNotificationSubsystem::GetActiveNotifications(EUWNotificationChannel Channel) const
{
	TArray<FUWNotification> Result;
	if (const TArray<FActiveNotification>* Queue = NotificationQueues.Find(Channel))
	{
		Result.Reserve(Queue->Num());
		for (const FActiveNotification& Active : *Queue)
		{
			Result.Add(Active.Notification);
		}
	}
	return Result;
}

void UUWNotificationSubsystem::ClearChannel(EUWNotificationChannel Channel)
{
	if (TArray<FActiveNotification>* Queue = NotificationQueues.Find(Channel))
	{
		Queue->Empty();
	}
	OnNotificationCleared.Broadcast(Channel);
}

void UUWNotificationSubsystem::ClearAll()
{
	for (auto& Pair : NotificationQueues)
	{
		Pair.Value.Empty();
		OnNotificationCleared.Broadcast(Pair.Key);
	}
}

// ============================================================================
// Internal Helpers
// ============================================================================

void UUWNotificationSubsystem::InitializeDefaultChannelConfigs()
{
	auto AddConfig = [this](EUWNotificationChannel Channel, float Duration, int32 MaxStack,
	                        EUWNotificationDisplay Display, EUWNotificationPriority Priority)
	{
		FUWNotificationChannelConfig Config;
		Config.Channel = Channel;
		Config.DefaultDuration = Duration;
		Config.MaxStackCount = MaxStack;
		Config.DefaultDisplayMode = Display;
		Config.bEnabled = true;
		Config.DefaultPriority = Priority;
		ChannelConfigs.Add(Channel, Config);
	};

	AddConfig(EUWNotificationChannel::Kill,        3.0f, 5, EUWNotificationDisplay::KillFeed,     EUWNotificationPriority::Normal);
	AddConfig(EUWNotificationChannel::Achievement,  5.0f, 1, EUWNotificationDisplay::Banner,       EUWNotificationPriority::High);
	AddConfig(EUWNotificationChannel::System,       4.0f, 3, EUWNotificationDisplay::Toast,        EUWNotificationPriority::Normal);
	AddConfig(EUWNotificationChannel::Match,        3.0f, 2, EUWNotificationDisplay::CenterScreen, EUWNotificationPriority::High);
	AddConfig(EUWNotificationChannel::Economy,      3.0f, 3, EUWNotificationDisplay::Toast,        EUWNotificationPriority::Normal);
	AddConfig(EUWNotificationChannel::Quest,        5.0f, 2, EUWNotificationDisplay::Banner,       EUWNotificationPriority::Normal);
	AddConfig(EUWNotificationChannel::Social,       4.0f, 3, EUWNotificationDisplay::Toast,        EUWNotificationPriority::Normal);
	AddConfig(EUWNotificationChannel::World,        5.0f, 2, EUWNotificationDisplay::Banner,       EUWNotificationPriority::Normal);
	AddConfig(EUWNotificationChannel::Custom,       3.0f, 5, EUWNotificationDisplay::Toast,        EUWNotificationPriority::Normal);
}

float UUWNotificationSubsystem::GetEffectiveDuration(const FUWNotification& Notification) const
{
	// Explicit duration on the notification takes precedence
	if (Notification.Duration > 0.0f)
	{
		return Notification.Duration;
	}

	// Fall back to channel default
	if (const FUWNotificationChannelConfig* Config = ChannelConfigs.Find(Notification.Channel))
	{
		return Config->DefaultDuration;
	}

	// Ultimate fallback
	return 3.0f;
}

void UUWNotificationSubsystem::EnforceStackLimit(EUWNotificationChannel Channel)
{
	TArray<FActiveNotification>* Queue = NotificationQueues.Find(Channel);
	if (!Queue)
	{
		return;
	}

	const FUWNotificationChannelConfig* Config = ChannelConfigs.Find(Channel);
	const int32 MaxStack = Config ? Config->MaxStackCount : 3;

	while (Queue->Num() > MaxStack)
	{
		// Evict the oldest, lowest-priority entry.
		// Find the entry with the lowest priority; among ties, pick the one with least remaining time.
		int32 EvictIndex = 0;
		for (int32 i = 1; i < Queue->Num(); ++i)
		{
			const FActiveNotification& Candidate = (*Queue)[i];
			const FActiveNotification& Current = (*Queue)[EvictIndex];

			if (Candidate.Notification.Priority < Current.Notification.Priority)
			{
				EvictIndex = i;
			}
			else if (Candidate.Notification.Priority == Current.Notification.Priority
			         && Candidate.RemainingTime < Current.RemainingTime)
			{
				EvictIndex = i;
			}
		}

		FUWNotification Evicted = (*Queue)[EvictIndex].Notification;
		Queue->RemoveAt(EvictIndex);
		OnNotificationExpired.Broadcast(Evicted);
	}
}
