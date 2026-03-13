// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWObjectPoolSubsystem.generated.h"

UCLASS()
class UEWORLDSCORE_API UUWObjectPoolSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category = "UW|Pool")
	AActor* AcquireFromPool(TSubclassOf<AActor> ActorClass, const FTransform& Transform);

	UFUNCTION(BlueprintCallable, Category = "UW|Pool")
	void ReturnToPool(AActor* Actor);

	UFUNCTION(BlueprintCallable, Category = "UW|Pool")
	void PrewarmPool(TSubclassOf<AActor> ActorClass, int32 Count);

	UFUNCTION(BlueprintPure, Category = "UW|Pool")
	int32 GetPoolSize(TSubclassOf<AActor> ActorClass) const;

	virtual void Deinitialize() override;

protected:
	TMap<UClass*, TArray<AActor*>> PooledActors;
};
