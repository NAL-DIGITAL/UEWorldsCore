// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Avatar/UWAvatarProfileTypes.h"
#include "GameplayTagContainer.h"
#include "UWAvatarWorldSubsystem.generated.h"

class UUWAvatarImporter;
class UUWAvatarPersistence;

/**
 * World subsystem managing active avatars.
 * - Tracks which actors have avatars applied
 * - Provides procedural avatar assignment for NPCs
 * - Owns the importer and persistence instances
 */
UCLASS()
class UWAVATAR_API UUWAvatarWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Get the shared importer instance. */
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	UUWAvatarImporter* GetImporter() const { return Importer; }

	/** Get the shared persistence instance. */
	UUWAvatarPersistence* GetPersistence() const { return Persistence; }

	/**
	 * Apply an avatar profile to an actor (player or NPC).
	 * Handles VRM loading, retarget setup, and customization.
	 */
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void ApplyAvatar(AActor* TargetActor, const FUWAvatarProfile& Profile);

	/**
	 * Assign a random avatar from the local pool matching tags.
	 * For procedural NPC spawning. Randomizes hue +/-15% for variety.
	 */
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void AssignRandomProfile(AActor* NPCActor, const FGameplayTagContainer& PoolTags);

	/** Remove avatar from an actor (cleanup). */
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	void RemoveAvatar(AActor* TargetActor);

	/** Get the profile applied to an actor, if any. */
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	bool GetActiveProfile(AActor* Actor, FUWAvatarProfile& OutProfile) const;

	/** Get the number of currently active avatars. */
	UFUNCTION(BlueprintCallable, Category = "Avatar")
	int32 GetActiveAvatarCount() const;

private:
	UPROPERTY()
	TObjectPtr<UUWAvatarImporter> Importer;

	UPROPERTY()
	TObjectPtr<UUWAvatarPersistence> Persistence;

	/** Active avatar profiles by actor. */
	TMap<TWeakObjectPtr<AActor>, FUWAvatarProfile> ActiveAvatars;

	/** Purge stale entries whose actors have been destroyed. */
	void PurgeStaleEntries();
};
