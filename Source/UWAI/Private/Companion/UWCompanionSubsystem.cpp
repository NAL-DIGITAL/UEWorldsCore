// Copyright NALWorlds Team. All Rights Reserved.

#include "Companion/UWCompanionSubsystem.h"
#include "Companion/UWCompanionComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UUWCompanionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Set up periodic cleanup of destroyed companions (every 5 seconds)
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			CleanupTimerHandle,
			this,
			&UUWCompanionSubsystem::CleanupDestroyedCompanions,
			5.0f,
			true);
	}
}

void UUWCompanionSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CleanupTimerHandle);
	}

	CompanionDatabase.Empty();
	ActiveCompanions.Empty();

	Super::Deinitialize();
}

// ========== Definition Registry ==========

void UUWCompanionSubsystem::RegisterDefinition(const FUWCompanionDefinition& Definition)
{
	if (Definition.CompanionID == NAME_None)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCompanionSubsystem: Cannot register definition with empty CompanionID"));
		return;
	}

	CompanionDatabase.Add(Definition.CompanionID, Definition);
}

bool UUWCompanionSubsystem::GetDefinition(FName CompanionID, FUWCompanionDefinition& OutDefinition) const
{
	if (const FUWCompanionDefinition* Found = CompanionDatabase.Find(CompanionID))
	{
		OutDefinition = *Found;
		return true;
	}
	return false;
}

TArray<FUWCompanionDefinition> UUWCompanionSubsystem::GetAllDefinitions() const
{
	TArray<FUWCompanionDefinition> Result;
	CompanionDatabase.GenerateValueArray(Result);
	return Result;
}

// ========== Spawning ==========

AActor* UUWCompanionSubsystem::SpawnCompanion(FName CompanionID, FVector Location, const FUniqueNetIdRepl& OwnerID)
{
	// Look up definition
	const FUWCompanionDefinition* Def = CompanionDatabase.Find(CompanionID);
	if (!Def)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCompanionSubsystem: No definition found for CompanionID '%s'"), *CompanionID.ToString());
		return nullptr;
	}

	// Check player companion limit
	if (!CanPlayerSpawnCompanion(OwnerID))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCompanionSubsystem: Player has reached max companions (%d)"), MaxCompanionsPerPlayer);
		return nullptr;
	}

	// Validate companion class
	if (!Def->CompanionClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCompanionSubsystem: Definition '%s' has no CompanionClass set"), *CompanionID.ToString());
		return nullptr;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// Spawn the actor
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AActor* SpawnedActor = World->SpawnActor<AActor>(Def->CompanionClass, FTransform(FRotator::ZeroRotator, Location), SpawnParams);
	if (!SpawnedActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWCompanionSubsystem: Failed to spawn companion actor for '%s'"), *CompanionID.ToString());
		return nullptr;
	}

	// Find or create the companion component
	UUWCompanionComponent* CompanionComp = SpawnedActor->FindComponentByClass<UUWCompanionComponent>();
	if (!CompanionComp)
	{
		CompanionComp = NewObject<UUWCompanionComponent>(SpawnedActor, UUWCompanionComponent::StaticClass(), TEXT("CompanionComponent"));
		CompanionComp->RegisterComponent();
	}

	// Initialize from definition
	CompanionComp->Definition = *Def;
	CompanionComp->Stats = Def->BaseStats;
	CompanionComp->bIsWild = false;
	CompanionComp->SetCompanionOwner(OwnerID);

	// Track the companion
	TArray<TWeakObjectPtr<AActor>>& PlayerCompanions = ActiveCompanions.FindOrAdd(OwnerID);
	PlayerCompanions.Add(SpawnedActor);

	OnCompanionSpawned.Broadcast(SpawnedActor, OwnerID);

	return SpawnedActor;
}

void UUWCompanionSubsystem::DespawnCompanion(AActor* CompanionActor)
{
	if (!CompanionActor)
	{
		return;
	}

	// Find the owner and remove from tracking
	FUniqueNetIdRepl FoundOwnerID;
	for (auto& Pair : ActiveCompanions)
	{
		TArray<TWeakObjectPtr<AActor>>& Companions = Pair.Value;
		const int32 Idx = Companions.IndexOfByPredicate([CompanionActor](const TWeakObjectPtr<AActor>& Weak)
		{
			return Weak.Get() == CompanionActor;
		});

		if (Idx != INDEX_NONE)
		{
			FoundOwnerID = Pair.Key;
			Companions.RemoveAtSwap(Idx);
			break;
		}
	}

	// If the companion has a component, dismount any rider first
	if (UUWCompanionComponent* CompanionComp = CompanionActor->FindComponentByClass<UUWCompanionComponent>())
	{
		if (CompanionComp->IsMounted())
		{
			CompanionComp->Dismount();
		}
	}

	OnCompanionDespawned.Broadcast(CompanionActor, FoundOwnerID);

	CompanionActor->Destroy();
}

// ========== Queries ==========

TArray<AActor*> UUWCompanionSubsystem::GetPlayerCompanions(const FUniqueNetIdRepl& OwnerID) const
{
	TArray<AActor*> Result;

	if (const TArray<TWeakObjectPtr<AActor>>* Companions = ActiveCompanions.Find(OwnerID))
	{
		for (const TWeakObjectPtr<AActor>& Weak : *Companions)
		{
			if (AActor* Actor = Weak.Get())
			{
				Result.Add(Actor);
			}
		}
	}

	return Result;
}

int32 UUWCompanionSubsystem::GetCompanionCount(const FUniqueNetIdRepl& OwnerID) const
{
	if (const TArray<TWeakObjectPtr<AActor>>* Companions = ActiveCompanions.Find(OwnerID))
	{
		int32 Count = 0;
		for (const TWeakObjectPtr<AActor>& Weak : *Companions)
		{
			if (Weak.IsValid())
			{
				Count++;
			}
		}
		return Count;
	}
	return 0;
}

TArray<AActor*> UUWCompanionSubsystem::GetAllActiveCompanions() const
{
	TArray<AActor*> Result;

	for (const auto& Pair : ActiveCompanions)
	{
		for (const TWeakObjectPtr<AActor>& Weak : Pair.Value)
		{
			if (AActor* Actor = Weak.Get())
			{
				Result.Add(Actor);
			}
		}
	}

	return Result;
}

bool UUWCompanionSubsystem::CanPlayerSpawnCompanion(const FUniqueNetIdRepl& OwnerID) const
{
	return GetCompanionCount(OwnerID) < MaxCompanionsPerPlayer;
}

// ========== Internal ==========

void UUWCompanionSubsystem::CleanupDestroyedCompanions()
{
	for (auto It = ActiveCompanions.CreateIterator(); It; ++It)
	{
		TArray<TWeakObjectPtr<AActor>>& Companions = It.Value();

		// Remove invalid (destroyed) entries
		Companions.RemoveAll([](const TWeakObjectPtr<AActor>& Weak)
		{
			return !Weak.IsValid();
		});

		// Remove empty player entries
		if (Companions.Num() == 0)
		{
			It.RemoveCurrent();
		}
	}
}
