// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Avatar/UWAvatarPersistence.h"
#include "Avatar/UWAvatarTags.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFilemanager.h"

#if WITH_DEV_AUTOMATION_TESTS

// --- Save/Load Roundtrip ---
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarPersistenceRoundtrip,
	"UEWorlds.Avatar.Persistence.SaveLoadRoundtrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarPersistenceRoundtrip::RunTest(const FString& Parameters)
{
	UUWAvatarPersistence* Persistence = NewObject<UUWAvatarPersistence>();

	// Create test profiles
	TArray<FUWAvatarProfile> Original;
	FUWAvatarProfile P1;
	P1.EnsureID();
	P1.DisplayName = TEXT("Avatar1");
	P1.Source.SourceHash = TEXT("hash1");
	Original.Add(P1);

	FUWAvatarProfile P2;
	P2.EnsureID();
	P2.DisplayName = TEXT("Avatar2");
	P2.Source.SourceHash = TEXT("hash2");
	Original.Add(P2);

	// Save
	TestTrue(TEXT("Save succeeds"), Persistence->SaveProfiles(Original));

	// Load
	TArray<FUWAvatarProfile> Loaded;
	TestTrue(TEXT("Load succeeds"), Persistence->LoadProfiles(Loaded));
	TestEqual(TEXT("Count matches"), Loaded.Num(), 2);
	TestEqual(TEXT("Name1 matches"), Loaded[0].DisplayName, TEXT("Avatar1"));
	TestEqual(TEXT("Name2 matches"), Loaded[1].DisplayName, TEXT("Avatar2"));

	return true;
}

// --- SaveProfile merge ---
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarPersistenceSaveProfile,
	"UEWorlds.Avatar.Persistence.SaveProfileMerge",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarPersistenceSaveProfile::RunTest(const FString& Parameters)
{
	UUWAvatarPersistence* Persistence = NewObject<UUWAvatarPersistence>();

	// Start clean — delete file if it exists from previous test
	const FString FilePath = UUWAvatarPersistence::GetProfilesPath();
	if (FPaths::FileExists(FilePath))
	{
		FPlatformFileManager::Get().GetPlatformFile().DeleteFile(*FilePath);
	}

	FUWAvatarProfile P1;
	P1.EnsureID();
	P1.DisplayName = TEXT("Original");
	P1.Source.SourceHash = TEXT("hashA");
	Persistence->SaveProfile(P1);

	// Update same profile
	P1.DisplayName = TEXT("Updated");
	Persistence->SaveProfile(P1);

	// Verify
	TArray<FUWAvatarProfile> Loaded;
	Persistence->LoadProfiles(Loaded);
	TestEqual(TEXT("Still 1 profile"), Loaded.Num(), 1);
	TestEqual(TEXT("Name updated"), Loaded[0].DisplayName, TEXT("Updated"));
	TestTrue(TEXT("Version incremented"), Loaded[0].Version > 0);

	return true;
}

// --- DeleteProfile ---
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarPersistenceDelete,
	"UEWorlds.Avatar.Persistence.DeleteProfile",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarPersistenceDelete::RunTest(const FString& Parameters)
{
	UUWAvatarPersistence* Persistence = NewObject<UUWAvatarPersistence>();

	// Start clean
	const FString FilePath = UUWAvatarPersistence::GetProfilesPath();
	if (FPaths::FileExists(FilePath))
	{
		FPlatformFileManager::Get().GetPlatformFile().DeleteFile(*FilePath);
	}

	FUWAvatarProfile P1;
	P1.EnsureID();
	P1.DisplayName = TEXT("ToDelete");
	Persistence->SaveProfile(P1);

	TestTrue(TEXT("Delete succeeds"), Persistence->DeleteProfile(P1.ProfileID));

	TArray<FUWAvatarProfile> Loaded;
	Persistence->LoadProfiles(Loaded);
	TestEqual(TEXT("Empty after delete"), Loaded.Num(), 0);

	return true;
}

// --- Load from nonexistent file returns false ---
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarPersistenceLoadEmpty,
	"UEWorlds.Avatar.Persistence.LoadEmptyReturnsGracefully",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarPersistenceLoadEmpty::RunTest(const FString& Parameters)
{
	UUWAvatarPersistence* Persistence = NewObject<UUWAvatarPersistence>();

	// Ensure file doesn't exist
	const FString FilePath = UUWAvatarPersistence::GetProfilesPath();
	if (FPaths::FileExists(FilePath))
	{
		FPlatformFileManager::Get().GetPlatformFile().DeleteFile(*FilePath);
	}

	TArray<FUWAvatarProfile> Loaded;
	const bool bResult = Persistence->LoadProfiles(Loaded);
	TestFalse(TEXT("Load returns false for missing file"), bResult);
	TestEqual(TEXT("Output array is empty"), Loaded.Num(), 0);

	return true;
}

// --- Delete nonexistent profile returns false ---
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarPersistenceDeleteNonexistent,
	"UEWorlds.Avatar.Persistence.DeleteNonexistentReturnsFalse",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarPersistenceDeleteNonexistent::RunTest(const FString& Parameters)
{
	UUWAvatarPersistence* Persistence = NewObject<UUWAvatarPersistence>();

	// Ensure file doesn't exist
	const FString FilePath = UUWAvatarPersistence::GetProfilesPath();
	if (FPaths::FileExists(FilePath))
	{
		FPlatformFileManager::Get().GetPlatformFile().DeleteFile(*FilePath);
	}

	const FGuid FakeID = FGuid::NewGuid();
	TestFalse(TEXT("Delete nonexistent returns false"), Persistence->DeleteProfile(FakeID));

	return true;
}

#endif
