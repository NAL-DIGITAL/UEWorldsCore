// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Social/UWModerationTypes.h"
#include "UWModerationSubsystem.generated.h"

/**
 * UWModerationSubsystem - Manages player reports, moderation actions,
 * chat filtering, and moderation history. Integrates with the trust tracker
 * for reputation-based enforcement.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWModerationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Get subsystem from world context */
	UFUNCTION(BlueprintPure, Category = "UW Social|Moderation", meta = (WorldContext = "WorldContextObject"))
	static UUWModerationSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Reports ==========

	/** Submit a report against a player */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Moderation")
	FString SubmitReport(const FString& ReportedPlayerID, EUWReportCategory Category, const FString& Description);

	/** Get all reports filed by the local player */
	UFUNCTION(BlueprintPure, Category = "UW Social|Moderation")
	TArray<FUWPlayerReport> GetMyReports() const;

	/** Check if a report can be filed (rate limiting) */
	UFUNCTION(BlueprintPure, Category = "UW Social|Moderation")
	bool CanSubmitReport() const;

	// ========== Moderation Actions (Moderator/Admin) ==========

	/** Apply a moderation action to a player */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Moderation")
	bool ApplyModerationAction(const FString& PlayerID, EUWModerationAction Action, const FString& Reason, int32 DurationSeconds = 0);

	/** Revoke an active moderation entry */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Moderation")
	bool RevokeModerationEntry(const FString& EntryID);

	/** Get moderation history for a player */
	UFUNCTION(BlueprintPure, Category = "UW Social|Moderation")
	TArray<FUWModerationEntry> GetModerationHistory(const FString& PlayerID) const;

	/** Get active moderation entries for a player */
	UFUNCTION(BlueprintPure, Category = "UW Social|Moderation")
	TArray<FUWModerationEntry> GetActiveModerationEntries(const FString& PlayerID) const;

	/** Get the current moderation status of a player */
	UFUNCTION(BlueprintPure, Category = "UW Social|Moderation")
	EUWModerationStatus GetPlayerModerationStatus(const FString& PlayerID) const;

	// ========== Chat Filtering ==========

	/** Filter a chat message string. Returns filtered version. */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Moderation")
	FString FilterChatMessage(const FString& RawMessage, bool& bWasFiltered);

	/** Get chat filter configuration */
	UFUNCTION(BlueprintPure, Category = "UW Social|Moderation")
	FUWChatFilterConfig GetChatFilterConfig() const;

	/** Set chat filter configuration */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Moderation")
	void SetChatFilterConfig(const FUWChatFilterConfig& Config);

	/** Add a word to the custom filter list */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Moderation")
	void AddFilterWord(const FString& Word);

	/** Remove a word from the custom filter list */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Moderation")
	void RemoveFilterWord(const FString& Word);

	// ========== Player Status Queries ==========

	/** Check if a player is currently banned */
	UFUNCTION(BlueprintPure, Category = "UW Social|Moderation")
	bool IsPlayerBanned(const FString& PlayerID) const;

	/** Check if a player is currently muted */
	UFUNCTION(BlueprintPure, Category = "UW Social|Moderation")
	bool IsPlayerMuted(const FString& PlayerID) const;

	/** Check if a player is restricted */
	UFUNCTION(BlueprintPure, Category = "UW Social|Moderation")
	bool IsPlayerRestricted(const FString& PlayerID) const;

	// ========== Events ==========

	/** Fired when a report is submitted */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Moderation|Events")
	FUWOnReportSubmitted OnReportSubmitted;

	/** Fired when a moderation action is applied */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Moderation|Events")
	FUWOnModerationAction OnModerationAction;

	/** Fired when a player's moderation status changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Moderation|Events")
	FUWOnPlayerModerationStatusChanged OnPlayerModerationStatusChanged;

protected:
	/** All submitted reports */
	UPROPERTY()
	TArray<FUWPlayerReport> Reports;

	/** All moderation entries indexed by player ID */
	TMultiMap<FString, FUWModerationEntry> ModerationEntries;

	/** Chat filter configuration */
	FUWChatFilterConfig ChatFilterConfig;

	/** Built-in profanity word list */
	TSet<FString> BuiltInFilterWords;

	/** Last report time (for rate limiting) */
	double LastReportTime = 0.0;

	/** Minimum seconds between reports */
	float ReportCooldownSeconds = 30.0f;

	/** Generate a unique report ID */
	FString GenerateReportID() const;

	/** Generate a unique moderation entry ID */
	FString GenerateEntryID() const;

	/** Initialize built-in filter word list */
	void InitializeFilterWords();

	/** Check if a word matches filter list (case-insensitive) */
	bool IsWordFiltered(const FString& Word) const;

	/** Compute the effective moderation status from active entries */
	EUWModerationStatus ComputeEffectiveStatus(const FString& PlayerID) const;

	/** Clean up expired moderation entries */
	void CleanExpiredEntries();
};
