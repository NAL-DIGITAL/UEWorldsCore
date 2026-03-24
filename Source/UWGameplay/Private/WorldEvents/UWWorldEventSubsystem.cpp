// Copyright NALWorlds Team. All Rights Reserved.

#include "WorldEvents/UWWorldEventSubsystem.h"
#include "UWGameplay.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "EngineUtils.h"

// ─────────────────────────────────────────────────────────────────────────────
// Lifecycle
// ─────────────────────────────────────────────────────────────────────────────

void UUWWorldEventSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWGameplay, Log, TEXT("UWWorldEventSubsystem initialized"));
}

void UUWWorldEventSubsystem::Deinitialize()
{
	// Cleanup all active events
	for (auto& Pair : ActiveEvents)
	{
		CleanupEventActors(Pair.Value);
	}
	ActiveEvents.Empty();
	EventDefinitions.Empty();
	EventCooldowns.Empty();
	ScheduledEvents.Empty();
	RotationEventIDs.Empty();

	UE_LOG(LogUWGameplay, Log, TEXT("UWWorldEventSubsystem deinitialized"));
	Super::Deinitialize();
}

void UUWWorldEventSubsystem::Tick(float DeltaTime)
{
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	TickCooldowns(DeltaTime);

	const float WorldTime = World->GetTimeSeconds();
	TickScheduledEvents(WorldTime);
	TickRotation(DeltaTime);
	TickParticipationZones();
	TickActiveEvents(DeltaTime);
}

TStatId UUWWorldEventSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWWorldEventSubsystem, STATGROUP_Tickables);
}

bool UUWWorldEventSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

UUWWorldEventSubsystem* UUWWorldEventSubsystem::Get(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	return World->GetSubsystem<UUWWorldEventSubsystem>();
}

// ─────────────────────────────────────────────────────────────────────────────
// Event Management
// ─────────────────────────────────────────────────────────────────────────────

bool UUWWorldEventSubsystem::StartEvent(FName EventID)
{
	if (ActiveEvents.Contains(EventID))
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("WorldEvent [%s] is already active"), *EventID.ToString());
		return false;
	}

	const FUWWorldEventDefinition* Def = EventDefinitions.Find(EventID);
	if (!Def)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("WorldEvent [%s] has no registered definition"), *EventID.ToString());
		return false;
	}

	// Check cooldown
	if (const float* CooldownRemaining = EventCooldowns.Find(EventID))
	{
		if (*CooldownRemaining > 0.0f)
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("WorldEvent [%s] is on cooldown (%.1fs remaining)"),
				*EventID.ToString(), *CooldownRemaining);
			return false;
		}
	}

	FUWActiveWorldEvent& NewEvent = ActiveEvents.Add(EventID);
	NewEvent.Definition = *Def;
	NewEvent.CurrentObjectives = Def->Objectives;
	NewEvent.State = EUWWorldEventState::Pending;
	NewEvent.StartTime = 0.0f;
	NewEvent.ElapsedTime = 0.0f;

	if (Def->AnnounceTime > 0.0f)
	{
		AnnounceEvent(NewEvent);
	}
	else
	{
		// Skip announcement, go straight to active
		ActivateEvent(NewEvent);
	}

	UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent [%s] started (type: %d)"),
		*EventID.ToString(), static_cast<int32>(Def->EventType));
	return true;
}

void UUWWorldEventSubsystem::CancelEvent(FName EventID)
{
	FUWActiveWorldEvent* Event = ActiveEvents.Find(EventID);
	if (!Event)
	{
		return;
	}

	UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent [%s] cancelled"), *EventID.ToString());
	CleanupEventActors(*Event);
	ActiveEvents.Remove(EventID);
}

TArray<FUWActiveWorldEvent> UUWWorldEventSubsystem::GetActiveEvents() const
{
	TArray<FUWActiveWorldEvent> Result;
	ActiveEvents.GenerateValueArray(Result);
	return Result;
}

EUWWorldEventState UUWWorldEventSubsystem::GetEventState(FName EventID) const
{
	const FUWActiveWorldEvent* Event = ActiveEvents.Find(EventID);
	return Event ? Event->State : EUWWorldEventState::Pending;
}

bool UUWWorldEventSubsystem::IsEventActive(FName EventID) const
{
	const FUWActiveWorldEvent* Event = ActiveEvents.Find(EventID);
	if (!Event)
	{
		return false;
	}
	return Event->State == EUWWorldEventState::Announced
		|| Event->State == EUWWorldEventState::Active
		|| Event->State == EUWWorldEventState::Completing;
}

// ─────────────────────────────────────────────────────────────────────────────
// Registration
// ─────────────────────────────────────────────────────────────────────────────

void UUWWorldEventSubsystem::RegisterEventDefinition(const FUWWorldEventDefinition& Definition)
{
	EventDefinitions.Add(Definition.EventID, Definition);
	UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent definition registered: [%s] '%s'"),
		*Definition.EventID.ToString(), *Definition.EventName.ToString());
}

TArray<FUWWorldEventDefinition> UUWWorldEventSubsystem::GetAllDefinitions() const
{
	TArray<FUWWorldEventDefinition> Result;
	EventDefinitions.GenerateValueArray(Result);
	return Result;
}

// ─────────────────────────────────────────────────────────────────────────────
// Participation
// ─────────────────────────────────────────────────────────────────────────────

bool UUWWorldEventSubsystem::JoinEvent(FName EventID, APlayerController* Player)
{
	if (!Player)
	{
		return false;
	}

	FUWActiveWorldEvent* Event = ActiveEvents.Find(EventID);
	if (!Event)
	{
		return false;
	}

	// Only joinable while announced or active
	if (Event->State != EUWWorldEventState::Announced && Event->State != EUWWorldEventState::Active)
	{
		return false;
	}

	// Check max players
	if (Event->Definition.MaxPlayers > 0 && Event->Participants.Num() >= Event->Definition.MaxPlayers)
	{
		return false;
	}

	const FString PID = GetPlayerID(Player);

	// Already participating?
	if (Event->FindParticipant(PID))
	{
		return false;
	}

	FUWPlayerContribution NewContrib;
	NewContrib.PlayerID = PID;
	NewContrib.PlayerName = GetPlayerName(Player);
	Event->Participants.Add(NewContrib);

	OnPlayerJoined.Broadcast(EventID, Player);

	UE_LOG(LogUWGameplay, Log, TEXT("Player [%s] joined WorldEvent [%s] (%d participants)"),
		*NewContrib.PlayerName, *EventID.ToString(), Event->Participants.Num());
	return true;
}

void UUWWorldEventSubsystem::LeaveEvent(FName EventID, APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	FUWActiveWorldEvent* Event = ActiveEvents.Find(EventID);
	if (!Event)
	{
		return;
	}

	const FString PID = GetPlayerID(Player);
	const int32 Removed = Event->Participants.RemoveAll([&PID](const FUWPlayerContribution& P)
	{
		return P.PlayerID == PID;
	});

	if (Removed > 0)
	{
		OnPlayerLeft.Broadcast(EventID, Player);
		UE_LOG(LogUWGameplay, Log, TEXT("Player left WorldEvent [%s] (%d participants remain)"),
			*EventID.ToString(), Event->Participants.Num());
	}
}

int32 UUWWorldEventSubsystem::GetParticipantCount(FName EventID) const
{
	const FUWActiveWorldEvent* Event = ActiveEvents.Find(EventID);
	return Event ? Event->Participants.Num() : 0;
}

bool UUWWorldEventSubsystem::IsPlayerParticipating(FName EventID, APlayerController* Player) const
{
	if (!Player)
	{
		return false;
	}

	const FUWActiveWorldEvent* Event = ActiveEvents.Find(EventID);
	if (!Event)
	{
		return false;
	}

	const FString PID = GetPlayerID(Player);
	return Event->Participants.ContainsByPredicate([&PID](const FUWPlayerContribution& P)
	{
		return P.PlayerID == PID;
	});
}

// ─────────────────────────────────────────────────────────────────────────────
// Progress
// ─────────────────────────────────────────────────────────────────────────────

void UUWWorldEventSubsystem::UpdateObjectiveProgress(FName EventID, FName ObjectiveID, int32 Delta)
{
	FUWActiveWorldEvent* Event = ActiveEvents.Find(EventID);
	if (!Event || Event->State != EUWWorldEventState::Active)
	{
		return;
	}

	for (FUWWorldEventObjective& Obj : Event->CurrentObjectives)
	{
		if (Obj.ObjectiveID == ObjectiveID)
		{
			const int32 OldCount = Obj.CurrentCount;
			Obj.CurrentCount = FMath::Clamp(Obj.CurrentCount + Delta, 0, Obj.TargetCount);

			if (Obj.CurrentCount != OldCount)
			{
				OnObjectiveUpdated.Broadcast(EventID, ObjectiveID, Obj.CurrentCount);

				UE_LOG(LogUWGameplay, Verbose, TEXT("WorldEvent [%s] objective [%s] progress: %d/%d"),
					*EventID.ToString(), *ObjectiveID.ToString(), Obj.CurrentCount, Obj.TargetCount);
			}

			// Check if all required objectives are now complete
			if (Event->AreRequiredObjectivesComplete())
			{
				CompleteEvent(*Event);
			}
			return;
		}
	}
}

void UUWWorldEventSubsystem::AddPlayerContribution(FName EventID, APlayerController* Player, float DamageDealt)
{
	if (!Player || DamageDealt <= 0.0f)
	{
		return;
	}

	FUWActiveWorldEvent* Event = ActiveEvents.Find(EventID);
	if (!Event || Event->State != EUWWorldEventState::Active)
	{
		return;
	}

	const FString PID = GetPlayerID(Player);
	FUWPlayerContribution* Contrib = Event->FindParticipant(PID);
	if (!Contrib)
	{
		// Auto-join if not yet participating (they're dealing damage, so they count)
		if (!JoinEvent(EventID, Player))
		{
			return;
		}
		Contrib = Event->FindParticipant(PID);
		if (!Contrib)
		{
			return;
		}
	}

	Contrib->DamageDealt += DamageDealt;
	Contrib->RecalculateScore();
}

int32 UUWWorldEventSubsystem::GetObjectiveProgress(FName EventID, FName ObjectiveID) const
{
	const FUWActiveWorldEvent* Event = ActiveEvents.Find(EventID);
	if (!Event)
	{
		return -1;
	}

	for (const FUWWorldEventObjective& Obj : Event->CurrentObjectives)
	{
		if (Obj.ObjectiveID == ObjectiveID)
		{
			return Obj.CurrentCount;
		}
	}
	return -1;
}

// ─────────────────────────────────────────────────────────────────────────────
// Scheduling
// ─────────────────────────────────────────────────────────────────────────────

void UUWWorldEventSubsystem::ScheduleEvent(FName EventID, float DelaySeconds)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FUWScheduledEvent Scheduled;
	Scheduled.EventID = EventID;
	Scheduled.TriggerTime = World->GetTimeSeconds() + DelaySeconds;
	ScheduledEvents.Add(Scheduled);

	UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent [%s] scheduled to start in %.1fs"),
		*EventID.ToString(), DelaySeconds);
}

void UUWWorldEventSubsystem::SetEventRotation(const TArray<FName>& EventIDs, float IntervalSeconds)
{
	RotationEventIDs = EventIDs;
	RotationInterval = FMath::Max(IntervalSeconds, 1.0f);
	RotationIndex = 0;
	RotationTimer = 0.0f;

	UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent rotation set: %d events, %.1fs interval"),
		EventIDs.Num(), RotationInterval);
}

// ─────────────────────────────────────────────────────────────────────────────
// Tick Helpers
// ─────────────────────────────────────────────────────────────────────────────

void UUWWorldEventSubsystem::TickActiveEvents(float DeltaTime)
{
	// Collect events to remove after iteration
	TArray<FName> EventsToRemove;

	for (auto& Pair : ActiveEvents)
	{
		FName EventID = Pair.Key;
		FUWActiveWorldEvent& Event = Pair.Value;

		switch (Event.State)
		{
		case EUWWorldEventState::Announced:
		{
			// Count down announce time
			Event.ElapsedTime += DeltaTime;
			if (Event.ElapsedTime >= Event.Definition.AnnounceTime)
			{
				ActivateEvent(Event);
			}
			break;
		}
		case EUWWorldEventState::Active:
		{
			Event.ElapsedTime += DeltaTime;

			// Update time-participated for all participants
			for (FUWPlayerContribution& P : Event.Participants)
			{
				P.TimeParticipated += DeltaTime;
				P.RecalculateScore();
			}

			// Check duration timeout
			if (Event.Definition.Duration > 0.0f && Event.ElapsedTime >= Event.Definition.Duration)
			{
				UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent [%s] timed out after %.1fs"),
					*EventID.ToString(), Event.ElapsedTime);
				FailEvent(Event);
			}
			break;
		}
		case EUWWorldEventState::Completing:
		{
			// Brief grace period for VFX (1 second)
			Event.ElapsedTime += DeltaTime;
			if (Event.ElapsedTime >= 1.0f)
			{
				Event.State = EUWWorldEventState::Completed;
				CleanupEventActors(Event);
				EventsToRemove.Add(EventID);
			}
			break;
		}
		case EUWWorldEventState::Completed:
		case EUWWorldEventState::Failed:
		{
			EventsToRemove.Add(EventID);
			break;
		}
		default:
			break;
		}
	}

	for (const FName& ID : EventsToRemove)
	{
		ActiveEvents.Remove(ID);
	}
}

void UUWWorldEventSubsystem::TickCooldowns(float DeltaTime)
{
	TArray<FName> ExpiredCooldowns;
	for (auto& Pair : EventCooldowns)
	{
		Pair.Value -= DeltaTime;
		if (Pair.Value <= 0.0f)
		{
			ExpiredCooldowns.Add(Pair.Key);
		}
	}
	for (const FName& ID : ExpiredCooldowns)
	{
		EventCooldowns.Remove(ID);
	}
}

void UUWWorldEventSubsystem::TickScheduledEvents(float CurrentWorldTime)
{
	for (int32 i = ScheduledEvents.Num() - 1; i >= 0; --i)
	{
		if (CurrentWorldTime >= ScheduledEvents[i].TriggerTime)
		{
			const FName EventID = ScheduledEvents[i].EventID;
			ScheduledEvents.RemoveAt(i);
			StartEvent(EventID);
		}
	}
}

void UUWWorldEventSubsystem::TickRotation(float DeltaTime)
{
	if (RotationEventIDs.Num() == 0 || RotationInterval <= 0.0f)
	{
		return;
	}

	RotationTimer += DeltaTime;
	if (RotationTimer >= RotationInterval)
	{
		RotationTimer -= RotationInterval;

		const FName EventID = RotationEventIDs[RotationIndex % RotationEventIDs.Num()];
		RotationIndex = (RotationIndex + 1) % RotationEventIDs.Num();

		// Only start if not already active and not on cooldown
		if (!ActiveEvents.Contains(EventID))
		{
			StartEvent(EventID);
		}
	}
}

void UUWWorldEventSubsystem::TickParticipationZones()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (auto& Pair : ActiveEvents)
	{
		FUWActiveWorldEvent& Event = Pair.Value;

		// Only check zones for announced or active events
		if (Event.State != EUWWorldEventState::Announced && Event.State != EUWWorldEventState::Active)
		{
			continue;
		}

		const float RadiusSq = Event.Definition.EventRadius * Event.Definition.EventRadius;
		const FVector& Center = Event.Definition.EventLocation;

		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (!PC)
			{
				continue;
			}

			const APawn* Pawn = PC->GetPawn();
			if (!Pawn)
			{
				continue;
			}

			const float DistSq = FVector::DistSquared(Pawn->GetActorLocation(), Center);
			const bool bInsideZone = DistSq <= RadiusSq;
			const bool bAlreadyParticipating = IsPlayerParticipating(Pair.Key, PC);

			if (bInsideZone && !bAlreadyParticipating)
			{
				// Auto-join
				JoinEvent(Pair.Key, PC);
			}
			else if (!bInsideZone && bAlreadyParticipating)
			{
				// Auto-leave only if the player has been outside for a meaningful distance
				// (add a 10% hysteresis buffer to prevent flicker)
				const float HysteresisRadiusSq = FMath::Square(Event.Definition.EventRadius * 1.1f);
				if (DistSq > HysteresisRadiusSq)
				{
					LeaveEvent(Pair.Key, PC);
				}
			}
		}

		// If event is Announced and bAutoStart is NOT set, check MinPlayers to transition
		// (bAutoStart events transition via timer in TickActiveEvents)
		if (Event.State == EUWWorldEventState::Announced
			&& !Event.Definition.bAutoStart
			&& Event.Participants.Num() >= Event.Definition.MinPlayers)
		{
			// If announce time has already elapsed, activate
			if (Event.ElapsedTime >= Event.Definition.AnnounceTime)
			{
				ActivateEvent(Event);
			}
		}
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// State Transitions
// ─────────────────────────────────────────────────────────────────────────────

void UUWWorldEventSubsystem::AnnounceEvent(FUWActiveWorldEvent& Event)
{
	Event.State = EUWWorldEventState::Announced;
	Event.ElapsedTime = 0.0f;

	OnEventAnnounced.Broadcast(Event.Definition.EventID, Event.Definition.AnnounceTime);

	UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent [%s] announced (%.1fs until start)"),
		*Event.Definition.EventID.ToString(), Event.Definition.AnnounceTime);
}

void UUWWorldEventSubsystem::ActivateEvent(FUWActiveWorldEvent& Event)
{
	Event.State = EUWWorldEventState::Active;
	Event.ElapsedTime = 0.0f;

	const UWorld* World = GetWorld();
	Event.StartTime = World ? World->GetTimeSeconds() : 0.0f;

	// Spawn any event-specific actors (boss, enemies)
	SpawnEventActors(Event);

	OnEventStarted.Broadcast(Event.Definition.EventID);

	UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent [%s] now ACTIVE with %d participants"),
		*Event.Definition.EventID.ToString(), Event.Participants.Num());
}

void UUWWorldEventSubsystem::CompleteEvent(FUWActiveWorldEvent& Event)
{
	Event.State = EUWWorldEventState::Completing;
	Event.ElapsedTime = 0.0f; // reset for completing grace period

	DistributeRewards(Event);

	// Set cooldown
	if (Event.Definition.CooldownTime > 0.0f)
	{
		EventCooldowns.Add(Event.Definition.EventID, Event.Definition.CooldownTime);
	}

	OnEventCompleted.Broadcast(Event.Definition.EventID, true);

	UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent [%s] COMPLETED — rewards distributed to %d participants"),
		*Event.Definition.EventID.ToString(), Event.Participants.Num());
}

void UUWWorldEventSubsystem::FailEvent(FUWActiveWorldEvent& Event)
{
	Event.State = EUWWorldEventState::Failed;

	// Set cooldown even on failure
	if (Event.Definition.CooldownTime > 0.0f)
	{
		EventCooldowns.Add(Event.Definition.EventID, Event.Definition.CooldownTime);
	}

	CleanupEventActors(Event);

	OnEventFailed.Broadcast(Event.Definition.EventID);
	OnEventCompleted.Broadcast(Event.Definition.EventID, false);

	UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent [%s] FAILED after %.1fs"),
		*Event.Definition.EventID.ToString(), Event.ElapsedTime);
}

// ─────────────────────────────────────────────────────────────────────────────
// Spawning
// ─────────────────────────────────────────────────────────────────────────────

void UUWWorldEventSubsystem::SpawnEventActors(FUWActiveWorldEvent& Event)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector& Center = Event.Definition.EventLocation;
	const float DiffMult = Event.GetDifficultyMultiplier();

	// Spawn boss for WorldBoss / RaidBoss types
	if ((Event.Definition.EventType == EUWWorldEventCategory::WorldBoss
		|| Event.Definition.EventType == EUWWorldEventCategory::RaidBoss)
		&& Event.Definition.BossClass)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		AActor* Boss = World->SpawnActor<AActor>(Event.Definition.BossClass, Center, FRotator::ZeroRotator, Params);
		if (Boss)
		{
			Event.SpawnedActors.Add(Boss);
			OnBossSpawned.Broadcast(Event.Definition.EventID, Boss);

			UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent [%s] spawned boss [%s] at (%s) diffMult=%.2f"),
				*Event.Definition.EventID.ToString(), *Boss->GetName(), *Center.ToString(), DiffMult);
		}
	}

	// Spawn wave enemies for Invasion / Defense types
	if ((Event.Definition.EventType == EUWWorldEventCategory::Invasion
		|| Event.Definition.EventType == EUWWorldEventCategory::Defense)
		&& Event.Definition.SpawnClasses.Num() > 0)
	{
		// Scale spawn count with difficulty
		const int32 BaseCount = Event.Definition.SpawnClasses.Num();
		const int32 ScaledCount = FMath::CeilToInt(static_cast<float>(BaseCount) * DiffMult);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		for (int32 i = 0; i < ScaledCount; ++i)
		{
			// Pick from the spawn class list (cycle through)
			const TSubclassOf<AActor>& SpawnClass = Event.Definition.SpawnClasses[i % BaseCount];
			if (!SpawnClass)
			{
				continue;
			}

			// Distribute spawns in a ring around the center
			const float Angle = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(ScaledCount);
			const float SpawnRadius = Event.Definition.EventRadius * 0.5f;
			const FVector Offset(FMath::Cos(Angle) * SpawnRadius, FMath::Sin(Angle) * SpawnRadius, 0.0f);
			const FVector SpawnLoc = Center + Offset;

			AActor* Spawned = World->SpawnActor<AActor>(SpawnClass, SpawnLoc, FRotator::ZeroRotator, Params);
			if (Spawned)
			{
				Event.SpawnedActors.Add(Spawned);
			}
		}

		UE_LOG(LogUWGameplay, Log, TEXT("WorldEvent [%s] spawned %d enemies (base %d, diffMult %.2f)"),
			*Event.Definition.EventID.ToString(), ScaledCount, BaseCount, DiffMult);
	}
}

void UUWWorldEventSubsystem::CleanupEventActors(FUWActiveWorldEvent& Event)
{
	for (const TWeakObjectPtr<AActor>& WeakActor : Event.SpawnedActors)
	{
		if (AActor* Actor = WeakActor.Get())
		{
			Actor->Destroy();
		}
	}
	Event.SpawnedActors.Empty();
}

// ─────────────────────────────────────────────────────────────────────────────
// Rewards
// ─────────────────────────────────────────────────────────────────────────────

void UUWWorldEventSubsystem::DistributeRewards(FUWActiveWorldEvent& Event)
{
	if (Event.Participants.Num() == 0)
	{
		return;
	}

	const FUWWorldEventReward& Reward = Event.Definition.Rewards;

	// Compute total contribution for scaling
	float TotalContribution = 0.0f;
	for (const FUWPlayerContribution& P : Event.Participants)
	{
		TotalContribution += FMath::Max(P.ContributionScore, 1.0f);
	}

	// Fallback: if bScaleWithContribution is false or total is zero, equal distribution
	const bool bScale = Reward.bScaleWithContribution && TotalContribution > 0.0f;

	for (const FUWPlayerContribution& Participant : Event.Participants)
	{
		// Calculate this player's reward multiplier (0.5 .. 2.0 range)
		float Multiplier = 1.0f;
		if (bScale)
		{
			const float Share = FMath::Max(Participant.ContributionScore, 1.0f) / TotalContribution;
			const float EqualShare = 1.0f / static_cast<float>(Event.Participants.Num());
			// Ratio of actual share vs equal share, clamped
			Multiplier = FMath::Clamp(Share / EqualShare, 0.5f, 2.0f);
		}

		const int32 FinalXP = FMath::RoundToInt(static_cast<float>(Reward.XP) * Multiplier);
		const int32 FinalCurrency = FMath::RoundToInt(static_cast<float>(Reward.CurrencyAmount) * Multiplier);

		UE_LOG(LogUWGameplay, Log,
			TEXT("  Reward → player [%s]: XP=%d, Currency [%s]=%d (multiplier=%.2f, contribution=%.1f)"),
			*Participant.PlayerName, FinalXP,
			*Reward.CurrencyID.ToString(), FinalCurrency,
			Multiplier, Participant.ContributionScore);

		// Grant rewards via economy subsystem if available
		// We look it up each time to avoid hard module dependency — UWProgression is optional
		if (UGameInstance* GI = GetWorld()->GetGameInstance())
		{
			// Try to grant currency via economy subsystem
			if (FinalCurrency > 0 && !Reward.CurrencyID.IsNone())
			{
				// Look up UWEconomySubsystem by class name to avoid hard dependency
				UGameInstanceSubsystem* EconSub = nullptr;
				{
					UClass* EconClass = FindObject<UClass>(nullptr, TEXT("/Script/UWProgression.UWEconomySubsystem"));
					if (EconClass)
					{
						EconSub = GI->GetSubsystemBase(EconClass);
					}
				}

				if (EconSub)
				{
					// Call AddCurrency(FName, int64, EUWTransactionType) via reflection
					UFunction* AddCurrencyFunc = EconSub->GetClass()->FindFunctionByName(TEXT("AddCurrency"));
					if (AddCurrencyFunc)
					{
						struct
						{
							FName CurrencyID;
							int64 Amount;
							uint8 Reason; // EUWTransactionType::Reward = 3
							bool ReturnValue;
						} Parms;
						Parms.CurrencyID = Reward.CurrencyID;
						Parms.Amount = static_cast<int64>(FinalCurrency);
						Parms.Reason = 3; // EUWTransactionType::Reward
						EconSub->ProcessEvent(AddCurrencyFunc, &Parms);
					}
				}
			}
		}

		// Note: XP granting and item rewards would go through UWProgressionSubsystem
		// and UWInventoryComponent respectively. Since those are player-specific
		// components/subsystems, a full integration requires looking up each player's
		// controller and their progression state. The currency grant above covers the
		// primary economy reward path. XP and items are logged for now and can be
		// hooked into the respective systems when needed.
	}
}

// ─────────────────────────────────────────────────────────────────────────────
// Utility
// ─────────────────────────────────────────────────────────────────────────────

FString UUWWorldEventSubsystem::GetPlayerID(const APlayerController* PC)
{
	if (!PC)
	{
		return FString();
	}

	if (const APlayerState* PS = PC->GetPlayerState<APlayerState>())
	{
		const FUniqueNetIdRepl& NetId = PS->GetUniqueId();
		if (NetId.IsValid())
		{
			return NetId.ToString();
		}
		// Fallback: use PlayerState name
		return PS->GetPlayerName();
	}

	return FString::Printf(TEXT("PC_%d"), PC->GetUniqueID());
}

FString UUWWorldEventSubsystem::GetPlayerName(const APlayerController* PC)
{
	if (!PC)
	{
		return TEXT("Unknown");
	}

	if (const APlayerState* PS = PC->GetPlayerState<APlayerState>())
	{
		return PS->GetPlayerName();
	}

	return FString::Printf(TEXT("Player_%d"), PC->GetUniqueID());
}
