// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAISubsystem.h"
#include "Character/UWCharacter.h"
#include "AI/UWAINPCData.h"
#include "BehaviorTree/BehaviorTree.h"
#include "AIController.h"
#include "UEWorldsGameplay.h"

void UUWAISubsystem::RegisterNPC(AUWCharacter* NPC, UUWAINPCData* Data)
{
	if (!NPC || !Data)
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWAISubsystem::RegisterNPC: Invalid NPC or Data"));
		return;
	}

	RegisteredNPCs.Add(TWeakObjectPtr<AUWCharacter>(NPC), Data);

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWAISubsystem: Registered NPC %s (ID: %s, Type: %s)"),
		*NPC->GetName(), *Data->NPCID.ToString(), *Data->NPCType.ToString());
}

void UUWAISubsystem::UnregisterNPC(AUWCharacter* NPC)
{
	if (!NPC)
	{
		return;
	}

	const int32 Removed = RegisteredNPCs.Remove(TWeakObjectPtr<AUWCharacter>(NPC));
	if (Removed > 0)
	{
		UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWAISubsystem: Unregistered NPC %s"), *NPC->GetName());
	}
}

void UUWAISubsystem::BroadcastStimulus(FVector Location, float Range, FGameplayTag StimulusType, AActor* Source)
{
	if (!StimulusType.IsValid())
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWAISubsystem::BroadcastStimulus: Invalid StimulusType tag"));
		return;
	}

	const float RangeSquared = Range * Range;
	int32 NotifiedCount = 0;

	// Clean up stale entries and notify NPCs in range
	TArray<TWeakObjectPtr<AUWCharacter>> StaleKeys;

	for (auto& Pair : RegisteredNPCs)
	{
		AUWCharacter* NPC = Pair.Key.Get();
		if (!NPC)
		{
			StaleKeys.Add(Pair.Key);
			continue;
		}

		const float DistSquared = FVector::DistSquared(NPC->GetActorLocation(), Location);

		// Use the smaller of broadcast range and NPC's perception radius
		const float EffectiveRange = Pair.Value ? FMath::Min(Range, Pair.Value->PerceptionRadius) : Range;
		const float EffectiveRangeSquared = EffectiveRange * EffectiveRange;

		if (DistSquared <= EffectiveRangeSquared)
		{
			// Report stimulus to NPC's AI controller
			if (AAIController* AICtrl = Cast<AAIController>(NPC->GetController()))
			{
				// Subclasses or listeners can hook into this via gameplay events
				// For now, log the stimulus reception
				UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("UWAISubsystem: NPC %s received stimulus %s from %s (dist: %.0f)"),
					*NPC->GetName(), *StimulusType.ToString(),
					Source ? *Source->GetName() : TEXT("None"),
					FMath::Sqrt(DistSquared));
			}
			NotifiedCount++;
		}
	}

	// Remove stale entries
	for (const auto& Key : StaleKeys)
	{
		RegisteredNPCs.Remove(Key);
	}

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("UWAISubsystem: Broadcast stimulus %s at (%.0f, %.0f, %.0f) range %.0f — notified %d NPCs"),
		*StimulusType.ToString(), Location.X, Location.Y, Location.Z, Range, NotifiedCount);
}

TArray<AUWCharacter*> UUWAISubsystem::GetNPCsInRange(FVector Location, float Range) const
{
	TArray<AUWCharacter*> Result;
	const float RangeSquared = Range * Range;

	for (const auto& Pair : RegisteredNPCs)
	{
		AUWCharacter* NPC = Pair.Key.Get();
		if (!NPC)
		{
			continue;
		}

		const float DistSquared = FVector::DistSquared(NPC->GetActorLocation(), Location);
		if (DistSquared <= RangeSquared)
		{
			Result.Add(NPC);
		}
	}

	return Result;
}

AUWCharacter* UUWAISubsystem::SpawnTestAgent(TSubclassOf<AUWCharacter> AgentClass, FTransform SpawnTransform, UBehaviorTree* TestBehavior)
{
	UWorld* World = GetWorld();
	if (!World || !AgentClass)
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWAISubsystem::SpawnTestAgent: Invalid world or agent class"));
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AUWCharacter* Agent = World->SpawnActor<AUWCharacter>(AgentClass, SpawnTransform, SpawnParams);
	if (!Agent)
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWAISubsystem::SpawnTestAgent: Failed to spawn agent"));
		return nullptr;
	}

	// Run behavior tree if provided
	if (TestBehavior)
	{
		if (AAIController* AICtrl = Cast<AAIController>(Agent->GetController()))
		{
			AICtrl->RunBehaviorTree(TestBehavior);
			UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWAISubsystem: Spawned test agent %s with behavior tree %s"),
				*Agent->GetName(), *TestBehavior->GetName());
		}
		else
		{
			UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWAISubsystem: Test agent %s has no AIController — behavior tree not started"),
				*Agent->GetName());
		}
	}
	else
	{
		UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWAISubsystem: Spawned test agent %s (no behavior tree)"), *Agent->GetName());
	}

	return Agent;
}
