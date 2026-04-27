// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWBrainSubsystem.h"
#include "AI/UWNPCCharacter.h"
#include "AI/UWStrategicComponent.h"
#include "AI/UWEmotionComponent.h"
#include "AI/UWEpisodicMemoryComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UWAI.h"

void UUWBrainSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Start periodic tier update
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(TierUpdateTimer, FTimerDelegate::CreateUObject(
			this, &UUWBrainSubsystem::UpdateTierAssignments), TierUpdateInterval, true);
	}

	UE_LOG(LogUWAI, Log, TEXT("UWBrainSubsystem: Initialized (tier update every %.1fs)"), TierUpdateInterval);
}

void UUWBrainSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TierUpdateTimer);
	}

	RegisteredNPCs.Empty();
	NPCTiers.Empty();

	Super::Deinitialize();
}

void UUWBrainSubsystem::RegisterNPC(AUWNPCCharacter* NPC)
{
	if (!NPC)
	{
		return;
	}

	RegisteredNPCs.AddUnique(TWeakObjectPtr<AUWNPCCharacter>(NPC));
	NPCTiers.Add(TWeakObjectPtr<AUWNPCCharacter>(NPC), 0);

	UE_LOG(LogUWAI, Log, TEXT("UWBrainSubsystem: Registered NPC %s"), *NPC->GetName());
}

void UUWBrainSubsystem::UnregisterNPC(AUWNPCCharacter* NPC)
{
	if (!NPC)
	{
		return;
	}

	const TWeakObjectPtr<AUWNPCCharacter> WeakNPC(NPC);
	RegisteredNPCs.Remove(WeakNPC);
	NPCTiers.Remove(WeakNPC);
}

TArray<AUWNPCCharacter*> UUWBrainSubsystem::GetNPCsInRange(FVector Location, float Range) const
{
	TArray<AUWNPCCharacter*> Result;
	const float RangeSquared = Range * Range;

	for (const auto& WeakNPC : RegisteredNPCs)
	{
		if (AUWNPCCharacter* NPC = WeakNPC.Get())
		{
			if (FVector::DistSquared(NPC->GetActorLocation(), Location) <= RangeSquared)
			{
				Result.Add(NPC);
			}
		}
	}
	return Result;
}

int32 UUWBrainSubsystem::GetNPCTier(AUWNPCCharacter* NPC) const
{
	if (!NPC)
	{
		return 0;
	}

	const TWeakObjectPtr<AUWNPCCharacter> WeakNPC(NPC);
	if (const int32* Tier = NPCTiers.Find(WeakNPC))
	{
		return *Tier;
	}
	return 0;
}

int32 UUWBrainSubsystem::CalculateTier(const FVector& NPCLocation) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}

	float MinDist = MAX_FLT;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* PC = It->Get())
		{
			if (const APawn* Pawn = PC->GetPawn())
			{
				const float Dist = FVector::Dist(NPCLocation, Pawn->GetActorLocation());
				MinDist = FMath::Min(MinDist, Dist);
			}
		}
	}

	if (MinDist < TierReflectiveDistance) return 4; // Reflective
	if (MinDist < TierStrategicDistance)  return 3; // Strategic
	if (MinDist < TierTacticalDistance)   return 2; // Tactical
	if (MinDist < TierEmotionalDistance)  return 1; // Emotional
	return 0;                                       // Reactive
}

void UUWBrainSubsystem::UpdateTierAssignments()
{
	// Clean up stale entries
	RegisteredNPCs.RemoveAll([](const TWeakObjectPtr<AUWNPCCharacter>& Weak) {
		return !Weak.IsValid();
	});

	for (const auto& WeakNPC : RegisteredNPCs)
	{
		AUWNPCCharacter* NPC = WeakNPC.Get();
		if (!NPC)
		{
			continue;
		}

		const int32 NewTier = CalculateTier(NPC->GetActorLocation());
		int32& CurrentTier = NPCTiers.FindOrAdd(WeakNPC, 0);

		if (NewTier != CurrentTier)
		{
			CurrentTier = NewTier;

			// Adjust component tick rates based on tier
			// Strategic component: only active at Tier 3+
			if (UUWStrategicComponent* Strategic = NPC->FindComponentByClass<UUWStrategicComponent>())
			{
				Strategic->SetComponentTickEnabled(NewTier >= 3);
			}

			// Emotion: always ticks, but faster at higher tiers
			if (UUWEmotionComponent* Emotion = NPC->FindComponentByClass<UUWEmotionComponent>())
			{
				Emotion->PrimaryComponentTick.TickInterval = NewTier >= 2 ? 0.25f : 1.0f;
			}

			// Episodic memory cleanup: slower at low tiers
			if (UUWEpisodicMemoryComponent* Episodic = NPC->FindComponentByClass<UUWEpisodicMemoryComponent>())
			{
				Episodic->PrimaryComponentTick.TickInterval = NewTier >= 2 ? 5.0f : 30.0f;
			}
		}
	}
}
