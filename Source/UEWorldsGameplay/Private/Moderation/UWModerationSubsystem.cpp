// Copyright NALWorlds Team. All Rights Reserved.

#include "Moderation/UWModerationSubsystem.h"
#include "Social/UWSocialSubsystem.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"

void UUWModerationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LoadData();

	// Set up periodic cleanup
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			CleanupTimerHandle,
			this,
			&UUWModerationSubsystem::CleanupExpiredPunishments,
			60.0f,
			true
		);
	}
}

void UUWModerationSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CleanupTimerHandle);
	}

	SaveData();
	Super::Deinitialize();
}

bool UUWModerationSubsystem::GetPlayerTrustData(const FString& PlayerID, FUWTrustData& OutTrustData) const
{
	if (const FUWTrustData* TrustData = CachedTrustData.Find(PlayerID))
	{
		OutTrustData = *TrustData;
		return true;
	}

	// Return default data
	OutTrustData = FUWTrustData();
	OutTrustData.PlayerID = PlayerID;
	return false;
}

EUWTrustRank UUWModerationSubsystem::GetPlayerTrustRank(const FString& PlayerID) const
{
	if (const FUWTrustData* TrustData = CachedTrustData.Find(PlayerID))
	{
		return TrustData->TrustRank;
	}
	return EUWTrustRank::Visitor;
}

FText UUWModerationSubsystem::GetTrustRankDisplayName(EUWTrustRank Rank) const
{
	switch (Rank)
	{
	case EUWTrustRank::Visitor:
		return NSLOCTEXT("Moderation", "Visitor", "Visitor");
	case EUWTrustRank::NewUser:
		return NSLOCTEXT("Moderation", "NewUser", "New User");
	case EUWTrustRank::User:
		return NSLOCTEXT("Moderation", "User", "User");
	case EUWTrustRank::Known:
		return NSLOCTEXT("Moderation", "Known", "Known");
	case EUWTrustRank::Trusted:
		return NSLOCTEXT("Moderation", "Trusted", "Trusted");
	case EUWTrustRank::Veteran:
		return NSLOCTEXT("Moderation", "Veteran", "Veteran");
	case EUWTrustRank::Developer:
		return NSLOCTEXT("Moderation", "Developer", "Developer");
	default:
		return FText::GetEmpty();
	}
}

FLinearColor UUWModerationSubsystem::GetTrustRankColor(EUWTrustRank Rank) const
{
	switch (Rank)
	{
	case EUWTrustRank::Visitor:
		return FLinearColor(0.5f, 0.5f, 0.5f);      // Gray
	case EUWTrustRank::NewUser:
		return FLinearColor(0.3f, 0.5f, 0.8f);      // Blue
	case EUWTrustRank::User:
		return FLinearColor(0.3f, 0.8f, 0.3f);      // Green
	case EUWTrustRank::Known:
		return FLinearColor(1.0f, 0.6f, 0.0f);      // Orange
	case EUWTrustRank::Trusted:
		return FLinearColor(0.8f, 0.2f, 0.8f);      // Purple
	case EUWTrustRank::Veteran:
		return FLinearColor(1.0f, 0.84f, 0.0f);     // Gold
	case EUWTrustRank::Developer:
		return FLinearColor(0.8f, 0.1f, 0.1f);      // Red
	default:
		return FLinearColor::White;
	}
}

void UUWModerationSubsystem::AddTrustPoints(int32 Points)
{
	LocalTrustData.TrustPoints = FMath::Clamp(LocalTrustData.TrustPoints + Points, 0, 1000);
	LocalTrustData.LastUpdated = FDateTime::Now();

	EUWTrustRank OldRank = LocalTrustData.TrustRank;
	RecalculateTrustRank();

	if (OldRank != LocalTrustData.TrustRank)
	{
		OnTrustRankChanged.Broadcast(LocalTrustData.TrustRank);
	}

	SaveData();
}

void UUWModerationSubsystem::UpdateTrustData(const FUWTrustData& TrustData)
{
	if (TrustData.PlayerID == LocalTrustData.PlayerID)
	{
		EUWTrustRank OldRank = LocalTrustData.TrustRank;
		LocalTrustData = TrustData;

		if (OldRank != LocalTrustData.TrustRank)
		{
			OnTrustRankChanged.Broadcast(LocalTrustData.TrustRank);
		}
	}
	else
	{
		EUWTrustRank OldRank = GetPlayerTrustRank(TrustData.PlayerID);
		CachedTrustData.Add(TrustData.PlayerID, TrustData);

		if (OldRank != TrustData.TrustRank)
		{
			OnPlayerTrustChanged.Broadcast(TrustData.PlayerID, TrustData.TrustRank);
		}
	}
}

bool UUWModerationSubsystem::ReportPlayer(const FString& PlayerID, EUWReportReason Reason, const FString& Description, const TArray<FString>& Evidence)
{
	if (!CanReportPlayer(PlayerID))
	{
		return false;
	}

	// Can't report yourself
	if (PlayerID == LocalTrustData.PlayerID)
	{
		return false;
	}

	// Check if blocked - still allow reports against blocked players
	FUWReport Report;
	Report.ReportID = FGuid::NewGuid().ToString();
	Report.ReporterID = LocalTrustData.PlayerID;
	Report.ReportedID = PlayerID;
	Report.Reason = Reason;
	Report.Description = Description;
	Report.Evidence = Evidence;
	Report.Status = EUWReportStatus::Pending;
	Report.Timestamp = FDateTime::Now();

	// TODO: Get current world ID
	// Report.WorldID = ...

	MyReports.Add(Report);
	ReportTimestamps.Add(PlayerID, FDateTime::Now());

	OnReportSubmitted.Broadcast(Report.ReportID);

	// TODO: Send to server
	return true;
}

bool UUWModerationSubsystem::CanReportPlayer(const FString& PlayerID) const
{
	// Rate limiting - can only report same player once per hour
	if (const FDateTime* LastReport = ReportTimestamps.Find(PlayerID))
	{
		FTimespan TimeSince = FDateTime::Now() - *LastReport;
		if (TimeSince.GetTotalHours() < 1.0)
		{
			return false;
		}
	}

	return true;
}

void UUWModerationSubsystem::SetSafetySettings(const FUWSafetySettings& Settings)
{
	SafetySettings = Settings;
	SaveData();
}

bool UUWModerationSubsystem::ShouldShowPlayer(const FString& PlayerID) const
{
	// Check if blocked first
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (SocialSubsystem->IsPlayerBlocked(PlayerID))
		{
			return false;
		}
	}

	// Check trust-based hiding
	if (SafetySettings.bAutoHideLowTrust)
	{
		EUWTrustRank PlayerRank = GetPlayerTrustRank(PlayerID);
		return PlayerRank >= SafetySettings.MinTrustForAvatars;
	}

	return true;
}

bool UUWModerationSubsystem::ShouldShowAvatar(const FString& PlayerID) const
{
	if (!ShouldShowPlayer(PlayerID))
	{
		return false;
	}

	EUWTrustRank PlayerRank = GetPlayerTrustRank(PlayerID);
	return PlayerRank >= SafetySettings.MinTrustForAvatars;
}

bool UUWModerationSubsystem::ShouldAllowVoice(const FString& PlayerID) const
{
	if (!ShouldShowPlayer(PlayerID))
	{
		return false;
	}

	EUWTrustRank PlayerRank = GetPlayerTrustRank(PlayerID);
	return PlayerRank >= SafetySettings.MinTrustForVoice;
}

bool UUWModerationSubsystem::ShouldAllowMessages(const FString& PlayerID) const
{
	if (!ShouldShowPlayer(PlayerID))
	{
		return false;
	}

	EUWTrustRank PlayerRank = GetPlayerTrustRank(PlayerID);
	return PlayerRank >= SafetySettings.MinTrustForMessages;
}

bool UUWModerationSubsystem::GiveKudos(const FString& PlayerID, FName Category)
{
	if (!CanGiveKudos(PlayerID))
	{
		return false;
	}

	// Can't give kudos to yourself
	if (PlayerID == LocalTrustData.PlayerID)
	{
		return false;
	}

	FUWPlayerFeedback Feedback;
	Feedback.FromPlayerID = LocalTrustData.PlayerID;
	Feedback.ToPlayerID = PlayerID;
	Feedback.bIsPositive = true;
	Feedback.FeedbackCategory = Category;
	Feedback.Timestamp = FDateTime::Now();

	KudosGivenTimestamps.Add(PlayerID, FDateTime::Now());

	// TODO: Send to server
	return true;
}

bool UUWModerationSubsystem::CanGiveKudos(const FString& PlayerID) const
{
	// Rate limiting - can only give kudos to same player once per day
	if (const FDateTime* LastKudos = KudosGivenTimestamps.Find(PlayerID))
	{
		FTimespan TimeSince = FDateTime::Now() - *LastKudos;
		if (TimeSince.GetTotalHours() < 24.0)
		{
			return false;
		}
	}

	return true;
}

TArray<FName> UUWModerationSubsystem::GetKudosCategories() const
{
	static TArray<FName> Categories = {
		FName("Helpful"),
		FName("Friendly"),
		FName("Creative"),
		FName("Skilled"),
		FName("Funny"),
		FName("Respectful")
	};
	return Categories;
}

TArray<FUWPunishment> UUWModerationSubsystem::GetActivePunishments() const
{
	TArray<FUWPunishment> Active;
	FDateTime Now = FDateTime::Now();

	for (const FUWPunishment& Punishment : ActivePunishments)
	{
		if (Punishment.bIsActive && (Punishment.ExpiresAt == FDateTime::MaxValue() || Punishment.ExpiresAt > Now))
		{
			Active.Add(Punishment);
		}
	}

	return Active;
}

bool UUWModerationSubsystem::IsMuted() const
{
	FDateTime Now = FDateTime::Now();

	for (const FUWPunishment& Punishment : ActivePunishments)
	{
		if (Punishment.Type == EUWPunishmentType::Mute && Punishment.bIsActive)
		{
			if (Punishment.ExpiresAt == FDateTime::MaxValue() || Punishment.ExpiresAt > Now)
			{
				return true;
			}
		}
	}

	return false;
}

bool UUWModerationSubsystem::IsBanned() const
{
	FDateTime Now = FDateTime::Now();

	for (const FUWPunishment& Punishment : ActivePunishments)
	{
		if ((Punishment.Type == EUWPunishmentType::TempBan || Punishment.Type == EUWPunishmentType::PermaBan) && Punishment.bIsActive)
		{
			if (Punishment.ExpiresAt == FDateTime::MaxValue() || Punishment.ExpiresAt > Now)
			{
				return true;
			}
		}
	}

	return false;
}

FTimespan UUWModerationSubsystem::GetMuteRemainingTime() const
{
	FDateTime Now = FDateTime::Now();

	for (const FUWPunishment& Punishment : ActivePunishments)
	{
		if (Punishment.Type == EUWPunishmentType::Mute && Punishment.bIsActive)
		{
			if (Punishment.ExpiresAt != FDateTime::MaxValue() && Punishment.ExpiresAt > Now)
			{
				return Punishment.ExpiresAt - Now;
			}
		}
	}

	return FTimespan::Zero();
}

FTimespan UUWModerationSubsystem::GetBanRemainingTime() const
{
	FDateTime Now = FDateTime::Now();

	for (const FUWPunishment& Punishment : ActivePunishments)
	{
		if ((Punishment.Type == EUWPunishmentType::TempBan || Punishment.Type == EUWPunishmentType::PermaBan) && Punishment.bIsActive)
		{
			if (Punishment.ExpiresAt != FDateTime::MaxValue() && Punishment.ExpiresAt > Now)
			{
				return Punishment.ExpiresAt - Now;
			}
		}
	}

	return FTimespan::Zero();
}

bool UUWModerationSubsystem::AppealPunishment(const FString& PunishmentID, const FString& AppealReason)
{
	for (FUWPunishment& Punishment : ActivePunishments)
	{
		if (Punishment.PunishmentID == PunishmentID)
		{
			if (!Punishment.AppealStatus.IsEmpty())
			{
				return false; // Already appealed
			}

			Punishment.AppealStatus = TEXT("Pending");

			// TODO: Send appeal to server
			return true;
		}
	}

	return false;
}

bool UUWModerationSubsystem::GetWorldModerationSettings(const FString& WorldID, FUWWorldModerationSettings& OutSettings) const
{
	if (const FUWWorldModerationSettings* Settings = WorldModerationCache.Find(WorldID))
	{
		OutSettings = *Settings;
		return true;
	}

	return false;
}

bool UUWModerationSubsystem::SetWorldModerationSettings(const FUWWorldModerationSettings& Settings)
{
	// TODO: Verify ownership/moderator permissions
	WorldModerationCache.Add(Settings.WorldID, Settings);

	// TODO: Send to server
	return true;
}

bool UUWModerationSubsystem::IsModeratorInWorld(const FString& WorldID) const
{
	if (const FUWWorldModerationSettings* Settings = WorldModerationCache.Find(WorldID))
	{
		return Settings->Moderators.Contains(LocalTrustData.PlayerID);
	}
	return false;
}

bool UUWModerationSubsystem::KickPlayerFromWorld(const FString& WorldID, const FString& PlayerID, const FString& Reason)
{
	if (!IsModeratorInWorld(WorldID))
	{
		return false;
	}

	// TODO: Send kick command to server
	return true;
}

bool UUWModerationSubsystem::BanPlayerFromWorld(const FString& WorldID, const FString& PlayerID, const FString& Reason)
{
	if (!IsModeratorInWorld(WorldID))
	{
		return false;
	}

	FUWWorldModerationSettings* Settings = WorldModerationCache.Find(WorldID);
	if (!Settings)
	{
		return false;
	}

	Settings->BannedPlayers.AddUnique(PlayerID);

	// TODO: Send ban command to server
	return true;
}

bool UUWModerationSubsystem::AddWorldModerator(const FString& WorldID, const FString& PlayerID)
{
	// TODO: Verify world ownership
	FUWWorldModerationSettings* Settings = WorldModerationCache.Find(WorldID);
	if (!Settings)
	{
		return false;
	}

	Settings->Moderators.AddUnique(PlayerID);

	// TODO: Send to server
	return true;
}

bool UUWModerationSubsystem::RemoveWorldModerator(const FString& WorldID, const FString& PlayerID)
{
	// TODO: Verify world ownership
	FUWWorldModerationSettings* Settings = WorldModerationCache.Find(WorldID);
	if (!Settings)
	{
		return false;
	}

	Settings->Moderators.Remove(PlayerID);

	// TODO: Send to server
	return true;
}

EUWTrustRank UUWModerationSubsystem::CalculateTrustRank(const FUWTrustData& TrustData) const
{
	// Developer rank is special
	if (TrustData.TrustTags.HasTagExact(FGameplayTag::RequestGameplayTag(FName("Trust.Developer"))))
	{
		return EUWTrustRank::Developer;
	}

	int32 Score = 0;

	// Points from trust points
	Score += TrustData.TrustPoints;

	// Points from playtime (max 200 points, 1 point per hour up to 200 hours)
	Score += FMath::Min((int32)TrustData.TotalPlaytimeHours, 200);

	// Points from account age (max 100 points, 1 point per day up to 100 days)
	Score += FMath::Min(TrustData.AccountAgeDays, 100);

	// Points from worlds visited (max 50 points)
	Score += FMath::Min(TrustData.WorldsVisited, 50);

	// Points from friends (max 100 points, 2 points per friend)
	Score += FMath::Min(TrustData.FriendsCount * 2, 100);

	// Points from positive interactions (max 100 points)
	Score += FMath::Min(TrustData.PositiveInteractions, 100);

	// Points from content creation (max 100 points, 10 per item)
	Score += FMath::Min(TrustData.ContentCreated * 10, 100);

	// Bonus for verification
	if (TrustData.bIsVerified)
	{
		Score += 100;
	}

	// Bonus for supporter
	if (TrustData.bIsSupporter)
	{
		Score += 50;
	}

	// Penalty for reports (10 points per report)
	Score -= TrustData.ReportsAgainst * 10;

	// Penalty for punishments (50 points per punishment)
	Score -= TrustData.PunishmentsReceived * 50;

	// Clamp
	Score = FMath::Max(Score, 0);

	// Determine rank from score
	if (Score >= 800)
	{
		return EUWTrustRank::Veteran;
	}
	else if (Score >= 600)
	{
		return EUWTrustRank::Trusted;
	}
	else if (Score >= 400)
	{
		return EUWTrustRank::Known;
	}
	else if (Score >= 200)
	{
		return EUWTrustRank::User;
	}
	else if (Score >= 50)
	{
		return EUWTrustRank::NewUser;
	}

	return EUWTrustRank::Visitor;
}

void UUWModerationSubsystem::RecalculateTrustRank()
{
	LocalTrustData.TrustRank = CalculateTrustRank(LocalTrustData);
}

void UUWModerationSubsystem::HandlePunishment(const FUWPunishment& Punishment)
{
	ActivePunishments.Add(Punishment);
	OnPunishmentReceived.Broadcast(Punishment);

	// Apply trust reduction if applicable
	if (Punishment.Type == EUWPunishmentType::TrustReduction)
	{
		AddTrustPoints(-100);
	}
}

void UUWModerationSubsystem::CleanupExpiredPunishments()
{
	FDateTime Now = FDateTime::Now();

	for (FUWPunishment& Punishment : ActivePunishments)
	{
		if (Punishment.ExpiresAt != FDateTime::MaxValue() && Punishment.ExpiresAt <= Now)
		{
			Punishment.bIsActive = false;
		}
	}

	// Remove inactive punishments older than 30 days
	ActivePunishments.RemoveAll([&Now](const FUWPunishment& P) {
		return !P.bIsActive && (Now - P.IssuedAt).GetTotalDays() > 30;
	});
}

void UUWModerationSubsystem::LoadData()
{
	// Load from local JSON file (platform-agnostic)
	FString SaveDir = FPaths::ProjectSavedDir() / TEXT("UWorlds");
	FString FilePath = SaveDir / TEXT("ModerationData.json");

	FString JsonString;
	if (FFileHelper::LoadFileToString(JsonString, *FilePath))
	{
		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);

		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
		{
			// Load local trust data
			if (JsonObject->HasField(TEXT("LocalTrustData")))
			{
				TSharedPtr<FJsonObject> TrustObj = JsonObject->GetObjectField(TEXT("LocalTrustData"));
				LocalTrustData.PlayerID = TrustObj->GetStringField(TEXT("PlayerID"));
				LocalTrustData.TrustRank = static_cast<EUWTrustRank>(TrustObj->GetIntegerField(TEXT("TrustRank")));
				LocalTrustData.TrustPoints = TrustObj->GetIntegerField(TEXT("TrustPoints"));
				LocalTrustData.TotalPlaytimeHours = TrustObj->GetNumberField(TEXT("TotalPlaytimeHours"));
				LocalTrustData.AccountAgeDays = TrustObj->GetIntegerField(TEXT("AccountAgeDays"));
				LocalTrustData.WorldsVisited = TrustObj->GetIntegerField(TEXT("WorldsVisited"));
				LocalTrustData.FriendsCount = TrustObj->GetIntegerField(TEXT("FriendsCount"));
				LocalTrustData.PositiveInteractions = TrustObj->GetIntegerField(TEXT("PositiveInteractions"));
				LocalTrustData.ReportsAgainst = TrustObj->GetIntegerField(TEXT("ReportsAgainst"));
				LocalTrustData.PunishmentsReceived = TrustObj->GetIntegerField(TEXT("PunishmentsReceived"));
				LocalTrustData.ContentCreated = TrustObj->GetIntegerField(TEXT("ContentCreated"));
				LocalTrustData.bIsVerified = TrustObj->GetBoolField(TEXT("bIsVerified"));
				LocalTrustData.bIsSupporter = TrustObj->GetBoolField(TEXT("bIsSupporter"));
			}

			// Load safety settings
			if (JsonObject->HasField(TEXT("SafetySettings")))
			{
				TSharedPtr<FJsonObject> SafetyObj = JsonObject->GetObjectField(TEXT("SafetySettings"));
				SafetySettings.MinTrustForAvatars = static_cast<EUWTrustRank>(SafetyObj->GetIntegerField(TEXT("MinTrustForAvatars")));
				SafetySettings.MinTrustForCustomContent = static_cast<EUWTrustRank>(SafetyObj->GetIntegerField(TEXT("MinTrustForCustomContent")));
				SafetySettings.MinTrustForVoice = static_cast<EUWTrustRank>(SafetyObj->GetIntegerField(TEXT("MinTrustForVoice")));
				SafetySettings.MinTrustForMessages = static_cast<EUWTrustRank>(SafetyObj->GetIntegerField(TEXT("MinTrustForMessages")));
				SafetySettings.ContentSafetyLevel = static_cast<EUWContentSafetyLevel>(SafetyObj->GetIntegerField(TEXT("ContentSafetyLevel")));
				SafetySettings.bAutoHideLowTrust = SafetyObj->GetBoolField(TEXT("bAutoHideLowTrust"));
				SafetySettings.PersonalSpaceBubble = SafetyObj->GetNumberField(TEXT("PersonalSpaceBubble"));
				SafetySettings.bBlockUntrustedFriendRequests = SafetyObj->GetBoolField(TEXT("bBlockUntrustedFriendRequests"));
			}

			UE_LOG(LogTemp, Log, TEXT("UWModerationSubsystem: Loaded moderation data from %s"), *FilePath);
		}
	}
	else
	{
		// Initialize with default player ID
		LocalTrustData.PlayerID = FGuid::NewGuid().ToString();
		LocalTrustData.TrustRank = EUWTrustRank::Visitor;
		LocalTrustData.TrustPoints = 0;

		UE_LOG(LogTemp, Log, TEXT("UWModerationSubsystem: No save file found, initializing new player data"));
	}

	// Recalculate rank based on loaded data
	RecalculateTrustRank();
}

void UUWModerationSubsystem::SaveData()
{
	// Save to local JSON file
	FString SaveDir = FPaths::ProjectSavedDir() / TEXT("UWorlds");
	IFileManager::Get().MakeDirectory(*SaveDir, true);

	TSharedPtr<FJsonObject> JsonObject = MakeShareable(new FJsonObject);

	// Save local trust data
	TSharedPtr<FJsonObject> TrustObj = MakeShareable(new FJsonObject);
	TrustObj->SetStringField(TEXT("PlayerID"), LocalTrustData.PlayerID);
	TrustObj->SetNumberField(TEXT("TrustRank"), static_cast<int32>(LocalTrustData.TrustRank));
	TrustObj->SetNumberField(TEXT("TrustPoints"), LocalTrustData.TrustPoints);
	TrustObj->SetNumberField(TEXT("TotalPlaytimeHours"), LocalTrustData.TotalPlaytimeHours);
	TrustObj->SetNumberField(TEXT("AccountAgeDays"), LocalTrustData.AccountAgeDays);
	TrustObj->SetNumberField(TEXT("WorldsVisited"), LocalTrustData.WorldsVisited);
	TrustObj->SetNumberField(TEXT("FriendsCount"), LocalTrustData.FriendsCount);
	TrustObj->SetNumberField(TEXT("PositiveInteractions"), LocalTrustData.PositiveInteractions);
	TrustObj->SetNumberField(TEXT("ReportsAgainst"), LocalTrustData.ReportsAgainst);
	TrustObj->SetNumberField(TEXT("PunishmentsReceived"), LocalTrustData.PunishmentsReceived);
	TrustObj->SetNumberField(TEXT("ContentCreated"), LocalTrustData.ContentCreated);
	TrustObj->SetBoolField(TEXT("bIsVerified"), LocalTrustData.bIsVerified);
	TrustObj->SetBoolField(TEXT("bIsSupporter"), LocalTrustData.bIsSupporter);
	JsonObject->SetObjectField(TEXT("LocalTrustData"), TrustObj);

	// Save safety settings
	TSharedPtr<FJsonObject> SafetyObj = MakeShareable(new FJsonObject);
	SafetyObj->SetNumberField(TEXT("MinTrustForAvatars"), static_cast<int32>(SafetySettings.MinTrustForAvatars));
	SafetyObj->SetNumberField(TEXT("MinTrustForCustomContent"), static_cast<int32>(SafetySettings.MinTrustForCustomContent));
	SafetyObj->SetNumberField(TEXT("MinTrustForVoice"), static_cast<int32>(SafetySettings.MinTrustForVoice));
	SafetyObj->SetNumberField(TEXT("MinTrustForMessages"), static_cast<int32>(SafetySettings.MinTrustForMessages));
	SafetyObj->SetNumberField(TEXT("ContentSafetyLevel"), static_cast<int32>(SafetySettings.ContentSafetyLevel));
	SafetyObj->SetBoolField(TEXT("bAutoHideLowTrust"), SafetySettings.bAutoHideLowTrust);
	SafetyObj->SetNumberField(TEXT("PersonalSpaceBubble"), SafetySettings.PersonalSpaceBubble);
	SafetyObj->SetBoolField(TEXT("bBlockUntrustedFriendRequests"), SafetySettings.bBlockUntrustedFriendRequests);
	JsonObject->SetObjectField(TEXT("SafetySettings"), SafetyObj);

	// Serialize and save
	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer);

	FString FilePath = SaveDir / TEXT("ModerationData.json");
	if (FFileHelper::SaveStringToFile(OutputString, *FilePath))
	{
		UE_LOG(LogTemp, Verbose, TEXT("UWModerationSubsystem: Saved moderation data to %s"), *FilePath);
	}
}
