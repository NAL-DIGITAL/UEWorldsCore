// Copyright NALWorlds Team. All Rights Reserved.

#include "Spawn/UWPlayerStart.h"
#include "GameModes/UWPlayerState.h"
#include "GameFramework/Controller.h"
#include "Components/BillboardComponent.h"
#include "EngineUtils.h"

AUWPlayerStart::AUWPlayerStart(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITORONLY_DATA
	// Could add team-colored icon here
#endif
}

bool AUWPlayerStart::IsAvailable(AController* Player) const
{
	if (!Player)
	{
		return true;
	}

	// Check team restriction
	if (TeamId != EUWTeamId::None)
	{
		if (AUWPlayerState* PS = Cast<AUWPlayerState>(Player->PlayerState))
		{
			if (PS->GetTeamId() != TeamId)
			{
				return false;
			}
		}
	}

	return true;
}

float AUWPlayerStart::GetSpawnScore(AController* Player) const
{
	if (!IsAvailable(Player))
	{
		return -1.0f;
	}

	float Score = static_cast<float>(Priority);

	// Check distance to enemies
	UWorld* World = GetWorld();
	if (!World)
	{
		return Score;
	}

	EUWTeamId PlayerTeam = EUWTeamId::None;
	if (Player)
	{
		if (AUWPlayerState* PS = Cast<AUWPlayerState>(Player->PlayerState))
		{
			PlayerTeam = PS->GetTeamId();
		}
	}

	float NearestEnemyDist = MAX_FLT;

	for (TActorIterator<APawn> It(World); It; ++It)
	{
		APawn* OtherPawn = *It;
		if (!OtherPawn || OtherPawn->GetController() == Player)
		{
			continue;
		}

		// Check if enemy
		bool bIsEnemy = true;
		if (PlayerTeam != EUWTeamId::None)
		{
			if (AUWPlayerState* OtherPS = Cast<AUWPlayerState>(OtherPawn->GetPlayerState()))
			{
				bIsEnemy = OtherPS->GetTeamId() != PlayerTeam;
			}
		}

		if (bIsEnemy)
		{
			float Dist = FVector::Dist(GetActorLocation(), OtherPawn->GetActorLocation());
			NearestEnemyDist = FMath::Min(NearestEnemyDist, Dist);
		}
	}

	// Penalize spawns too close to enemies
	if (NearestEnemyDist < MinEnemyDistance)
	{
		Score -= (MinEnemyDistance - NearestEnemyDist) / MinEnemyDistance * 100.0f;
	}
	else
	{
		// Bonus for safe distance
		Score += FMath::Min(NearestEnemyDist / MinEnemyDistance * 10.0f, 50.0f);
	}

	return Score;
}

#if WITH_EDITOR
void AUWPlayerStart::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	// Could update visualization based on team here
}
#endif
