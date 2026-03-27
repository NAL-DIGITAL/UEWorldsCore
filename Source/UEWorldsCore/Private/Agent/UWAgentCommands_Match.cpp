// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTypes.h"

#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "EngineUtils.h"
#include "Components/ActorComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/UnrealType.h"

// ============================================================================
// Local helpers
// ============================================================================

static FUWAgentParamSchema MakeMatchParam(const FString& Name, const FString& Type,
	const FString& Desc, bool bRequired = true, const FString& Default = TEXT(""))
{
	FUWAgentParamSchema P;
	P.Name = Name;
	P.Type = Type;
	P.Description = Desc;
	P.bRequired = bRequired;
	P.DefaultValue = Default;
	return P;
}

extern ENGINE_API float GAverageFPS;

// ============================================================================
// UUWAgentControlSubsystem::RegisterMatchCommands
// ============================================================================

void UUWAgentControlSubsystem::RegisterMatchCommands()
{
	// =============================================
	// match.start — start the match
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("match.start");
		Schema.Category = TEXT("match");
		Schema.Description = TEXT("Start the match (calls GameMode->StartMatch)");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			AGameModeBase* GM = World->GetAuthGameMode();
			if (!GM)
			{
				return FUWAgentResult::Fail(TEXT("No GameMode available (client or no authority)"));
			}

			// Try UWGameModeBase::StartMatch() via UFunction
			UFunction* StartFunc = GM->FindFunction(FName("StartMatch"));
			if (StartFunc)
			{
				GM->ProcessEvent(StartFunc, nullptr);
				return FUWAgentResult::Ok(TEXT("Match started"));
			}

			// Fallback: if it's an AGameMode (not AGameModeBase), it has a built-in StartMatch
			// AGameMode is a subclass of AGameModeBase with match state
			UFunction* BuiltInStart = GM->GetClass()->FindFunctionByName(FName("StartMatch"));
			if (BuiltInStart)
			{
				GM->ProcessEvent(BuiltInStart, nullptr);
				return FUWAgentResult::Ok(TEXT("Match started (built-in)"));
			}

			return FUWAgentResult::Fail(TEXT("GameMode does not support StartMatch"));
		});
	}

	// =============================================
	// match.end — end the match
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("match.end");
		Schema.Category = TEXT("match");
		Schema.Description = TEXT("End the current match");
		Schema.Params.Add(MakeMatchParam(TEXT("reason"), TEXT("string"), TEXT("Reason for ending the match"), false));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			AGameModeBase* GM = World->GetAuthGameMode();
			if (!GM)
			{
				return FUWAgentResult::Fail(TEXT("No GameMode available"));
			}

			// Try UWGameModeBase::EndMatch() via UFunction
			UFunction* EndFunc = GM->FindFunction(FName("EndMatch"));
			if (EndFunc)
			{
				GM->ProcessEvent(EndFunc, nullptr);
				FString Reason = Params.Get(TEXT("reason"), TEXT("Agent requested"));
				return FUWAgentResult::Ok(FString::Printf(TEXT("Match ended: %s"), *Reason));
			}

			return FUWAgentResult::Fail(TEXT("GameMode does not support EndMatch"));
		});
	}

	// =============================================
	// match.restart — restart the current match
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("match.restart");
		Schema.Category = TEXT("match");
		Schema.Description = TEXT("Restart the current match");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			AGameModeBase* GM = World->GetAuthGameMode();
			if (!GM)
			{
				return FUWAgentResult::Fail(TEXT("No GameMode available"));
			}

			// Try UWGameModeBase::RestartMatch() via UFunction
			UFunction* RestartFunc = GM->FindFunction(FName("RestartMatch"));
			if (RestartFunc)
			{
				GM->ProcessEvent(RestartFunc, nullptr);
				return FUWAgentResult::Ok(TEXT("Match restarted"));
			}

			// Fallback: use ServerTravel to restart current map
			World->ServerTravel(TEXT("?Restart"), false);
			return FUWAgentResult::Ok(TEXT("Game restarted via ServerTravel"));
		});
	}

	// =============================================
	// match.pause — pause/unpause
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("match.pause");
		Schema.Category = TEXT("match");
		Schema.Description = TEXT("Pause or unpause the game");
		Schema.Params.Add(MakeMatchParam(TEXT("paused"), TEXT("bool"), TEXT("true to pause, false to unpause"), true));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			APlayerController* PC = World->GetFirstPlayerController();
			if (!PC)
			{
				return FUWAgentResult::Fail(TEXT("No player controller"));
			}

			bool bPause = Params.GetBool(TEXT("paused"), true);

			if (bPause)
			{
				bool bSet = PC->SetPause(true);
				return bSet ? FUWAgentResult::Ok(TEXT("Game paused"))
				            : FUWAgentResult::Fail(TEXT("Failed to pause — may be disallowed by GameMode"));
			}
			else
			{
				PC->SetPause(false);
				return FUWAgentResult::Ok(TEXT("Game unpaused"));
			}
		});
	}

	// =============================================
	// match.set_score — set player or team score
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("match.set_score");
		Schema.Category = TEXT("match");
		Schema.Description = TEXT("Set score for a player or team");
		Schema.Params.Add(MakeMatchParam(TEXT("player_id"), TEXT("string"), TEXT("Player name to set score for"), false));
		Schema.Params.Add(MakeMatchParam(TEXT("team_id"), TEXT("int"), TEXT("Team ID to set score for"), false));
		Schema.Params.Add(MakeMatchParam(TEXT("score"), TEXT("int"), TEXT("Score value to set")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			int32 Score = Params.GetInt(TEXT("score"), 0);

			// Team score path
			if (Params.Has(TEXT("team_id")))
			{
				int32 TeamId = Params.GetInt(TEXT("team_id"));

				AGameStateBase* GS = World->GetGameState();
				if (!GS)
				{
					return FUWAgentResult::Fail(TEXT("No GameState available"));
				}

				// Try UWGameStateBase::AddTeamScore(TeamId, Amount)
				UFunction* AddTeamScoreFunc = GS->FindFunction(FName("AddTeamScore"));
				if (AddTeamScoreFunc)
				{
					// First get current score, then add delta to reach desired score
					UFunction* GetTeamScoreFunc = GS->FindFunction(FName("GetTeamScore"));
					int32 CurrentScore = 0;
					if (GetTeamScoreFunc)
					{
						struct { int32 TeamId; int32 ReturnValue; } GetParms;
						GetParms.TeamId = TeamId;
						GetParms.ReturnValue = 0;
						GS->ProcessEvent(GetTeamScoreFunc, &GetParms);
						CurrentScore = GetParms.ReturnValue;
					}

					int32 Delta = Score - CurrentScore;
					struct { int32 TeamId; int32 Amount; } AddParms;
					AddParms.TeamId = TeamId;
					AddParms.Amount = Delta;
					GS->ProcessEvent(AddTeamScoreFunc, &AddParms);

					return FUWAgentResult::Ok(FString::Printf(TEXT("Team %d score set to %d (delta %d)"), TeamId, Score, Delta));
				}

				return FUWAgentResult::Fail(TEXT("GameState does not support AddTeamScore"));
			}

			// Player score path
			if (Params.Has(TEXT("player_id")))
			{
				FString PlayerName = Params.Get(TEXT("player_id"));

				// Find player state by name
				AGameStateBase* GS = World->GetGameState();
				if (!GS)
				{
					return FUWAgentResult::Fail(TEXT("No GameState available"));
				}

				for (APlayerState* PS : GS->PlayerArray)
				{
					if (PS && PS->GetPlayerName() == PlayerName)
					{
						// Try UWPlayerState::AddScore(int32 Amount)
						UFunction* AddScoreFunc = PS->FindFunction(FName("AddScore"));
						if (AddScoreFunc)
						{
							int32 CurrentScore = static_cast<int32>(PS->GetScore());
							int32 Delta = Score - CurrentScore;
							struct { int32 Amount; } AddParms;
							AddParms.Amount = Delta;
							PS->ProcessEvent(AddScoreFunc, &AddParms);
							return FUWAgentResult::Ok(FString::Printf(TEXT("Player '%s' score set to %d"), *PlayerName, Score));
						}

						// Fallback: base UE SetScore
						PS->SetScore(static_cast<float>(Score));
						return FUWAgentResult::Ok(FString::Printf(TEXT("Player '%s' score set to %d (base UE)"), *PlayerName, Score));
					}
				}

				return FUWAgentResult::Fail(FString::Printf(TEXT("Player '%s' not found"), *PlayerName));
			}

			return FUWAgentResult::Fail(TEXT("Specify either player_id or team_id"));
		});
	}

	// =============================================
	// match.set_timer — set remaining match time
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("match.set_timer");
		Schema.Category = TEXT("match");
		Schema.Description = TEXT("Set the remaining match time in seconds");
		Schema.Params.Add(MakeMatchParam(TEXT("seconds"), TEXT("float"), TEXT("Remaining match time in seconds")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			float Seconds = Params.GetFloat(TEXT("seconds"), 300.f);

			AGameStateBase* GS = World->GetGameState();
			if (!GS)
			{
				return FUWAgentResult::Fail(TEXT("No GameState available"));
			}

			// Set MatchTimeLimit on UWGameStateBase
			FProperty* TimeLimitProp = GS->GetClass()->FindPropertyByName(FName("MatchTimeLimit"));
			if (TimeLimitProp)
			{
				// Calculate new time limit based on elapsed + desired remaining
				UFunction* ElapsedFunc = GS->FindFunction(FName("GetElapsedMatchTime"));
				float Elapsed = 0.f;
				if (ElapsedFunc)
				{
					struct { float ReturnValue; } ElapsedParms;
					ElapsedParms.ReturnValue = 0.f;
					GS->ProcessEvent(ElapsedFunc, &ElapsedParms);
					Elapsed = ElapsedParms.ReturnValue;
				}
				else
				{
					Elapsed = World->GetTimeSeconds();
				}

				float NewTimeLimit = Elapsed + Seconds;
				float* TimeLimitPtr = TimeLimitProp->ContainerPtrToValuePtr<float>(GS);
				if (TimeLimitPtr)
				{
					*TimeLimitPtr = NewTimeLimit;
					return FUWAgentResult::Ok(FString::Printf(TEXT("Match timer set: %.0f seconds remaining (total limit: %.0f)"), Seconds, NewTimeLimit));
				}
			}

			return FUWAgentResult::Fail(TEXT("GameState does not have a MatchTimeLimit property"));
		});
	}

	// =============================================
	// match.get_state — full match state as JSON
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("match.get_state");
		Schema.Category = TEXT("match");
		Schema.Description = TEXT("Get full match state: map, players, scores, teams, match state, time");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			AGameStateBase* GS = World->GetGameState();
			AGameModeBase* GM = World->GetAuthGameMode();

			FString MapName = World->GetMapName();
			int32 PlayerCount = World->GetNumPlayerControllers();
			float FPS = GAverageFPS;
			float TimeSeconds = World->GetTimeSeconds();

			// Match state from UWGameStateBase
			FString MatchState = TEXT("Unknown");
			float ElapsedTime = TimeSeconds;
			float RemainingTime = -1.f;
			bool bIsTeamGame = false;
			int32 NumTeams = 0;

			if (GS)
			{
				// GetMatchState() -> EUWMatchState (uint8)
				UFunction* GetMatchStateFunc = GS->FindFunction(FName("GetMatchState"));
				if (GetMatchStateFunc)
				{
					struct { uint8 ReturnValue; } MSParms;
					MSParms.ReturnValue = 255;
					GS->ProcessEvent(GetMatchStateFunc, &MSParms);

					static const TCHAR* MatchStateNames[] = {
						TEXT("WaitingToStart"), TEXT("Warmup"), TEXT("InProgress"),
						TEXT("PostMatch"), TEXT("Transitioning")
					};
					if (MSParms.ReturnValue < 5)
					{
						MatchState = MatchStateNames[MSParms.ReturnValue];
					}
				}

				// GetElapsedMatchTime() -> float
				UFunction* ElapsedFunc = GS->FindFunction(FName("GetElapsedMatchTime"));
				if (ElapsedFunc)
				{
					struct { float ReturnValue; } ETParms;
					ETParms.ReturnValue = 0.f;
					GS->ProcessEvent(ElapsedFunc, &ETParms);
					ElapsedTime = ETParms.ReturnValue;
				}

				// GetRemainingMatchTime() -> float
				UFunction* RemainingFunc = GS->FindFunction(FName("GetRemainingMatchTime"));
				if (RemainingFunc)
				{
					struct { float ReturnValue; } RTParms;
					RTParms.ReturnValue = -1.f;
					GS->ProcessEvent(RemainingFunc, &RTParms);
					RemainingTime = RTParms.ReturnValue;
				}

				// IsTeamGame() -> bool
				UFunction* TeamGameFunc = GS->FindFunction(FName("IsTeamGame"));
				if (TeamGameFunc)
				{
					struct { bool ReturnValue; } TGParms;
					TGParms.ReturnValue = false;
					GS->ProcessEvent(TeamGameFunc, &TGParms);
					bIsTeamGame = TGParms.ReturnValue;
				}

				// GetNumTeams() -> int32
				UFunction* NumTeamsFunc = GS->FindFunction(FName("GetNumTeams"));
				if (NumTeamsFunc)
				{
					struct { int32 ReturnValue; } NTParms;
					NTParms.ReturnValue = 0;
					GS->ProcessEvent(NumTeamsFunc, &NTParms);
					NumTeams = NTParms.ReturnValue;
				}
			}

			// Game mode info
			FString GameModeClass = GM ? GM->GetClass()->GetName() : TEXT("None");

			// Build players JSON array
			FString PlayersJson = TEXT("[");
			bool bFirst = true;
			if (GS)
			{
				for (APlayerState* PS : GS->PlayerArray)
				{
					if (!PS) continue;
					if (!bFirst) PlayersJson += TEXT(",");
					bFirst = false;

					int32 TeamId = 0;
					UFunction* GetTeamFunc = PS->FindFunction(FName("GetTeamId"));
					if (GetTeamFunc)
					{
						struct { int32 ReturnValue; } TeamParms;
						TeamParms.ReturnValue = 0;
						PS->ProcessEvent(GetTeamFunc, &TeamParms);
						TeamId = TeamParms.ReturnValue;
					}

					int32 Kills = 0;
					UFunction* GetKillsFunc = PS->FindFunction(FName("GetKills"));
					if (GetKillsFunc)
					{
						struct { int32 ReturnValue; } KillParms;
						KillParms.ReturnValue = 0;
						PS->ProcessEvent(GetKillsFunc, &KillParms);
						Kills = KillParms.ReturnValue;
					}

					int32 Deaths = 0;
					UFunction* GetDeathsFunc = PS->FindFunction(FName("GetDeaths"));
					if (GetDeathsFunc)
					{
						struct { int32 ReturnValue; } DeathParms;
						DeathParms.ReturnValue = 0;
						PS->ProcessEvent(GetDeathsFunc, &DeathParms);
						Deaths = DeathParms.ReturnValue;
					}

					PlayersJson += FString::Printf(
						TEXT("{\"name\":\"%s\",\"score\":%.0f,\"team\":%d,\"kills\":%d,\"deaths\":%d}"),
						*PS->GetPlayerName().ReplaceCharWithEscapedChar(),
						PS->GetScore(),
						TeamId, Kills, Deaths
					);
				}
			}
			PlayersJson += TEXT("]");

			// Build team scores JSON array
			FString TeamsJson = TEXT("[");
			if (bIsTeamGame && GS)
			{
				bool bFirstTeam = true;
				for (int32 i = 1; i <= NumTeams; ++i)
				{
					if (!bFirstTeam) TeamsJson += TEXT(",");
					bFirstTeam = false;

					int32 TeamScore = 0;
					UFunction* GetTeamScoreFunc = GS->FindFunction(FName("GetTeamScore"));
					if (GetTeamScoreFunc)
					{
						struct { int32 TeamId; int32 ReturnValue; } TSParms;
						TSParms.TeamId = i;
						TSParms.ReturnValue = 0;
						GS->ProcessEvent(GetTeamScoreFunc, &TSParms);
						TeamScore = TSParms.ReturnValue;
					}

					TeamsJson += FString::Printf(TEXT("{\"teamId\":%d,\"score\":%d}"), i, TeamScore);
				}
			}
			TeamsJson += TEXT("]");

			FString Json = FString::Printf(
				TEXT("{\"mapName\":\"%s\",\"gameMode\":\"%s\",")
				TEXT("\"playerCount\":%d,\"fps\":%.1f,")
				TEXT("\"matchState\":\"%s\",")
				TEXT("\"elapsedTime\":%.1f,\"remainingTime\":%.1f,")
				TEXT("\"isTeamGame\":%s,\"numTeams\":%d,")
				TEXT("\"players\":%s,\"teams\":%s}"),
				*MapName.ReplaceCharWithEscapedChar(), *GameModeClass.ReplaceCharWithEscapedChar(),
				PlayerCount, FPS,
				*MatchState,
				ElapsedTime, RemainingTime,
				bIsTeamGame ? TEXT("true") : TEXT("false"), NumTeams,
				*PlayersJson, *TeamsJson
			);

			return FUWAgentResult::Ok(TEXT("Match state retrieved"), Json);
		});
	}

	// =============================================
	// match.set_mode — change game mode (requires travel)
	// =============================================
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("match.set_mode");
		Schema.Category = TEXT("match");
		Schema.Description = TEXT("Change game mode. Requires server travel to take effect.");
		Schema.Params.Add(MakeMatchParam(TEXT("mode_class"), TEXT("string"), TEXT("Full class path of the game mode (e.g. /Script/UWGameplay.UWDeathmatchGameMode)")));

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString ModeClass = Params.Get(TEXT("mode_class"));
			if (ModeClass.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("mode_class parameter is required"));
			}

			// Validate that the class exists
			UClass* NewModeClass = StaticLoadClass(AGameModeBase::StaticClass(), nullptr, *ModeClass);
			if (!NewModeClass)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Game mode class not found: %s"), *ModeClass));
			}

			// Build travel URL with ?game= option
			FString MapName = World->GetMapName();
			// Remove PIE prefix if present
			MapName.RemoveFromStart(World->StreamingLevelsPrefix);

			FString TravelURL = FString::Printf(TEXT("%s?game=%s"), *MapName, *ModeClass);

			World->ServerTravel(TravelURL);

			return FUWAgentResult::Ok(FString::Printf(TEXT("Server traveling to %s with mode %s"), *MapName, *ModeClass));
		});
	}
}
