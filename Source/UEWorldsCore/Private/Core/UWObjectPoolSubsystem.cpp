// Copyright NALWorlds Team. All Rights Reserved.
#include "Core/UWObjectPoolSubsystem.h"
#include "Core/UWSubsystem.h"
#include "Core/UWSignalBus.h"
#include "Primitives/UWPrimitive.h"

static TAutoConsoleVariable<bool> CVarObjectPooling(
	TEXT("uw.ObjectPooling"),
	true,
	TEXT("Enable/disable actor object pooling. When disabled, SpawnPooled falls back to standard SpawnActor."),
	ECVF_Default
);

bool UUWObjectPoolSubsystem::IsPoolingEnabled()
{
	return CVarObjectPooling.GetValueOnGameThread();
}

AActor* UUWObjectPoolSubsystem::AcquireFromPool(TSubclassOf<AActor> ActorClass, const FTransform& Transform)
{
	if (!ActorClass) return nullptr;

	// Bypass pool if disabled
	if (!IsPoolingEnabled())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return GetWorld()->SpawnActor<AActor>(ActorClass, Transform, Params);
	}

	TArray<TWeakObjectPtr<AActor>>& Pool = PooledActors.FindOrAdd(ActorClass);

	AActor* Actor = nullptr;
	while (Pool.Num() > 0)
	{
		TWeakObjectPtr<AActor> WeakActor = Pool.Pop();
		if (WeakActor.IsValid())
		{
			Actor = WeakActor.Get();
			Actor->SetActorTransform(Transform);
			Actor->SetActorHiddenInGame(false);
			Actor->SetActorEnableCollision(true);
			Actor->SetActorTickEnabled(true);

			// Notify via IUWPoolable interface
			if (Actor->Implements<UUWPoolable>())
			{
				IUWPoolable::Execute_OnPoolAcquired(Actor);
			}

			TotalAcquires++;
			return Actor;
		}
		// WeakActor was stale (GC'd or level transition), skip it
	}

	// Pool empty — spawn new
	TotalPoolMisses++;
	TotalAcquires++;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return GetWorld()->SpawnActor<AActor>(ActorClass, Transform, Params);
}

void UUWObjectPoolSubsystem::ReturnToPool(AActor* Actor)
{
	if (!IsValid(Actor)) return;

	// If pooling disabled, just destroy
	if (!IsPoolingEnabled())
	{
		Actor->Destroy();
		return;
	}

	// Clear all timers — prevents pooled actors from firing stale timer callbacks
	// (e.g. UWSpawner respawn timers, UWGameTimer countdowns)
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(Actor);
	}

	// Clear primitive-specific state to prevent identity leaking between pool lifetimes
	if (AUWPrimitive* Primitive = Cast<AUWPrimitive>(Actor))
	{
		// Clear connections via accessor that handles push-model dirty marking
		Primitive->ClearConnections();

		// Unregister from subsystem before resetting PrimitiveID (BUG-010)
		if (UUWSubsystem* Subsystem = UUWSubsystem::Get(this))
		{
			Subsystem->UnregisterPrimitive(Primitive);
		}

		// Reset identity so recycled actors don't retain previous-life IDs
		Primitive->PrimitiveID = NAME_None;

		// Clear authority (will be re-assigned on next acquire/spawn)
		Primitive->AuthorityPlayerId = FUniqueNetIdRepl();

		// Unsubscribe from signal bus channels
		if (UWorld* World = GetWorld())
		{
			if (UUWSignalBus* Bus = World->GetSubsystem<UUWSignalBus>())
			{
				Bus->UnsubscribeAll(Primitive);
			}
		}
	}

	// Notify via IUWPoolable interface
	if (Actor->Implements<UUWPoolable>())
	{
		IUWPoolable::Execute_OnPoolReturned(Actor);
	}

	Actor->SetActorHiddenInGame(true);
	Actor->SetActorEnableCollision(false);
	Actor->SetActorTickEnabled(false);

	PooledActors.FindOrAdd(Actor->GetClass()).Add(TWeakObjectPtr<AActor>(Actor));
	TotalReturns++;
}

void UUWObjectPoolSubsystem::PrewarmPool(TSubclassOf<AActor> ActorClass, int32 Count)
{
	if (!ActorClass || !GetWorld() || !IsPoolingEnabled()) return;

	TArray<TWeakObjectPtr<AActor>>& Pool = PooledActors.FindOrAdd(ActorClass);

	for (int32 i = 0; i < Count; i++)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Actor = GetWorld()->SpawnActor<AActor>(ActorClass, FTransform::Identity, Params);
		if (Actor)
		{
			Actor->SetActorHiddenInGame(true);
			Actor->SetActorEnableCollision(false);
			Actor->SetActorTickEnabled(false);

			if (Actor->Implements<UUWPoolable>())
			{
				IUWPoolable::Execute_OnPoolPrewarm(Actor);
			}

			Pool.Add(TWeakObjectPtr<AActor>(Actor));
		}
	}
}

int32 UUWObjectPoolSubsystem::GetPoolSize(TSubclassOf<AActor> ActorClass) const
{
	if (const TArray<TWeakObjectPtr<AActor>>* Pool = PooledActors.Find(ActorClass))
	{
		return Pool->Num();
	}
	return 0;
}

int32 UUWObjectPoolSubsystem::GetTotalPooledActors() const
{
	int32 Total = 0;
	for (const auto& Pair : PooledActors)
	{
		Total += Pair.Value.Num();
	}
	return Total;
}

int32 UUWObjectPoolSubsystem::GetActivePoolCount() const
{
	return PooledActors.Num();
}

AActor* UUWObjectPoolSubsystem::SpawnPooled(const UObject* WorldContextObject, TSubclassOf<AActor> ActorClass, const FTransform& Transform)
{
	if (!WorldContextObject) return nullptr;

	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	if (!World) return nullptr;

	UUWObjectPoolSubsystem* PoolSubsystem = World->GetSubsystem<UUWObjectPoolSubsystem>();
	if (PoolSubsystem)
	{
		return PoolSubsystem->AcquireFromPool(ActorClass, Transform);
	}

	// Fallback: standard spawn
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AActor>(ActorClass, Transform, Params);
}

void UUWObjectPoolSubsystem::ReleaseToPool(const UObject* WorldContextObject, AActor* Actor)
{
	if (!WorldContextObject || !IsValid(Actor)) return;

	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	if (!World) return;

	UUWObjectPoolSubsystem* PoolSubsystem = World->GetSubsystem<UUWObjectPoolSubsystem>();
	if (PoolSubsystem)
	{
		PoolSubsystem->ReturnToPool(Actor);
		return;
	}

	// Fallback: destroy
	Actor->Destroy();
}

void UUWObjectPoolSubsystem::Deinitialize()
{
	for (auto& Pair : PooledActors)
	{
		for (const TWeakObjectPtr<AActor>& WeakActor : Pair.Value)
		{
			if (WeakActor.IsValid())
			{
				WeakActor->Destroy();
			}
		}
	}
	PooledActors.Empty();

	UE_LOG(LogTemp, Log, TEXT("UWObjectPoolSubsystem: Shutdown. Acquires=%d Returns=%d PoolMisses=%d"),
		TotalAcquires, TotalReturns, TotalPoolMisses);

	Super::Deinitialize();
}
