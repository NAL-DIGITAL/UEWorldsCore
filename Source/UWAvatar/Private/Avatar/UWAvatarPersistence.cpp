// Copyright NALWorlds Team. All Rights Reserved.

#include "Avatar/UWAvatarPersistence.h"
#include "UWAvatar.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFilemanager.h"
#include "Engine/Engine.h"

FString UUWAvatarPersistence::GetProfilesPath()
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Avatars"), TEXT("profiles.json"));
}

FString UUWAvatarPersistence::GetThumbnailsDir()
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Avatars"), TEXT("Thumbnails"));
}

bool UUWAvatarPersistence::LoadProfiles(TArray<FUWAvatarProfile>& OutProfiles)
{
	OutProfiles.Empty();

	const FString FilePath = GetProfilesPath();
	if (!FPaths::FileExists(FilePath))
	{
		// No file yet — empty state is valid
		return false;
	}

	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *FilePath))
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Failed to read profiles file: %s"), *FilePath);
		return false;
	}

	if (!FJsonObjectConverter::JsonArrayStringToUStruct(JsonString, &OutProfiles))
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Failed to deserialize profiles from: %s"), *FilePath);
		return false;
	}

	UE_LOG(LogUWAvatar, Log, TEXT("Loaded %d avatar profiles from %s"), OutProfiles.Num(), *FilePath);
	return true;
}

bool UUWAvatarPersistence::SaveProfiles(const TArray<FUWAvatarProfile>& Profiles)
{
	const FString FilePath = GetProfilesPath();
	const FString Directory = FPaths::GetPath(FilePath);

	// Ensure directory exists
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	if (!PlatformFile.DirectoryExists(*Directory))
	{
		if (!PlatformFile.CreateDirectoryTree(*Directory))
		{
			UE_LOG(LogUWAvatar, Error, TEXT("Failed to create directory: %s"), *Directory);
			return false;
		}
	}

	// Update LastModified on each profile
	TArray<FUWAvatarProfile> ProfilesToSave = Profiles;
	const FDateTime Now = FDateTime::UtcNow();
	for (FUWAvatarProfile& Profile : ProfilesToSave)
	{
		Profile.LastModified = Now;
	}

	// Serialize to JSON array
	FString JsonString;
	TArray<TSharedPtr<FJsonValue>> JsonArray;
	for (const FUWAvatarProfile& Profile : ProfilesToSave)
	{
		TSharedPtr<FJsonObject> JsonObj = FJsonObjectConverter::UStructToJsonObject(Profile);
		if (JsonObj.IsValid())
		{
			JsonArray.Add(MakeShared<FJsonValueObject>(JsonObj));
		}
	}
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonString);
	FJsonSerializer::Serialize(JsonArray, Writer);
	Writer->Close();
	if (JsonString.IsEmpty())
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Failed to serialize profiles to JSON"));
		return false;
	}

	if (!FFileHelper::SaveStringToFile(JsonString, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Failed to write profiles file: %s"), *FilePath);
		return false;
	}

	UE_LOG(LogUWAvatar, Log, TEXT("Saved %d avatar profiles to %s"), ProfilesToSave.Num(), *FilePath);
	return true;
}

bool UUWAvatarPersistence::SaveProfile(const FUWAvatarProfile& Profile)
{
	TArray<FUWAvatarProfile> Existing;
	LoadProfiles(Existing); // OK if file doesn't exist yet

	// Find existing profile by ID and replace, or append
	bool bFound = false;
	for (FUWAvatarProfile& Existing_Profile : Existing)
	{
		if (Existing_Profile.ProfileID == Profile.ProfileID)
		{
			// Increment version on update
			FUWAvatarProfile Updated = Profile;
			Updated.Version = Existing_Profile.Version + 1;
			Existing_Profile = Updated;
			bFound = true;
			break;
		}
	}

	if (!bFound)
	{
		FUWAvatarProfile NewProfile = Profile;
		NewProfile.EnsureID();
		Existing.Add(NewProfile);
	}

	return SaveProfiles(Existing);
}

bool UUWAvatarPersistence::DeleteProfile(const FGuid& ProfileID)
{
	TArray<FUWAvatarProfile> Existing;
	LoadProfiles(Existing);

	const int32 Removed = Existing.RemoveAll(
		[&ProfileID](const FUWAvatarProfile& P)
		{
			return P.ProfileID == ProfileID;
		});

	if (Removed == 0)
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("DeleteProfile: no profile found with ID %s"), *ProfileID.ToString());
		return false;
	}

	return SaveProfiles(Existing);
}

void UUWAvatarPersistence::RequestDebouncedSave(const TArray<FUWAvatarProfile>& Profiles)
{
	PendingSaveProfiles = Profiles;

	// Use world timer if available
	UWorld* World = GEngine ? GEngine->GetCurrentPlayWorld() : nullptr;
	if (World)
	{
		World->GetTimerManager().ClearTimer(DebounceSaveTimer);
		World->GetTimerManager().SetTimer(
			DebounceSaveTimer, this, &UUWAvatarPersistence::ExecuteDebouncedSave,
			2.0f, false);
	}
	else
	{
		// No world available — save immediately
		ExecuteDebouncedSave();
	}
}

void UUWAvatarPersistence::ExecuteDebouncedSave()
{
	if (PendingSaveProfiles.Num() > 0)
	{
		SaveProfiles(PendingSaveProfiles);
		PendingSaveProfiles.Empty();
	}
}
