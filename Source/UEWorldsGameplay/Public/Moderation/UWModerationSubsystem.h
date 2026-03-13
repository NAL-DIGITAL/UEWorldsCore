// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWModerationTypes.h"
#include "UWModerationSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTrustRankChanged, EUWTrustRank, NewRank);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnReportSubmitted, const FString&, ReportID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPunishmentReceived, const FUWPunishment&, Punishment);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWModerationPlayerKicked, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPlayerTrustChanged, const FString&, PlayerID, EUWTrustRank, NewRank);

/**
 * Moderation subsystem - manages trust, reports, and safety
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWModerationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Trust ---

	// Get local player's trust data
	UFUNCTION(BlueprintCallable, Category = "Moderation|Trust")
	FUWTrustData GetLocalTrustData() const { return LocalTrustData; }

	// Get local player's trust rank
	UFUNCTION(BlueprintCallable, Category = "Moderation|Trust")
	EUWTrustRank GetLocalTrustRank() const { return LocalTrustData.TrustRank; }

	// Get trust data for player
	UFUNCTION(BlueprintCallable, Category = "Moderation|Trust")
	bool GetPlayerTrustData(const FString& PlayerID, FUWTrustData& OutTrustData) const;

	// Get trust rank for player
	UFUNCTION(BlueprintCallable, Category = "Moderation|Trust")
	EUWTrustRank GetPlayerTrustRank(const FString& PlayerID) const;

	// Get trust rank display name
	UFUNCTION(BlueprintCallable, Category = "Moderation|Trust")
	FText GetTrustRankDisplayName(EUWTrustRank Rank) const;

	// Get trust rank color
	UFUNCTION(BlueprintCallable, Category = "Moderation|Trust")
	FLinearColor GetTrustRankColor(EUWTrustRank Rank) const;

	// Add trust points (internal use)
	void AddTrustPoints(int32 Points);

	// Update trust data
	void UpdateTrustData(const FUWTrustData& TrustData);

	// --- Reporting ---

	// Report player
	UFUNCTION(BlueprintCallable, Category = "Moderation|Report")
	bool ReportPlayer(const FString& PlayerID, EUWReportReason Reason, const FString& Description, const TArray<FString>& Evidence);

	// Get my submitted reports
	UFUNCTION(BlueprintCallable, Category = "Moderation|Report")
	TArray<FUWReport> GetMyReports() const { return MyReports; }

	// Can report player (rate limiting)
	UFUNCTION(BlueprintCallable, Category = "Moderation|Report")
	bool CanReportPlayer(const FString& PlayerID) const;

	// --- Safety Settings ---

	// Get safety settings
	UFUNCTION(BlueprintCallable, Category = "Moderation|Safety")
	FUWSafetySettings GetSafetySettings() const { return SafetySettings; }

	// Set safety settings
	UFUNCTION(BlueprintCallable, Category = "Moderation|Safety")
	void SetSafetySettings(const FUWSafetySettings& Settings);

	// Should show player based on trust
	UFUNCTION(BlueprintCallable, Category = "Moderation|Safety")
	bool ShouldShowPlayer(const FString& PlayerID) const;

	// Should show avatar based on trust
	UFUNCTION(BlueprintCallable, Category = "Moderation|Safety")
	bool ShouldShowAvatar(const FString& PlayerID) const;

	// Should allow voice from player
	UFUNCTION(BlueprintCallable, Category = "Moderation|Safety")
	bool ShouldAllowVoice(const FString& PlayerID) const;

	// Should allow messages from player
	UFUNCTION(BlueprintCallable, Category = "Moderation|Safety")
	bool ShouldAllowMessages(const FString& PlayerID) const;

	// --- Feedback ---

	// Give positive feedback (kudos)
	UFUNCTION(BlueprintCallable, Category = "Moderation|Feedback")
	bool GiveKudos(const FString& PlayerID, FName Category);

	// Can give kudos (rate limiting)
	UFUNCTION(BlueprintCallable, Category = "Moderation|Feedback")
	bool CanGiveKudos(const FString& PlayerID) const;

	// Get kudos categories
	UFUNCTION(BlueprintCallable, Category = "Moderation|Feedback")
	TArray<FName> GetKudosCategories() const;

	// --- Punishments ---

	// Get active punishments
	UFUNCTION(BlueprintCallable, Category = "Moderation|Punishment")
	TArray<FUWPunishment> GetActivePunishments() const;

	// Is currently muted
	UFUNCTION(BlueprintCallable, Category = "Moderation|Punishment")
	bool IsMuted() const;

	// Is currently banned
	UFUNCTION(BlueprintCallable, Category = "Moderation|Punishment")
	bool IsBanned() const;

	// Get mute remaining time
	UFUNCTION(BlueprintCallable, Category = "Moderation|Punishment")
	FTimespan GetMuteRemainingTime() const;

	// Get ban remaining time
	UFUNCTION(BlueprintCallable, Category = "Moderation|Punishment")
	FTimespan GetBanRemainingTime() const;

	// Appeal punishment
	UFUNCTION(BlueprintCallable, Category = "Moderation|Punishment")
	bool AppealPunishment(const FString& PunishmentID, const FString& AppealReason);

	// --- World Moderation (for world owners) ---

	// Get world moderation settings
	UFUNCTION(BlueprintCallable, Category = "Moderation|World")
	bool GetWorldModerationSettings(const FString& WorldID, FUWWorldModerationSettings& OutSettings) const;

	// Set world moderation settings
	UFUNCTION(BlueprintCallable, Category = "Moderation|World")
	bool SetWorldModerationSettings(const FUWWorldModerationSettings& Settings);

	// Is moderator in world
	UFUNCTION(BlueprintCallable, Category = "Moderation|World")
	bool IsModeratorInWorld(const FString& WorldID) const;

	// Kick player from world (moderator action)
	UFUNCTION(BlueprintCallable, Category = "Moderation|World")
	bool KickPlayerFromWorld(const FString& WorldID, const FString& PlayerID, const FString& Reason);

	// Ban player from world (moderator action)
	UFUNCTION(BlueprintCallable, Category = "Moderation|World")
	bool BanPlayerFromWorld(const FString& WorldID, const FString& PlayerID, const FString& Reason);

	// Add moderator to world
	UFUNCTION(BlueprintCallable, Category = "Moderation|World")
	bool AddWorldModerator(const FString& WorldID, const FString& PlayerID);

	// Remove moderator from world
	UFUNCTION(BlueprintCallable, Category = "Moderation|World")
	bool RemoveWorldModerator(const FString& WorldID, const FString& PlayerID);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Moderation|Events")
	FOnTrustRankChanged OnTrustRankChanged;

	UPROPERTY(BlueprintAssignable, Category = "Moderation|Events")
	FOnReportSubmitted OnReportSubmitted;

	UPROPERTY(BlueprintAssignable, Category = "Moderation|Events")
	FOnPunishmentReceived OnPunishmentReceived;

	UPROPERTY(BlueprintAssignable, Category = "Moderation|Events")
	FUWModerationPlayerKicked OnPlayerKicked;

	UPROPERTY(BlueprintAssignable, Category = "Moderation|Events")
	FOnPlayerTrustChanged OnPlayerTrustChanged;

protected:
	// Local player trust data
	UPROPERTY()
	FUWTrustData LocalTrustData;

	// Cached trust data for other players
	UPROPERTY()
	TMap<FString, FUWTrustData> CachedTrustData;

	// Safety settings
	UPROPERTY()
	FUWSafetySettings SafetySettings;

	// My submitted reports
	UPROPERTY()
	TArray<FUWReport> MyReports;

	// Active punishments
	UPROPERTY()
	TArray<FUWPunishment> ActivePunishments;

	// Kudos given timestamps (for rate limiting)
	UPROPERTY()
	TMap<FString, FDateTime> KudosGivenTimestamps;

	// Reports submitted timestamps (for rate limiting)
	UPROPERTY()
	TMap<FString, FDateTime> ReportTimestamps;

	// World moderation settings cache
	UPROPERTY()
	TMap<FString, FUWWorldModerationSettings> WorldModerationCache;

	// Calculate trust rank from points
	EUWTrustRank CalculateTrustRank(const FUWTrustData& TrustData) const;

	// Update trust rank based on current data
	void RecalculateTrustRank();

	// Handle incoming punishment (from server)
	void HandlePunishment(const FUWPunishment& Punishment);

	// Clean up expired punishments
	void CleanupExpiredPunishments();

	// Timer for periodic cleanup
	FTimerHandle CleanupTimerHandle;

	// Load/save
	void LoadData();
	void SaveData();
};
