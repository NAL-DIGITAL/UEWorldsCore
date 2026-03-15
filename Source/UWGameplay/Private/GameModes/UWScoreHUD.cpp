// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWScoreHUD.h"
#include "GameModes/UWPlayerState.h"
#include "GameModes/UWGameStateBase.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"

AUWScoreHUD::AUWScoreHUD()
{
	// Use default font
	static ConstructorHelpers::FObjectFinder<UFont> FontFinder(TEXT("/Engine/EngineFonts/Roboto"));
	if (FontFinder.Succeeded())
	{
		HUDFont = FontFinder.Object;
	}
}

void AUWScoreHUD::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas)
	{
		return;
	}

	DrawMatchInfo();
	DrawPlayerStats();

	AUWGameStateBase* GS = GetWorld()->GetGameState<AUWGameStateBase>();
	if (GS && GS->GetNumTeams() > 0)
	{
		DrawTeamScores();
	}

	if (bShowScoreboard)
	{
		DrawScoreboard();
	}
}

void AUWScoreHUD::DrawPlayerStats()
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}

	AUWPlayerState* PS = Cast<AUWPlayerState>(PC->PlayerState);
	if (!PS)
	{
		return;
	}

	// Draw in bottom-left corner
	float X = 20.0f;
	float Y = Canvas->SizeY - 100.0f;

	FLinearColor TextColor = FLinearColor::White;
	FLinearColor ShadowColor = FLinearColor::Black;

	// Score
	FString ScoreText = FString::Printf(TEXT("Score: %d"), PS->GetTotalScore());
	Canvas->DrawColor = ShadowColor.ToFColor(true);
	Canvas->DrawText(HUDFont, ScoreText, X + 2, Y + 2, 1.2f, 1.2f);
	Canvas->DrawColor = TextColor.ToFColor(true);
	Canvas->DrawText(HUDFont, ScoreText, X, Y, 1.2f, 1.2f);

	Y += 25.0f;

	// K/D/A
	FString KDAText = FString::Printf(TEXT("K/D/A: %d / %d / %d"),
		PS->GetKills(), PS->GetDeaths(), PS->GetAssists());
	Canvas->DrawColor = ShadowColor.ToFColor(true);
	Canvas->DrawText(HUDFont, KDAText, X + 2, Y + 2, 1.0f, 1.0f);
	Canvas->DrawColor = TextColor.ToFColor(true);
	Canvas->DrawText(HUDFont, KDAText, X, Y, 1.0f, 1.0f);

	Y += 20.0f;

	// Streak
	int32 Streak = PS->GetCurrentStreak();
	if (Streak > 1)
	{
		FString StreakText = FString::Printf(TEXT("Streak: %d"), Streak);
		Canvas->DrawColor = FLinearColor::Yellow.ToFColor(true);
		Canvas->DrawText(HUDFont, StreakText, X, Y, 1.0f, 1.0f);
	}
}

void AUWScoreHUD::DrawScoreboard()
{
	AUWGameStateBase* GS = GetWorld()->GetGameState<AUWGameStateBase>();
	if (!GS)
	{
		return;
	}

	// Center of screen
	float CenterX = Canvas->SizeX * 0.5f;
	float StartY = Canvas->SizeY * 0.2f;
	float EntryHeight = 25.0f;

	// Header
	FString Header = TEXT("SCOREBOARD");
	float HeaderWidth = 0.0f;
	float HeaderHeight = 0.0f;
	Canvas->TextSize(HUDFont, Header, HeaderWidth, HeaderHeight, 1.5f, 1.5f);

	Canvas->DrawColor = FLinearColor::White.ToFColor(true);
	Canvas->DrawText(HUDFont, Header, CenterX - HeaderWidth * 0.5f, StartY, 1.5f, 1.5f);

	StartY += 50.0f;

	// Column header
	FString ColumnHeader = TEXT("Name                  Score    K    D    A");
	Canvas->DrawText(HUDFont, ColumnHeader, CenterX - 200.0f, StartY, 0.9f, 0.9f);
	StartY += 30.0f;

	// Players sorted by score
	TArray<AUWPlayerState*> Players = GS->GetPlayersByScore();
	int32 Count = FMath::Min(Players.Num(), MaxScoreboardEntries);

	APlayerController* LocalPC = GetOwningPlayerController();

	for (int32 i = 0; i < Count; ++i)
	{
		AUWPlayerState* PS = Players[i];
		if (!PS)
		{
			continue;
		}

		// Highlight local player
		if (LocalPC && PS == LocalPC->PlayerState)
		{
			Canvas->DrawColor = FLinearColor::Yellow.ToFColor(true);
		}
		else
		{
			Canvas->DrawColor = FLinearColor::White.ToFColor(true);
		}

		FString PlayerName = PS->GetPlayerName().Left(20);
		FString Entry = FString::Printf(TEXT("%-20s  %5d  %3d  %3d  %3d"),
			*PlayerName, PS->GetTotalScore(), PS->GetKills(), PS->GetDeaths(), PS->GetAssists());

		Canvas->DrawText(HUDFont, Entry, CenterX - 200.0f, StartY + i * EntryHeight, 0.9f, 0.9f);
	}
}

void AUWScoreHUD::DrawMatchInfo()
{
	AUWGameStateBase* GS = GetWorld()->GetGameState<AUWGameStateBase>();
	if (!GS)
	{
		return;
	}

	// Top center
	float CenterX = Canvas->SizeX * 0.5f;
	float Y = 20.0f;

	// Match state
	FString StateText;
	switch (GS->GetMatchState())
	{
	case EUWMatchState::WaitingToStart:
		StateText = TEXT("Waiting for players...");
		break;
	case EUWMatchState::Warmup:
		StateText = TEXT("WARMUP");
		break;
	case EUWMatchState::InProgress:
		StateText = TEXT("");
		break;
	case EUWMatchState::PostMatch:
		StateText = TEXT("MATCH ENDED");
		break;
	default:
		break;
	}

	if (!StateText.IsEmpty())
	{
		float Width = 0.0f;
		float Height = 0.0f;
		Canvas->TextSize(HUDFont, StateText, Width, Height, 1.2f, 1.2f);

		Canvas->DrawColor = FLinearColor::White.ToFColor(true);
		Canvas->DrawText(HUDFont, StateText, CenterX - Width * 0.5f, Y, 1.2f, 1.2f);
		Y += 30.0f;
	}

	// Match time (if time limit)
	if (GS->MatchTimeLimit > 0 && GS->IsMatchInProgress())
	{
		float RemainingTime = GS->GetRemainingMatchTime();
		int32 Minutes = FMath::FloorToInt(RemainingTime / 60.0f);
		int32 Seconds = FMath::FloorToInt(FMath::Fmod(RemainingTime, 60.0f));

		FString TimeText = FString::Printf(TEXT("%02d:%02d"), Minutes, Seconds);
		float Width = 0.0f;
		float Height = 0.0f;
		Canvas->TextSize(HUDFont, TimeText, Width, Height, 1.5f, 1.5f);

		FLinearColor TimeColor = RemainingTime < 60.0f ? FLinearColor::Red : FLinearColor::White;
		Canvas->DrawColor = TimeColor.ToFColor(true);
		Canvas->DrawText(HUDFont, TimeText, CenterX - Width * 0.5f, Y, 1.5f, 1.5f);
	}
}

void AUWScoreHUD::DrawTeamScores()
{
	AUWGameStateBase* GS = GetWorld()->GetGameState<AUWGameStateBase>();
	if (!GS)
	{
		return;
	}

	// Top center, below match info
	float CenterX = Canvas->SizeX * 0.5f;
	float Y = 80.0f;

	// Team 1 vs Team 2
	int32 Team1Score = GS->GetTeamScore(UWTeam::Team1);
	int32 Team2Score = GS->GetTeamScore(UWTeam::Team2);

	FString TeamScoreText = FString::Printf(TEXT("%d  -  %d"), Team1Score, Team2Score);
	float Width = 0.0f;
	float Height = 0.0f;
	Canvas->TextSize(HUDFont, TeamScoreText, Width, Height, 2.0f, 2.0f);

	// Team 1 color (blue)
	Canvas->DrawColor = FLinearColor::Blue.ToFColor(true);
	Canvas->DrawText(HUDFont, FString::Printf(TEXT("%d"), Team1Score), CenterX - 80.0f, Y, 2.0f, 2.0f);

	// Separator
	Canvas->DrawColor = FLinearColor::White.ToFColor(true);
	Canvas->DrawText(HUDFont, TEXT("-"), CenterX - 10.0f, Y, 2.0f, 2.0f);

	// Team 2 color (red)
	Canvas->DrawColor = FLinearColor::Red.ToFColor(true);
	Canvas->DrawText(HUDFont, FString::Printf(TEXT("%d"), Team2Score), CenterX + 40.0f, Y, 2.0f, 2.0f);
}
