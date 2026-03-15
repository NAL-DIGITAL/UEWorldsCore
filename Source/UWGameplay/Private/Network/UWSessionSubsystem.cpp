// Copyright NALWorlds Team. All Rights Reserved.

#include "Network/UWSessionSubsystem.h"
#include "Online.h"
#include "OnlineSubsystem.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"

void UUWSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWSessionSubsystem: No online session interface available."));
		return;
	}

	CreateCompleteDelegateHandle = SessionInterface->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &UUWSessionSubsystem::OnCreateSessionComplete));

	DestroyCompleteDelegateHandle = SessionInterface->AddOnDestroySessionCompleteDelegate_Handle(
		FOnDestroySessionCompleteDelegate::CreateUObject(this, &UUWSessionSubsystem::OnDestroySessionComplete));

	FindCompleteDelegateHandle = SessionInterface->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &UUWSessionSubsystem::OnFindSessionsComplete));

	JoinCompleteDelegateHandle = SessionInterface->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &UUWSessionSubsystem::OnJoinSessionComplete));
}

void UUWSessionSubsystem::Deinitialize()
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (SessionInterface.IsValid())
	{
		SessionInterface->ClearOnCreateSessionCompleteDelegate_Handle(CreateCompleteDelegateHandle);
		SessionInterface->ClearOnDestroySessionCompleteDelegate_Handle(DestroyCompleteDelegateHandle);
		SessionInterface->ClearOnFindSessionsCompleteDelegate_Handle(FindCompleteDelegateHandle);
		SessionInterface->ClearOnJoinSessionCompleteDelegate_Handle(JoinCompleteDelegateHandle);
	}

	Super::Deinitialize();
}

IOnlineSessionPtr UUWSessionSubsystem::GetSessionInterface() const
{
	const IOnlineSubsystem* OnlineSub = IOnlineSubsystem::Get();
	if (!OnlineSub)
	{
		return nullptr;
	}
	return OnlineSub->GetSessionInterface();
}

void UUWSessionSubsystem::SetState(EUWSessionState NewState)
{
	if (CurrentState != NewState)
	{
		CurrentState = NewState;
		OnSessionStateChanged.Broadcast(NewState);
	}
}

void UUWSessionSubsystem::CreateSession(int32 MaxPlayers, bool bIsLAN, FName MapName)
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("UUWSessionSubsystem::CreateSession - No session interface."));
		return;
	}

	if (CurrentState != EUWSessionState::None)
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWSessionSubsystem::CreateSession - Session already in state %d, cannot create."),
			static_cast<int32>(CurrentState));
		return;
	}

	SetState(EUWSessionState::Creating);

	FOnlineSessionSettings SessionSettings;
	SessionSettings.NumPublicConnections = MaxPlayers;
	SessionSettings.bIsLANMatch = bIsLAN;
	SessionSettings.bShouldAdvertise = true;
	SessionSettings.bUsesPresence = true;
	SessionSettings.bAllowJoinInProgress = true;
	SessionSettings.bAllowJoinViaPresence = true;

	if (!MapName.IsNone())
	{
		SessionSettings.Set(SETTING_MAPNAME, MapName.ToString(), EOnlineDataAdvertisementType::ViaOnlineService);
	}

	SessionInterface->CreateSession(0, NAME_GameSession, SessionSettings);
}

void UUWSessionSubsystem::JoinSessionByIndex(int32 SearchResultIndex)
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("UUWSessionSubsystem::JoinSessionByIndex - No session interface."));
		return;
	}

	if (!SessionSearch.IsValid() || !SessionSearch->SearchResults.IsValidIndex(SearchResultIndex))
	{
		UE_LOG(LogTemp, Error, TEXT("UUWSessionSubsystem::JoinSessionByIndex - Invalid search result index %d."), SearchResultIndex);
		return;
	}

	SetState(EUWSessionState::Joining);
	SessionInterface->JoinSession(0, NAME_GameSession, SessionSearch->SearchResults[SearchResultIndex]);
}

void UUWSessionSubsystem::DestroySession()
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("UUWSessionSubsystem::DestroySession - No session interface."));
		return;
	}

	if (CurrentState != EUWSessionState::Active)
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWSessionSubsystem::DestroySession - No active session to destroy."));
		return;
	}

	SetState(EUWSessionState::Destroying);
	SessionInterface->DestroySession(NAME_GameSession);
}

void UUWSessionSubsystem::FindSessions(int32 MaxResults, bool bIsLAN)
{
	IOnlineSessionPtr SessionInterface = GetSessionInterface();
	if (!SessionInterface.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("UUWSessionSubsystem::FindSessions - No session interface."));
		return;
	}

	SessionSearch = MakeShared<FOnlineSessionSearch>();
	SessionSearch->MaxSearchResults = FMath::Max(MaxResults, 1);
	SessionSearch->bIsLanQuery = bIsLAN;
	// Presence-based filtering is handled by bUsesPresence on session settings; no query param needed in UE 5.7+

	SessionInterface->FindSessions(0, SessionSearch.ToSharedRef());
}

int32 UUWSessionSubsystem::GetSearchResultCount() const
{
	if (!SessionSearch.IsValid())
	{
		return 0;
	}
	return SessionSearch->SearchResults.Num();
}

int32 UUWSessionSubsystem::GetSearchResultMaxPlayers(int32 Index) const
{
	if (!SessionSearch.IsValid() || !SessionSearch->SearchResults.IsValidIndex(Index))
	{
		return 0;
	}
	return SessionSearch->SearchResults[Index].Session.SessionSettings.NumPublicConnections;
}

int32 UUWSessionSubsystem::GetSearchResultPing(int32 Index) const
{
	if (!SessionSearch.IsValid() || !SessionSearch->SearchResults.IsValidIndex(Index))
	{
		return -1;
	}
	return SessionSearch->SearchResults[Index].PingInMs;
}

void UUWSessionSubsystem::OnCreateSessionComplete(FName SessionName, bool bSuccess)
{
	if (bSuccess)
	{
		UE_LOG(LogTemp, Log, TEXT("UUWSessionSubsystem: Session '%s' created successfully."), *SessionName.ToString());
		SetState(EUWSessionState::Active);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("UUWSessionSubsystem: Failed to create session '%s'."), *SessionName.ToString());
		SetState(EUWSessionState::None);
	}
}

void UUWSessionSubsystem::OnDestroySessionComplete(FName SessionName, bool bSuccess)
{
	if (bSuccess)
	{
		UE_LOG(LogTemp, Log, TEXT("UUWSessionSubsystem: Session '%s' destroyed."), *SessionName.ToString());
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWSessionSubsystem: Failed to destroy session '%s'."), *SessionName.ToString());
	}
	SetState(EUWSessionState::None);
}

void UUWSessionSubsystem::OnFindSessionsComplete(bool bSuccess)
{
	if (bSuccess && SessionSearch.IsValid())
	{
		UE_LOG(LogTemp, Log, TEXT("UUWSessionSubsystem: Found %d sessions."), SessionSearch->SearchResults.Num());
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWSessionSubsystem: Session search failed or no results."));
	}
	OnSessionsFound.Broadcast();
}

void UUWSessionSubsystem::OnJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	if (Result == EOnJoinSessionCompleteResult::Success)
	{
		UE_LOG(LogTemp, Log, TEXT("UUWSessionSubsystem: Joined session '%s'."), *SessionName.ToString());
		SetState(EUWSessionState::Active);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("UUWSessionSubsystem: Failed to join session '%s' (result: %d)."),
			*SessionName.ToString(), static_cast<int32>(Result));
		SetState(EUWSessionState::None);
	}
}
