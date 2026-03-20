// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Avatar/UWAvatarProfileTypes.h"
#include "UWAvatarPersistence.generated.h"

/**
 * Local save/load for avatar profiles.
 * Saves to {ProjectSavedDir}/Avatars/profiles.json.
 * Auto-save debounced at 2 seconds to batch rapid slider changes.
 */
UCLASS(BlueprintType)
class UWAVATAR_API UUWAvatarPersistence : public UObject
{
	GENERATED_BODY()

public:
	/** Load all profiles from disk. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Persistence")
	bool LoadProfiles(TArray<FUWAvatarProfile>& OutProfiles);

	/** Save all profiles to disk. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Persistence")
	bool SaveProfiles(const TArray<FUWAvatarProfile>& Profiles);

	/** Save a single profile (merge into existing). */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Persistence")
	bool SaveProfile(const FUWAvatarProfile& Profile);

	/** Delete a profile by ID. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Persistence")
	bool DeleteProfile(const FGuid& ProfileID);

	/** Request debounced save (2s delay). Call after each edit. */
	void RequestDebouncedSave(const TArray<FUWAvatarProfile>& Profiles);

	/** Get the profiles file path. */
	static FString GetProfilesPath();

	/** Get the thumbnails directory. */
	static FString GetThumbnailsDir();

private:
	FTimerHandle DebounceSaveTimer;
	TArray<FUWAvatarProfile> PendingSaveProfiles;
	void ExecuteDebouncedSave();
};
