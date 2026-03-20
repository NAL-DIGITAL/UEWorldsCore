// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Avatar/UWAvatarProfileTypes.h"
#include "Avatar/UWAvatarTags.h"
#include "JsonObjectConverter.h"

#if WITH_DEV_AUTOMATION_TESTS

// --- Profile ID generation ---
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarProfileEnsureID,
	"UEWorlds.Avatar.Types.ProfileEnsureID",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarProfileEnsureID::RunTest(const FString& Parameters)
{
	FUWAvatarProfile Profile;
	TestFalse(TEXT("ProfileID starts invalid"), Profile.ProfileID.IsValid());
	Profile.EnsureID();
	TestTrue(TEXT("ProfileID valid after EnsureID"), Profile.ProfileID.IsValid());
	const FGuid FirstID = Profile.ProfileID;
	Profile.EnsureID();
	TestEqual(TEXT("EnsureID is idempotent"), Profile.ProfileID, FirstID);
	return true;
}

// --- JSON roundtrip ---
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarProfileJsonRoundtrip,
	"UEWorlds.Avatar.Types.ProfileJsonRoundtrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarProfileJsonRoundtrip::RunTest(const FString& Parameters)
{
	FUWAvatarProfile Original;
	Original.EnsureID();
	Original.DisplayName = TEXT("TestAvatar");
	Original.Source.SourceHash = TEXT("abc123");
	Original.Source.OriginalFileName = TEXT("test.vrm");
	Original.Version = 3;

	FUWAvatarMaterialOverride MatOverride;
	MatOverride.SlotTag = UWTags::Avatar_Slot_Skin.GetTag();
	MatOverride.BaseColor = FLinearColor::Red;
	Original.MaterialOverrides.Add(MatOverride);

	FUWAvatarMorphOverride MorphOverride;
	MorphOverride.MorphTargetName = FName(TEXT("eyeBrowUp"));
	MorphOverride.Value = 0.75f;
	Original.MorphOverrides.Add(MorphOverride);

	// Serialize
	FString JsonString;
	FJsonObjectConverter::UStructToJsonObjectString(Original, JsonString);
	TestTrue(TEXT("JSON not empty"), !JsonString.IsEmpty());

	// Deserialize
	FUWAvatarProfile Restored;
	TestTrue(TEXT("Deserialize succeeds"),
		FJsonObjectConverter::JsonObjectStringToUStruct(JsonString, &Restored));
	TestEqual(TEXT("ProfileID matches"), Restored.ProfileID, Original.ProfileID);
	TestEqual(TEXT("DisplayName matches"), Restored.DisplayName, Original.DisplayName);
	TestEqual(TEXT("SourceHash matches"), Restored.Source.SourceHash, Original.Source.SourceHash);
	TestEqual(TEXT("Version matches"), Restored.Version, Original.Version);
	TestEqual(TEXT("MaterialOverrides count"), Restored.MaterialOverrides.Num(), 1);
	TestEqual(TEXT("MorphOverrides count"), Restored.MorphOverrides.Num(), 1);

	return true;
}

// --- Tags exist ---
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarTagsExist,
	"UEWorlds.Avatar.Types.TagsExist",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarTagsExist::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Skin tag valid"), UWTags::Avatar_Slot_Skin.GetTag().IsValid());
	TestTrue(TEXT("Hair tag valid"), UWTags::Avatar_Slot_Hair.GetTag().IsValid());
	TestTrue(TEXT("Head accessory valid"), UWTags::Avatar_Accessory_Head.GetTag().IsValid());
	TestTrue(TEXT("Local source valid"), UWTags::Avatar_Source_Local.GetTag().IsValid());
	TestTrue(TEXT("Skin matches hierarchy"),
		UWTags::Avatar_Slot_Skin.GetTag().MatchesTag(
			FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Avatar.Slot")))));
	return true;
}

#endif
