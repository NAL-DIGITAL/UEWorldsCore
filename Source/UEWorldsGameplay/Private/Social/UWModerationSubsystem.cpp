// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWModerationSubsystem.h"
#include "UEWorldsGameplay.h"
#include "Engine/GameInstance.h"

UUWModerationSubsystem* UUWModerationSubsystem::Get(const UObject* WorldContextObject)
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

	UGameInstance* GI = World->GetGameInstance();
	if (!GI)
	{
		return nullptr;
	}

	return GI->GetSubsystem<UUWModerationSubsystem>();
}

void UUWModerationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	InitializeFilterWords();
	UE_LOG(LogUWSocial, Log, TEXT("UWModerationSubsystem initialized"));
}

void UUWModerationSubsystem::Deinitialize()
{
	Reports.Empty();
	ModerationEntries.Empty();
	BuiltInFilterWords.Empty();
	Super::Deinitialize();
}

// ========================================================================
// Reports
// ========================================================================

FString UUWModerationSubsystem::SubmitReport(const FString& ReportedPlayerID, EUWReportCategory Category, const FString& Description)
{
	if (ReportedPlayerID.IsEmpty())
	{
		return FString();
	}

	if (!CanSubmitReport())
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Report rate limited"));
		return FString();
	}

	FUWPlayerReport Report;
	Report.ReportID = GenerateReportID();
	Report.ReportedPlayerID = ReportedPlayerID;
	Report.Category = Category;
	Report.Description = Description;
	Report.Timestamp = FDateTime::UtcNow();

	// Auto-assign severity based on category
	switch (Category)
	{
	case EUWReportCategory::HateSpeech:
	case EUWReportCategory::Exploitation:
		Report.Severity = EUWReportSeverity::High;
		break;
	case EUWReportCategory::Cheating:
	case EUWReportCategory::Harassment:
		Report.Severity = EUWReportSeverity::Medium;
		break;
	default:
		Report.Severity = EUWReportSeverity::Low;
		break;
	}

	Reports.Add(Report);
	LastReportTime = FPlatformTime::Seconds();

	OnReportSubmitted.Broadcast(Report);
	UE_LOG(LogUWSocial, Log, TEXT("Report %s submitted against player %s (category: %d)"), *Report.ReportID, *ReportedPlayerID, static_cast<int32>(Category));

	return Report.ReportID;
}

TArray<FUWPlayerReport> UUWModerationSubsystem::GetMyReports() const
{
	return Reports;
}

bool UUWModerationSubsystem::CanSubmitReport() const
{
	const double Now = FPlatformTime::Seconds();
	return (Now - LastReportTime) >= ReportCooldownSeconds;
}

// ========================================================================
// Moderation Actions
// ========================================================================

bool UUWModerationSubsystem::ApplyModerationAction(const FString& PlayerID, EUWModerationAction Action, const FString& Reason, int32 DurationSeconds)
{
	if (PlayerID.IsEmpty())
	{
		return false;
	}

	FUWModerationEntry Entry;
	Entry.EntryID = GenerateEntryID();
	Entry.PlayerID = PlayerID;
	Entry.Action = Action;
	Entry.Reason = Reason;
	Entry.DurationSeconds = DurationSeconds;
	Entry.AppliedAt = FDateTime::UtcNow();
	Entry.bActive = true;

	if (DurationSeconds > 0)
	{
		Entry.ExpiresAt = Entry.AppliedAt + FTimespan::FromSeconds(DurationSeconds);
	}

	ModerationEntries.Add(PlayerID, Entry);

	const EUWModerationStatus NewStatus = ComputeEffectiveStatus(PlayerID);

	OnModerationAction.Broadcast(Entry);
	OnPlayerModerationStatusChanged.Broadcast(PlayerID, NewStatus);

	UE_LOG(LogUWSocial, Log, TEXT("Moderation action %d applied to player %s: %s (duration: %ds)"),
		static_cast<int32>(Action), *PlayerID, *Reason, DurationSeconds);

	return true;
}

bool UUWModerationSubsystem::RevokeModerationEntry(const FString& EntryID)
{
	for (auto It = ModerationEntries.CreateIterator(); It; ++It)
	{
		if (It->Value.EntryID == EntryID)
		{
			It->Value.bActive = false;
			const FString PlayerID = It->Value.PlayerID;
			const EUWModerationStatus NewStatus = ComputeEffectiveStatus(PlayerID);
			OnPlayerModerationStatusChanged.Broadcast(PlayerID, NewStatus);
			UE_LOG(LogUWSocial, Log, TEXT("Revoked moderation entry %s"), *EntryID);
			return true;
		}
	}

	return false;
}

TArray<FUWModerationEntry> UUWModerationSubsystem::GetModerationHistory(const FString& PlayerID) const
{
	TArray<FUWModerationEntry> Result;
	ModerationEntries.MultiFind(PlayerID, Result);
	return Result;
}

TArray<FUWModerationEntry> UUWModerationSubsystem::GetActiveModerationEntries(const FString& PlayerID) const
{
	TArray<FUWModerationEntry> All;
	ModerationEntries.MultiFind(PlayerID, All);

	TArray<FUWModerationEntry> Active;
	const FDateTime Now = FDateTime::UtcNow();

	for (const FUWModerationEntry& Entry : All)
	{
		if (!Entry.bActive)
		{
			continue;
		}

		// Check expiration
		if (Entry.DurationSeconds > 0 && Entry.ExpiresAt < Now)
		{
			continue;
		}

		Active.Add(Entry);
	}

	return Active;
}

EUWModerationStatus UUWModerationSubsystem::GetPlayerModerationStatus(const FString& PlayerID) const
{
	return ComputeEffectiveStatus(PlayerID);
}

// ========================================================================
// Chat Filtering
// ========================================================================

FString UUWModerationSubsystem::FilterChatMessage(const FString& RawMessage, bool& bWasFiltered)
{
	bWasFiltered = false;

	if (!ChatFilterConfig.bEnabled)
	{
		return RawMessage;
	}

	FString Filtered = RawMessage;
	TArray<FString> Words;
	Filtered.ParseIntoArrayWS(Words);

	for (int32 i = 0; i < Words.Num(); ++i)
	{
		// Strip punctuation for matching but preserve in output
		FString CleanWord = Words[i];
		CleanWord.RemoveFromEnd(TEXT("."));
		CleanWord.RemoveFromEnd(TEXT(","));
		CleanWord.RemoveFromEnd(TEXT("!"));
		CleanWord.RemoveFromEnd(TEXT("?"));

		if (IsWordFiltered(CleanWord))
		{
			bWasFiltered = true;

			if (ChatFilterConfig.bCensorWithAsterisks)
			{
				// Replace with asterisks of same length
				FString Censored;
				for (int32 c = 0; c < Words[i].Len(); ++c)
				{
					Censored.AppendChar(TEXT('*'));
				}
				Filtered = Filtered.Replace(*Words[i], *Censored);
			}
		}
	}

	if (bWasFiltered && ChatFilterConfig.bBlockMessage)
	{
		return FString();
	}

	if (bWasFiltered && ChatFilterConfig.bLogFiltered)
	{
		UE_LOG(LogUWSocial, Log, TEXT("Chat message filtered: original had flagged content"));
	}

	return Filtered;
}

FUWChatFilterConfig UUWModerationSubsystem::GetChatFilterConfig() const
{
	return ChatFilterConfig;
}

void UUWModerationSubsystem::SetChatFilterConfig(const FUWChatFilterConfig& Config)
{
	ChatFilterConfig = Config;
}

void UUWModerationSubsystem::AddFilterWord(const FString& Word)
{
	if (!Word.IsEmpty())
	{
		ChatFilterConfig.CustomFilterWords.AddUnique(Word.ToLower());
	}
}

void UUWModerationSubsystem::RemoveFilterWord(const FString& Word)
{
	ChatFilterConfig.CustomFilterWords.Remove(Word.ToLower());
}

// ========================================================================
// Player Status Queries
// ========================================================================

bool UUWModerationSubsystem::IsPlayerBanned(const FString& PlayerID) const
{
	return ComputeEffectiveStatus(PlayerID) == EUWModerationStatus::Banned;
}

bool UUWModerationSubsystem::IsPlayerMuted(const FString& PlayerID) const
{
	const EUWModerationStatus Status = ComputeEffectiveStatus(PlayerID);
	return Status == EUWModerationStatus::Muted || Status == EUWModerationStatus::Banned;
}

bool UUWModerationSubsystem::IsPlayerRestricted(const FString& PlayerID) const
{
	const EUWModerationStatus Status = ComputeEffectiveStatus(PlayerID);
	return Status == EUWModerationStatus::Restricted || Status == EUWModerationStatus::Banned;
}

// ========================================================================
// Internal
// ========================================================================

FString UUWModerationSubsystem::GenerateReportID() const
{
	return TEXT("RPT-") + FGuid::NewGuid().ToString(EGuidFormats::Short);
}

FString UUWModerationSubsystem::GenerateEntryID() const
{
	return TEXT("MOD-") + FGuid::NewGuid().ToString(EGuidFormats::Short);
}

void UUWModerationSubsystem::InitializeFilterWords()
{
	// Minimal built-in filter; real implementations would load from a data asset or config
	ChatFilterConfig.bEnabled = true;
	ChatFilterConfig.bCensorWithAsterisks = true;
	ChatFilterConfig.bBlockMessage = false;
	ChatFilterConfig.bLogFiltered = true;
}

bool UUWModerationSubsystem::IsWordFiltered(const FString& Word) const
{
	const FString LowerWord = Word.ToLower();

	// Check whitelist first
	for (const FString& Whitelisted : ChatFilterConfig.WhitelistedWords)
	{
		if (LowerWord == Whitelisted.ToLower())
		{
			return false;
		}
	}

	// Check built-in filter
	if (BuiltInFilterWords.Contains(LowerWord))
	{
		return true;
	}

	// Check custom filter
	for (const FString& FilterWord : ChatFilterConfig.CustomFilterWords)
	{
		if (LowerWord == FilterWord.ToLower())
		{
			return true;
		}
	}

	return false;
}

EUWModerationStatus UUWModerationSubsystem::ComputeEffectiveStatus(const FString& PlayerID) const
{
	TArray<FUWModerationEntry> Entries;
	ModerationEntries.MultiFind(PlayerID, Entries);

	const FDateTime Now = FDateTime::UtcNow();
	EUWModerationStatus WorstStatus = EUWModerationStatus::Clear;

	for (const FUWModerationEntry& Entry : Entries)
	{
		if (!Entry.bActive)
		{
			continue;
		}

		// Check expiration
		if (Entry.DurationSeconds > 0 && Entry.ExpiresAt < Now)
		{
			continue;
		}

		EUWModerationStatus EntryStatus = EUWModerationStatus::Clear;
		switch (Entry.Action)
		{
		case EUWModerationAction::Warn:
			EntryStatus = EUWModerationStatus::Warned;
			break;
		case EUWModerationAction::Mute:
			EntryStatus = EUWModerationStatus::Muted;
			break;
		case EUWModerationAction::Restrict:
			EntryStatus = EUWModerationStatus::Restricted;
			break;
		case EUWModerationAction::Ban:
		case EUWModerationAction::Kick:
			EntryStatus = EUWModerationStatus::Banned;
			break;
		default:
			break;
		}

		if (static_cast<uint8>(EntryStatus) > static_cast<uint8>(WorstStatus))
		{
			WorstStatus = EntryStatus;
		}
	}

	return WorstStatus;
}

void UUWModerationSubsystem::CleanExpiredEntries()
{
	const FDateTime Now = FDateTime::UtcNow();

	for (auto It = ModerationEntries.CreateIterator(); It; ++It)
	{
		FUWModerationEntry& Entry = It->Value;
		if (Entry.bActive && Entry.DurationSeconds > 0 && Entry.ExpiresAt < Now)
		{
			Entry.bActive = false;
			const EUWModerationStatus NewStatus = ComputeEffectiveStatus(Entry.PlayerID);
			OnPlayerModerationStatusChanged.Broadcast(Entry.PlayerID, NewStatus);
		}
	}
}
