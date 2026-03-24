// Copyright NALWorlds Team. All Rights Reserved.

#include "Season/UWSeasonPassSubsystem.h"
#include "UWProgression.h"
#include "Kismet/GameplayStatics.h"
#include "Save/UWSaveGame.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

const FString UUWSeasonPassSubsystem::SaveSlotName = TEXT("UWSeasonPass");

// ============================================================================
// Lifecycle
// ============================================================================

void UUWSeasonPassSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LoadSeasonProgress();

	// Set up periodic timers
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UWorld* World = GI->GetWorld())
		{
			// Passive XP tick every 6 seconds (accumulates fractional minutes)
			World->GetTimerManager().SetTimer(
				PassiveXPTimerHandle,
				this,
				&UUWSeasonPassSubsystem::TickPassiveXP,
				6.0f,
				true
			);

			// Season status check every 60 seconds
			World->GetTimerManager().SetTimer(
				SeasonCheckTimerHandle,
				this,
				&UUWSeasonPassSubsystem::CheckSeasonStatus,
				60.0f,
				true
			);
		}
	}

	UE_LOG(LogUWProgression, Log, TEXT("UWSeasonPassSubsystem initialized (has season: %s)"),
		bHasActiveSeason ? *ActiveSeason.SeasonID.ToString() : TEXT("none"));
}

void UUWSeasonPassSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UWorld* World = GI->GetWorld())
		{
			World->GetTimerManager().ClearTimer(PassiveXPTimerHandle);
			World->GetTimerManager().ClearTimer(SeasonCheckTimerHandle);
		}
	}

	SaveSeasonProgress();
	Super::Deinitialize();
}

// ============================================================================
// Season Management
// ============================================================================

void UUWSeasonPassSubsystem::RegisterSeason(const FUWSeasonDefinition& Definition)
{
	if (Definition.SeasonID.IsNone())
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWSeasonPassSubsystem: Cannot register season with empty SeasonID"));
		return;
	}

	// If replacing a different season, clear the end-broadcast flag
	if (bHasActiveSeason && ActiveSeason.SeasonID != Definition.SeasonID)
	{
		bSeasonEndBroadcast = false;
	}

	ActiveSeason = Definition;
	bHasActiveSeason = true;

	UE_LOG(LogUWProgression, Log, TEXT("UWSeasonPassSubsystem: Registered season '%s' (S%d, tiers=%d, XP/tier=%d, free rewards=%d, premium rewards=%d, challenges=%d)"),
		*Definition.SeasonName.ToString(),
		Definition.SeasonNumber,
		Definition.MaxTier,
		Definition.XPPerTier,
		Definition.FreeRewards.Num(),
		Definition.PremiumRewards.Num(),
		Definition.Challenges.Num());

	SaveSeasonProgress();
}

bool UUWSeasonPassSubsystem::GetActiveSeason(FUWSeasonDefinition& OutSeason) const
{
	if (!bHasActiveSeason)
	{
		return false;
	}
	OutSeason = ActiveSeason;
	return true;
}

EUWSeasonState UUWSeasonPassSubsystem::GetSeasonState() const
{
	if (!bHasActiveSeason)
	{
		return EUWSeasonState::Expired;
	}
	return ActiveSeason.GetState();
}

FTimespan UUWSeasonPassSubsystem::GetTimeRemaining() const
{
	if (!bHasActiveSeason)
	{
		return FTimespan::Zero();
	}
	return ActiveSeason.GetTimeRemaining();
}

// ============================================================================
// Player Progress
// ============================================================================

int32 UUWSeasonPassSubsystem::GetPlayerTier(const FString& PlayerID) const
{
	const FUWPlayerSeasonProgress* Progress = FindProgress(PlayerID);
	if (!Progress)
	{
		return 0;
	}
	return Progress->CurrentTier;
}

int32 UUWSeasonPassSubsystem::GetPlayerSeasonXP(const FString& PlayerID) const
{
	const FUWPlayerSeasonProgress* Progress = FindProgress(PlayerID);
	if (!Progress)
	{
		return 0;
	}
	return Progress->CurrentXP;
}

void UUWSeasonPassSubsystem::AddSeasonXP(const FString& PlayerID, int32 Amount)
{
	if (Amount <= 0 || !bHasActiveSeason)
	{
		return;
	}

	// Only grant XP during Active or Ending states
	const EUWSeasonState State = ActiveSeason.GetState();
	if (State != EUWSeasonState::Active && State != EUWSeasonState::Ending)
	{
		return;
	}

	FUWPlayerSeasonProgress& Progress = GetOrCreateProgress(PlayerID);
	const int32 OldTier = Progress.CurrentTier;

	Progress.CurrentXP += Amount;

	// Recalculate tier
	const int32 NewTier = ActiveSeason.GetTierForXP(Progress.CurrentXP);
	Progress.CurrentTier = NewTier;

	// Fire tier-up events for each tier gained
	if (NewTier > OldTier)
	{
		for (int32 T = OldTier + 1; T <= NewTier; T++)
		{
			UE_LOG(LogUWProgression, Log, TEXT("UWSeasonPassSubsystem: Player '%s' reached tier %d (XP: %d)"),
				*PlayerID, T, Progress.CurrentXP);
			OnTierUp.Broadcast(PlayerID, T);
		}
	}

	SaveSeasonProgress();
}

bool UUWSeasonPassSubsystem::HasPremiumPass(const FString& PlayerID) const
{
	const FUWPlayerSeasonProgress* Progress = FindProgress(PlayerID);
	if (!Progress)
	{
		return false;
	}
	return Progress->bHasPremium;
}

void UUWSeasonPassSubsystem::GrantPremiumPass(const FString& PlayerID)
{
	if (!bHasActiveSeason)
	{
		return;
	}

	FUWPlayerSeasonProgress& Progress = GetOrCreateProgress(PlayerID);
	if (Progress.bHasPremium)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWSeasonPassSubsystem: Player '%s' already has premium pass"), *PlayerID);
		return;
	}

	Progress.bHasPremium = true;
	OnPremiumUnlocked.Broadcast(PlayerID);

	UE_LOG(LogUWProgression, Log, TEXT("UWSeasonPassSubsystem: Premium pass granted to player '%s'"), *PlayerID);

	SaveSeasonProgress();
}

// ============================================================================
// Rewards
// ============================================================================

TArray<FUWSeasonReward> UUWSeasonPassSubsystem::GetUnclaimedRewards(const FString& PlayerID) const
{
	TArray<FUWSeasonReward> Result;
	if (!bHasActiveSeason)
	{
		return Result;
	}

	const FUWPlayerSeasonProgress* Progress = FindProgress(PlayerID);
	if (!Progress)
	{
		return Result;
	}

	const int32 CurrentTier = Progress->CurrentTier;

	// Collect free rewards that are unlocked but not claimed
	for (const FUWSeasonReward& Reward : ActiveSeason.FreeRewards)
	{
		if (Reward.Tier <= CurrentTier)
		{
			const FString Key = MakeClaimKey(Reward.Tier, EUWSeasonRewardTrack::Free);
			if (!Progress->ClaimedRewards.Contains(Key))
			{
				Result.Add(Reward);
			}
		}
	}

	// Collect premium rewards if the player owns the premium pass
	if (Progress->bHasPremium)
	{
		for (const FUWSeasonReward& Reward : ActiveSeason.PremiumRewards)
		{
			if (Reward.Tier <= CurrentTier)
			{
				const FString Key = MakeClaimKey(Reward.Tier, EUWSeasonRewardTrack::Premium);
				if (!Progress->ClaimedRewards.Contains(Key))
				{
					Result.Add(Reward);
				}
			}
		}
	}

	return Result;
}

bool UUWSeasonPassSubsystem::ClaimReward(const FString& PlayerID, int32 Tier, EUWSeasonRewardTrack Track)
{
	if (!bHasActiveSeason)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWSeasonPassSubsystem: No active season for reward claim"));
		return false;
	}

	// Cannot claim after expired
	const EUWSeasonState State = ActiveSeason.GetState();
	if (State == EUWSeasonState::Upcoming || State == EUWSeasonState::Expired)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWSeasonPassSubsystem: Cannot claim rewards in state %d"), static_cast<int32>(State));
		return false;
	}

	FUWPlayerSeasonProgress& Progress = GetOrCreateProgress(PlayerID);

	// Check tier is reached
	if (Tier > Progress.CurrentTier)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWSeasonPassSubsystem: Player '%s' has not reached tier %d (current: %d)"),
			*PlayerID, Tier, Progress.CurrentTier);
		return false;
	}

	// Check premium access for premium track
	if (Track == EUWSeasonRewardTrack::Premium && !Progress.bHasPremium)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWSeasonPassSubsystem: Player '%s' does not have premium pass"), *PlayerID);
		return false;
	}

	// Check not already claimed
	const FString Key = MakeClaimKey(Tier, Track);
	if (Progress.ClaimedRewards.Contains(Key))
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWSeasonPassSubsystem: Reward %s already claimed by player '%s'"), *Key, *PlayerID);
		return false;
	}

	// Find the reward definition
	const TArray<FUWSeasonReward>& RewardList = (Track == EUWSeasonRewardTrack::Free) ? ActiveSeason.FreeRewards : ActiveSeason.PremiumRewards;
	const FUWSeasonReward* FoundReward = nullptr;
	for (const FUWSeasonReward& R : RewardList)
	{
		if (R.Tier == Tier)
		{
			FoundReward = &R;
			break;
		}
	}

	if (!FoundReward)
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWSeasonPassSubsystem: No reward found for tier %d track %d"),
			Tier, static_cast<int32>(Track));
		return false;
	}

	// Mark as claimed
	Progress.ClaimedRewards.Add(Key);

	UE_LOG(LogUWProgression, Log, TEXT("UWSeasonPassSubsystem: Player '%s' claimed reward '%s' (tier %d, %s)"),
		*PlayerID, *FoundReward->DisplayName.ToString(), Tier,
		Track == EUWSeasonRewardTrack::Free ? TEXT("Free") : TEXT("Premium"));

	OnRewardClaimed.Broadcast(PlayerID, *FoundReward);

	SaveSeasonProgress();
	return true;
}

bool UUWSeasonPassSubsystem::HasClaimedReward(const FString& PlayerID, int32 Tier, EUWSeasonRewardTrack Track) const
{
	const FUWPlayerSeasonProgress* Progress = FindProgress(PlayerID);
	if (!Progress)
	{
		return false;
	}
	return Progress->ClaimedRewards.Contains(MakeClaimKey(Tier, Track));
}

TArray<FUWSeasonReward> UUWSeasonPassSubsystem::GetRewardsForTier(int32 Tier) const
{
	TArray<FUWSeasonReward> Result;
	if (!bHasActiveSeason)
	{
		return Result;
	}

	for (const FUWSeasonReward& R : ActiveSeason.FreeRewards)
	{
		if (R.Tier == Tier)
		{
			Result.Add(R);
		}
	}
	for (const FUWSeasonReward& R : ActiveSeason.PremiumRewards)
	{
		if (R.Tier == Tier)
		{
			Result.Add(R);
		}
	}

	return Result;
}

// ============================================================================
// Challenges
// ============================================================================

TArray<FUWSeasonChallengeProgress> UUWSeasonPassSubsystem::GetActiveChallenges(const FString& PlayerID) const
{
	TArray<FUWSeasonChallengeProgress> Result;
	if (!bHasActiveSeason)
	{
		return Result;
	}

	const FUWPlayerSeasonProgress* Progress = FindProgress(PlayerID);
	const FDateTime Now = FDateTime::UtcNow();

	for (const FUWSeasonChallenge& Challenge : ActiveSeason.Challenges)
	{
		// Skip expired challenges
		if (Challenge.ExpirationOffset > 0.0f)
		{
			const FDateTime ExpiresAt = ActiveSeason.StartDate + FTimespan::FromHours(Challenge.ExpirationOffset);
			if (Now > ExpiresAt)
			{
				continue;
			}
		}

		// Skip premium-only challenges if the player doesn't have premium
		if (Challenge.bIsPremiumOnly && Progress && !Progress->bHasPremium)
		{
			continue;
		}

		// Build or find progress entry
		FUWSeasonChallengeProgress ChallengeProgress;
		ChallengeProgress.ChallengeID = Challenge.ChallengeID;

		if (Progress)
		{
			if (const FUWSeasonChallengeProgress* Existing = Progress->ChallengeProgress.Find(Challenge.ChallengeID))
			{
				ChallengeProgress = *Existing;
			}
		}

		Result.Add(ChallengeProgress);
	}

	return Result;
}

int32 UUWSeasonPassSubsystem::GetChallengeProgress(const FString& PlayerID, FName ChallengeID) const
{
	const FUWPlayerSeasonProgress* Progress = FindProgress(PlayerID);
	if (!Progress)
	{
		return 0;
	}

	if (const FUWSeasonChallengeProgress* CP = Progress->ChallengeProgress.Find(ChallengeID))
	{
		return CP->CurrentCount;
	}
	return 0;
}

void UUWSeasonPassSubsystem::UpdateChallengeProgress(const FString& PlayerID, FName ChallengeID, int32 ProgressDelta)
{
	if (ProgressDelta <= 0 || ChallengeID.IsNone() || !bHasActiveSeason)
	{
		return;
	}

	// Only allow progress during Active or Ending
	const EUWSeasonState State = ActiveSeason.GetState();
	if (State != EUWSeasonState::Active && State != EUWSeasonState::Ending)
	{
		return;
	}

	// Find the challenge definition
	const FUWSeasonChallenge* ChallengeDef = nullptr;
	for (const FUWSeasonChallenge& C : ActiveSeason.Challenges)
	{
		if (C.ChallengeID == ChallengeID)
		{
			ChallengeDef = &C;
			break;
		}
	}

	if (!ChallengeDef)
	{
		return;
	}

	// Check expiration
	if (ChallengeDef->ExpirationOffset > 0.0f)
	{
		const FDateTime ExpiresAt = ActiveSeason.StartDate + FTimespan::FromHours(ChallengeDef->ExpirationOffset);
		if (FDateTime::UtcNow() > ExpiresAt)
		{
			return;
		}
	}

	FUWPlayerSeasonProgress& Progress = GetOrCreateProgress(PlayerID);

	// Check premium-only
	if (ChallengeDef->bIsPremiumOnly && !Progress.bHasPremium)
	{
		return;
	}

	// Get or create challenge progress
	FUWSeasonChallengeProgress& CP = Progress.ChallengeProgress.FindOrAdd(ChallengeID);
	CP.ChallengeID = ChallengeID;

	if (CP.bCompleted)
	{
		return; // Already completed
	}

	CP.CurrentCount += ProgressDelta;

	// Check completion
	if (CP.CurrentCount >= ChallengeDef->RequiredCount)
	{
		CP.CurrentCount = ChallengeDef->RequiredCount;
		CP.bCompleted = true;

		UE_LOG(LogUWProgression, Log, TEXT("UWSeasonPassSubsystem: Player '%s' completed challenge '%s' (+%d XP)"),
			*PlayerID, *ChallengeID.ToString(), ChallengeDef->XPReward);

		OnChallengeCompleted.Broadcast(PlayerID, ChallengeID);

		// Grant challenge XP reward
		if (ChallengeDef->XPReward > 0)
		{
			AddSeasonXP(PlayerID, ChallengeDef->XPReward);
		}
	}

	SaveSeasonProgress();
}

// ============================================================================
// Passive XP
// ============================================================================

void UUWSeasonPassSubsystem::AccumulatePassiveXP(const FString& PlayerID, float DeltaTime)
{
	if (!bHasActiveSeason || PassiveXPRate <= 0.0f)
	{
		return;
	}

	const EUWSeasonState State = ActiveSeason.GetState();
	if (State != EUWSeasonState::Active && State != EUWSeasonState::Ending)
	{
		return;
	}

	FUWPlayerSeasonProgress& Progress = GetOrCreateProgress(PlayerID);

	// Accumulate fractional seconds
	Progress.PlaytimeAccumulator += DeltaTime;

	// Convert accumulated seconds to XP at the configured rate (XP per minute)
	const float MinutesAccumulated = Progress.PlaytimeAccumulator / 60.0f;
	const int32 XPToGrant = FMath::FloorToInt32(MinutesAccumulated * PassiveXPRate);

	if (XPToGrant > 0)
	{
		// Subtract the consumed time (keep remainder for next tick)
		const float MinutesConsumed = static_cast<float>(XPToGrant) / PassiveXPRate;
		Progress.PlaytimeAccumulator -= MinutesConsumed * 60.0f;

		AddSeasonXP(PlayerID, XPToGrant);
	}
}

// ============================================================================
// Internal Helpers
// ============================================================================

FUWPlayerSeasonProgress& UUWSeasonPassSubsystem::GetOrCreateProgress(const FString& PlayerID)
{
	FUWPlayerSeasonProgress* Found = PlayerProgress.Find(PlayerID);
	if (Found)
	{
		return *Found;
	}

	FUWPlayerSeasonProgress NewProgress;
	return PlayerProgress.Add(PlayerID, NewProgress);
}

const FUWPlayerSeasonProgress* UUWSeasonPassSubsystem::FindProgress(const FString& PlayerID) const
{
	return PlayerProgress.Find(PlayerID);
}

FString UUWSeasonPassSubsystem::MakeClaimKey(int32 Tier, EUWSeasonRewardTrack Track)
{
	return FString::Printf(TEXT("%d_%s"), Tier,
		Track == EUWSeasonRewardTrack::Free ? TEXT("Free") : TEXT("Premium"));
}

void UUWSeasonPassSubsystem::TickPassiveXP()
{
	if (!bHasActiveSeason)
	{
		return;
	}

	const FString LocalPID = GetLocalPlayerID();
	if (LocalPID.IsEmpty())
	{
		return;
	}

	AccumulatePassiveXP(LocalPID, 6.0f); // Timer fires every 6 seconds
}

void UUWSeasonPassSubsystem::CheckSeasonStatus()
{
	if (!bHasActiveSeason)
	{
		return;
	}

	const EUWSeasonState State = ActiveSeason.GetState();

	if ((State == EUWSeasonState::Completed || State == EUWSeasonState::Expired) && !bSeasonEndBroadcast)
	{
		bSeasonEndBroadcast = true;
		UE_LOG(LogUWProgression, Log, TEXT("UWSeasonPassSubsystem: Season '%s' has ended"), *ActiveSeason.SeasonID.ToString());
		OnSeasonEnded.Broadcast(ActiveSeason.SeasonID);
	}
}

FString UUWSeasonPassSubsystem::GetLocalPlayerID() const
{
	if (const UGameInstance* GI = GetGameInstance())
	{
		const TArray<ULocalPlayer*>& LocalPlayers = GI->GetLocalPlayers();
		if (LocalPlayers.Num() > 0 && LocalPlayers[0])
		{
			if (APlayerController* PC = LocalPlayers[0]->GetPlayerController(nullptr))
			{
				if (APlayerState* PS = PC->GetPlayerState<APlayerState>())
				{
					return PS->GetUniqueId().ToString();
				}
			}
			// Fallback: use local player index
			return FString::Printf(TEXT("LocalPlayer_%d"), LocalPlayers[0]->GetLocalPlayerIndex());
		}
	}
	return TEXT("LocalPlayer_0");
}

// ============================================================================
// Save / Load
// ============================================================================

void UUWSeasonPassSubsystem::LoadSeasonProgress()
{
	if (!UGameplayStatics::DoesSaveGameExist(SaveSlotName, 0))
	{
		return;
	}

	UUWSaveGame* SaveGame = Cast<UUWSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlotName, 0));
	if (!SaveGame)
	{
		return;
	}

	// Season pass data is stored in CustomDataJSON
	const FString& JsonStr = SaveGame->CustomDataJSON;
	if (JsonStr.IsEmpty())
	{
		return;
	}

	TSharedPtr<FJsonObject> RootObj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWSeasonPassSubsystem: Failed to parse save data"));
		return;
	}

	// Restore season definition fields
	if (RootObj->HasField(TEXT("SeasonID")))
	{
		ActiveSeason.SeasonID = FName(*RootObj->GetStringField(TEXT("SeasonID")));
		ActiveSeason.SeasonNumber = RootObj->GetIntegerField(TEXT("SeasonNumber"));
		ActiveSeason.MaxTier = RootObj->GetIntegerField(TEXT("MaxTier"));
		ActiveSeason.XPPerTier = RootObj->GetIntegerField(TEXT("XPPerTier"));

		FDateTime::ParseIso8601(*RootObj->GetStringField(TEXT("StartDate")), ActiveSeason.StartDate);
		FDateTime::ParseIso8601(*RootObj->GetStringField(TEXT("EndDate")), ActiveSeason.EndDate);

		bHasActiveSeason = true;
	}

	// Restore player progress
	const TArray<TSharedPtr<FJsonValue>>* PlayersArray = nullptr;
	if (RootObj->TryGetArrayField(TEXT("Players"), PlayersArray))
	{
		for (const TSharedPtr<FJsonValue>& PlayerVal : *PlayersArray)
		{
			const TSharedPtr<FJsonObject>& PlayerObj = PlayerVal->AsObject();
			if (!PlayerObj.IsValid())
			{
				continue;
			}

			const FString PID = PlayerObj->GetStringField(TEXT("PlayerID"));
			FUWPlayerSeasonProgress Progress;
			Progress.CurrentXP = PlayerObj->GetIntegerField(TEXT("CurrentXP"));
			Progress.CurrentTier = PlayerObj->GetIntegerField(TEXT("CurrentTier"));
			Progress.bHasPremium = PlayerObj->GetBoolField(TEXT("bHasPremium"));
			Progress.PlaytimeAccumulator = static_cast<float>(PlayerObj->GetNumberField(TEXT("PlaytimeAccumulator")));

			// Claimed rewards
			const TArray<TSharedPtr<FJsonValue>>* ClaimedArray = nullptr;
			if (PlayerObj->TryGetArrayField(TEXT("ClaimedRewards"), ClaimedArray))
			{
				for (const TSharedPtr<FJsonValue>& V : *ClaimedArray)
				{
					Progress.ClaimedRewards.Add(V->AsString());
				}
			}

			// Challenge progress
			const TArray<TSharedPtr<FJsonValue>>* ChallengesArray = nullptr;
			if (PlayerObj->TryGetArrayField(TEXT("ChallengeProgress"), ChallengesArray))
			{
				for (const TSharedPtr<FJsonValue>& V : *ChallengesArray)
				{
					const TSharedPtr<FJsonObject>& CObj = V->AsObject();
					if (!CObj.IsValid())
					{
						continue;
					}
					FUWSeasonChallengeProgress CP;
					CP.ChallengeID = FName(*CObj->GetStringField(TEXT("ChallengeID")));
					CP.CurrentCount = CObj->GetIntegerField(TEXT("CurrentCount"));
					CP.bCompleted = CObj->GetBoolField(TEXT("bCompleted"));
					Progress.ChallengeProgress.Add(CP.ChallengeID, CP);
				}
			}

			PlayerProgress.Add(PID, Progress);
		}
	}

	UE_LOG(LogUWProgression, Log, TEXT("UWSeasonPassSubsystem: Loaded progress for %d players (season: %s)"),
		PlayerProgress.Num(), bHasActiveSeason ? *ActiveSeason.SeasonID.ToString() : TEXT("none"));
}

void UUWSeasonPassSubsystem::SaveSeasonProgress()
{
	UUWSaveGame* SaveGame = Cast<UUWSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlotName, 0));
	if (!SaveGame)
	{
		SaveGame = Cast<UUWSaveGame>(UGameplayStatics::CreateSaveGameObject(UUWSaveGame::StaticClass()));
	}
	if (!SaveGame)
	{
		return;
	}

	// Build JSON manually for flexibility
	TSharedRef<FJsonObject> RootObj = MakeShared<FJsonObject>();

	if (bHasActiveSeason)
	{
		RootObj->SetStringField(TEXT("SeasonID"), ActiveSeason.SeasonID.ToString());
		RootObj->SetNumberField(TEXT("SeasonNumber"), ActiveSeason.SeasonNumber);
		RootObj->SetNumberField(TEXT("MaxTier"), ActiveSeason.MaxTier);
		RootObj->SetNumberField(TEXT("XPPerTier"), ActiveSeason.XPPerTier);
		RootObj->SetStringField(TEXT("StartDate"), ActiveSeason.StartDate.ToIso8601());
		RootObj->SetStringField(TEXT("EndDate"), ActiveSeason.EndDate.ToIso8601());
	}

	// Serialize player progress
	TArray<TSharedPtr<FJsonValue>> PlayersArray;
	for (const auto& Pair : PlayerProgress)
	{
		TSharedRef<FJsonObject> PlayerObj = MakeShared<FJsonObject>();
		PlayerObj->SetStringField(TEXT("PlayerID"), Pair.Key);
		PlayerObj->SetNumberField(TEXT("CurrentXP"), Pair.Value.CurrentXP);
		PlayerObj->SetNumberField(TEXT("CurrentTier"), Pair.Value.CurrentTier);
		PlayerObj->SetBoolField(TEXT("bHasPremium"), Pair.Value.bHasPremium);
		PlayerObj->SetNumberField(TEXT("PlaytimeAccumulator"), Pair.Value.PlaytimeAccumulator);

		// Claimed rewards
		TArray<TSharedPtr<FJsonValue>> ClaimedArray;
		for (const FString& Key : Pair.Value.ClaimedRewards)
		{
			ClaimedArray.Add(MakeShared<FJsonValueString>(Key));
		}
		PlayerObj->SetArrayField(TEXT("ClaimedRewards"), ClaimedArray);

		// Challenge progress
		TArray<TSharedPtr<FJsonValue>> ChallengesArray;
		for (const auto& CPair : Pair.Value.ChallengeProgress)
		{
			TSharedRef<FJsonObject> CObj = MakeShared<FJsonObject>();
			CObj->SetStringField(TEXT("ChallengeID"), CPair.Key.ToString());
			CObj->SetNumberField(TEXT("CurrentCount"), CPair.Value.CurrentCount);
			CObj->SetBoolField(TEXT("bCompleted"), CPair.Value.bCompleted);
			ChallengesArray.Add(MakeShared<FJsonValueObject>(CObj));
		}
		PlayerObj->SetArrayField(TEXT("ChallengeProgress"), ChallengesArray);

		PlayersArray.Add(MakeShared<FJsonValueObject>(PlayerObj));
	}
	RootObj->SetArrayField(TEXT("Players"), PlayersArray);

	// Serialize to string
	FString OutputJson;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputJson);
	FJsonSerializer::Serialize(RootObj, Writer);

	SaveGame->CustomDataJSON = OutputJson;

	UGameplayStatics::SaveGameToSlot(SaveGame, SaveSlotName, 0);
}
