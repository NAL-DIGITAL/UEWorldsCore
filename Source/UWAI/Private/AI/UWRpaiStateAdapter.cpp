// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWRpaiStateAdapter.h"
#include "AI/UWAIPerceptionComponent.h"
#include "AI/UWAIMemoryComponent.h"
#include "AI/UWAITypes.h"
#include "Core/RpaiState.h"
#include "UWAI.h"

UUWRpaiStateAdapter::UUWRpaiStateAdapter()
{
	PrimaryComponentTick.bCanEverTick = false; // State is pulled on demand, not pushed
}

void UUWRpaiStateAdapter::BeginPlay()
{
	Super::BeginPlay();

	// Record spawn location as home
	if (HomeLocation.IsZero())
	{
		HomeLocation = GetOwner()->GetActorLocation();
	}
}

void UUWRpaiStateAdapter::SyncToRpaiState(URpaiState* State) const
{
	if (!State || !GetOwner())
	{
		return;
	}

	const AActor* Owner = GetOwner();
	const FVector OwnerLocation = Owner->GetActorLocation();

	// --- Perception ---
	UUWAIPerceptionComponent* Perception = Owner->FindComponentByClass<UUWAIPerceptionComponent>();
	const TArray<FUWAIPerceivedActor> Perceived = Perception ? Perception->GetPerceivedActors() : TArray<FUWAIPerceivedActor>();
	const bool bHasTarget = Perceived.Num() > 0;

	State->SetBool(UWAIStateKeys::HasTarget, bHasTarget);
	State->SetInt(UWAIStateKeys::PerceivedEnemyCount, Perceived.Num());

	if (bHasTarget)
	{
		// Pick nearest as primary target
		AActor* NearestTarget = Perception->GetNearestPerceivedActor(FGameplayTag());
		if (NearestTarget)
		{
			const float Dist = FVector::Dist(OwnerLocation, NearestTarget->GetActorLocation());
			State->SetFloat(UWAIStateKeys::TargetDistance, Dist);
			State->SetObject(UWAIStateKeys::TargetActor, NearestTarget);
			State->SetVector(UWAIStateKeys::TargetLocation, NearestTarget->GetActorLocation());
		}
	}
	else
	{
		State->SetFloat(UWAIStateKeys::TargetDistance, 0.0f);
	}

	// --- Health ---
	const float HealthPct = GetOwnerHealthPercent();
	State->SetFloat(UWAIStateKeys::HealthPercent, HealthPct);
	State->SetBool(UWAIStateKeys::IsInCombat, bHasTarget && HealthPct < 1.0f);

	// --- Navigation & Home ---
	const float HomeDist = FVector::Dist(OwnerLocation, HomeLocation);
	State->SetBool(UWAIStateKeys::IsAtHome, HomeDist <= HomeRadius);
	State->SetFloat(UWAIStateKeys::HomeDistance, HomeDist);
	State->SetVector(UWAIStateKeys::HomeLocation, HomeLocation);

	// --- Patrol ---
	State->SetBool(UWAIStateKeys::HasPatrolPath, PatrolPoints.Num() > 0);
	State->SetInt(UWAIStateKeys::PatrolIndex, CurrentPatrolIndex);

	// --- Alert Level ---
	State->SetInt(UWAIStateKeys::AlertLevel, CalculateAlertLevel());

	// --- Threat Level ---
	// Simple threat: number of enemies * inverse health
	const float ThreatLevel = bHasTarget ? Perceived.Num() * (1.0f - HealthPct + 0.5f) : 0.0f;
	State->SetFloat(UWAIStateKeys::ThreatLevel, FMath::Clamp(ThreatLevel, 0.0f, 10.0f));

	// --- Investigation ---
	UUWAIMemoryComponent* Memory = Owner->FindComponentByClass<UUWAIMemoryComponent>();
	if (Memory)
	{
		FGameplayTag InvestigateTag = FGameplayTag::RequestGameplayTag(TEXT("UW.AI.Memory.InvestigatePoint"), false);
		if (InvestigateTag.IsValid())
		{
			TArray<FUWAIMemoryEntry> InvestigateMemories = Memory->RecallByTag(InvestigateTag);
			const bool bHasInvestigatePoint = InvestigateMemories.Num() > 0;
			State->SetBool(UWAIStateKeys::HasInvestigatePoint, bHasInvestigatePoint);
			if (bHasInvestigatePoint)
			{
				State->SetVector(UWAIStateKeys::InvestigateLocation, InvestigateMemories[0].Location);
			}
		}
	}
}

FVector UUWRpaiStateAdapter::GetNextPatrolPoint()
{
	if (PatrolPoints.Num() == 0)
	{
		return HomeLocation;
	}

	const FVector Point = PatrolPoints[CurrentPatrolIndex];
	CurrentPatrolIndex = (CurrentPatrolIndex + 1) % PatrolPoints.Num();
	return Point;
}

float UUWRpaiStateAdapter::GetOwnerHealthPercent() const
{
	// Health percent is set externally via SetHealthPercent().
	// This avoids coupling UWAI to a specific GAS attribute set class.
	// UWCharacter or game mode code should update this when health changes.
	return CachedHealthPercent;
}

int32 UUWRpaiStateAdapter::CalculateAlertLevel() const
{
	UUWAIPerceptionComponent* Perception = GetOwner()->FindComponentByClass<UUWAIPerceptionComponent>();
	if (!Perception)
	{
		return 0; // Calm
	}

	const TArray<FUWAIPerceivedActor> Perceived = Perception->GetPerceivedActors();
	if (Perceived.Num() == 0)
	{
		// Check memory for recent stimuli
		UUWAIMemoryComponent* Memory = GetOwner()->FindComponentByClass<UUWAIMemoryComponent>();
		if (Memory && Memory->GetActiveMemoryCount() > 0)
		{
			return 1; // Suspicious — have memories but no current perception
		}
		return 0; // Calm
	}

	// Check if any perceived actor is close (combat range)
	const FVector OwnerLoc = GetOwner()->GetActorLocation();
	for (const FUWAIPerceivedActor& Entry : Perceived)
	{
		if (AActor* Actor = Entry.Actor.Get())
		{
			if (FVector::Dist(OwnerLoc, Actor->GetActorLocation()) < 500.0f)
			{
				return 3; // Combat
			}
		}
	}

	return 2; // Alert — see enemies but not in melee range
}
