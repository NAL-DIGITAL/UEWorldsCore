// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWGoalVolume.h"
#include "Objects/UWBall.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWGoalVolume::AUWGoalVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	// Goal trigger volume
	GoalTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("GoalTrigger"));
	RootComponent = GoalTrigger;
	GoalTrigger->SetBoxExtent(FVector(100.0f, 200.0f, 200.0f));
	GoalTrigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	GoalTrigger->SetGenerateOverlapEvents(true);

	// Optional visual mesh
	GoalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GoalMesh"));
	GoalMesh->SetupAttachment(GoalTrigger);
	GoalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AUWGoalVolume::BeginPlay()
{
	Super::BeginPlay();

	GoalTrigger->OnComponentBeginOverlap.AddDynamic(this, &AUWGoalVolume::OnGoalOverlap);
}

void AUWGoalVolume::OnGoalOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (bOnCooldown)
	{
		return;
	}

	// Only process on server
	if (!HasAuthority())
	{
		return;
	}

	AUWBall* Ball = Cast<AUWBall>(OtherActor);
	if (!Ball)
	{
		return;
	}

	ScoreGoal(Ball);
}

void AUWGoalVolume::ScoreGoal(AUWBall* Ball)
{
	if (!Ball)
	{
		return;
	}

	bOnCooldown = true;

	// The scoring team is the OPPOSITE of the defending team.
	// TeamIndex = defending team. If TeamIndex is 1, team 2 scores (and vice versa).
	// For a simple 2-team setup: scoring team = (TeamIndex == 1) ? 2 : 1
	// General case: we just report the defending team index and let the game mode figure out scoring.
	// However, for clarity, we compute the scoring team as the "other" team.
	const int32 ScoringTeam = (TeamIndex == 1) ? 2 : 1;

	// Get the last pawn that touched the ball as the scorer
	APawn* Scorer = Ball->GetLastTouchedBy();

	UE_LOG(LogUWObjects, Log, TEXT("GoalVolume %s: Goal scored! Team %d scores %d points. Scorer: %s"),
		*GetName(), ScoringTeam, PointsPerGoal,
		Scorer ? *Scorer->GetName() : TEXT("Unknown"));

	// Notify the ball
	Ball->OnBallScored.Broadcast(ScoringTeam);

	// Reset ball to designated location
	Ball->ResetToLocation(BallResetLocation);

	// Fire goal scored delegate
	OnGoalScored.Broadcast(ScoringTeam, Scorer, PointsPerGoal);

	// Start cooldown timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			CooldownTimerHandle,
			this,
			&AUWGoalVolume::ResetCooldown,
			GoalCooldown,
			false
		);
	}
}

void AUWGoalVolume::ResetCooldown()
{
	bOnCooldown = false;
	UE_LOG(LogUWObjects, Verbose, TEXT("GoalVolume %s: Cooldown reset, ready for next goal"), *GetName());
}
