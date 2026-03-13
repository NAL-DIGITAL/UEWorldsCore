// Copyright NALWorlds Team. All Rights Reserved.
#include "Core/UWObjectPoolSubsystem.h"

AActor* UUWObjectPoolSubsystem::AcquireFromPool(TSubclassOf<AActor> ActorClass, const FTransform& Transform)
{
	if (!ActorClass) return nullptr;

	TArray<AActor*>& Pool = PooledActors.FindOrAdd(ActorClass);

	AActor* Actor = nullptr;
	while (Pool.Num() > 0)
	{
		Actor = Pool.Pop();
		if (IsValid(Actor))
		{
			Actor->SetActorTransform(Transform);
			Actor->SetActorHiddenInGame(false);
			Actor->SetActorEnableCollision(true);
			Actor->SetActorTickEnabled(true);
			return Actor;
		}
		Actor = nullptr;
	}

	// Pool empty, spawn new
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return GetWorld()->SpawnActor<AActor>(ActorClass, Transform, Params);
}

void UUWObjectPoolSubsystem::ReturnToPool(AActor* Actor)
{
	if (!IsValid(Actor)) return;

	Actor->SetActorHiddenInGame(true);
	Actor->SetActorEnableCollision(false);
	Actor->SetActorTickEnabled(false);

	PooledActors.FindOrAdd(Actor->GetClass()).Add(Actor);
}

void UUWObjectPoolSubsystem::PrewarmPool(TSubclassOf<AActor> ActorClass, int32 Count)
{
	if (!ActorClass || !GetWorld()) return;

	TArray<AActor*>& Pool = PooledActors.FindOrAdd(ActorClass);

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
			Pool.Add(Actor);
		}
	}
}

int32 UUWObjectPoolSubsystem::GetPoolSize(TSubclassOf<AActor> ActorClass) const
{
	if (const TArray<AActor*>* Pool = PooledActors.Find(ActorClass))
	{
		return Pool->Num();
	}
	return 0;
}

void UUWObjectPoolSubsystem::Deinitialize()
{
	for (auto& Pair : PooledActors)
	{
		for (AActor* Actor : Pair.Value)
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
			}
		}
	}
	PooledActors.Empty();

	Super::Deinitialize();
}
