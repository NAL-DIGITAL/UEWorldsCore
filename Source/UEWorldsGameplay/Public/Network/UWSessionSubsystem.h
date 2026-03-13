// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "UWSessionSubsystem.generated.h"

UENUM(BlueprintType)
enum class EUWSessionState : uint8
{
	None,
	Creating,
	Active,
	Joining,
	Destroying
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSessionStateChanged, EUWSessionState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWSessionsFound);

/**
 * Manages online sessions: creation, discovery, joining, and destruction.
 * Wraps the OnlineSubsystem session interface for Blueprint-friendly usage.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Create a new session with the given parameters. */
	UFUNCTION(BlueprintCallable, Category = "UW|Session")
	void CreateSession(int32 MaxPlayers, bool bIsLAN, FName MapName);

	/** Join a session by index into the last search results. */
	UFUNCTION(BlueprintCallable, Category = "UW|Session")
	void JoinSessionByIndex(int32 SearchResultIndex);

	/** Destroy the current session. */
	UFUNCTION(BlueprintCallable, Category = "UW|Session")
	void DestroySession();

	/** Search for available sessions. */
	UFUNCTION(BlueprintCallable, Category = "UW|Session")
	void FindSessions(int32 MaxResults, bool bIsLAN);

	/** Get the number of results from the last search. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Session")
	int32 GetSearchResultCount() const;

	/** Get the max players for a search result by index. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Session")
	int32 GetSearchResultMaxPlayers(int32 Index) const;

	/** Get the ping for a search result by index. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Session")
	int32 GetSearchResultPing(int32 Index) const;

	/** Current session state. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Session")
	EUWSessionState CurrentState = EUWSessionState::None;

	/** Broadcast when session state changes. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Session")
	FUWSessionStateChanged OnSessionStateChanged;

	/** Broadcast when session search completes. Use GetSearchResult* to inspect results. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Session")
	FUWSessionsFound OnSessionsFound;

protected:
	void SetState(EUWSessionState NewState);

	void OnCreateSessionComplete(FName SessionName, bool bSuccess);
	void OnDestroySessionComplete(FName SessionName, bool bSuccess);
	void OnFindSessionsComplete(bool bSuccess);
	void OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);

	TSharedPtr<FOnlineSessionSearch> SessionSearch;

	FDelegateHandle CreateCompleteDelegateHandle;
	FDelegateHandle DestroyCompleteDelegateHandle;
	FDelegateHandle FindCompleteDelegateHandle;
	FDelegateHandle JoinCompleteDelegateHandle;

	IOnlineSessionPtr GetSessionInterface() const;
};
