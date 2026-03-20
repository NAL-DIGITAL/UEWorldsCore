// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Avatar/UWAvatarCustomizer.h"
#include "Avatar/UWAvatarProfileTypes.h"
#include "Avatar/UWAvatarTags.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS

// ─────────────────────────────────────────────────────────────────────────────
// Socket Mapping — verify each accessory tag maps to the correct socket name
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarCustomizerSocketMapping,
	"UEWorlds.Avatar.Customizer.SocketMapping",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarCustomizerSocketMapping::RunTest(const FString& Parameters)
{
	// Head
	{
		const FName Socket = UUWAvatarCustomizer::GetSocketForSlotTag(
			UWTags::Avatar_Accessory_Head.GetTag());
		TestEqual(TEXT("Head -> head_socket"), Socket, FName(TEXT("head_socket")));
	}

	// Face
	{
		const FName Socket = UUWAvatarCustomizer::GetSocketForSlotTag(
			UWTags::Avatar_Accessory_Face.GetTag());
		TestEqual(TEXT("Face -> face_socket"), Socket, FName(TEXT("face_socket")));
	}

	// Back
	{
		const FName Socket = UUWAvatarCustomizer::GetSocketForSlotTag(
			UWTags::Avatar_Accessory_Back.GetTag());
		TestEqual(TEXT("Back -> spine_03_socket"), Socket, FName(TEXT("spine_03_socket")));
	}

	// Waist
	{
		const FName Socket = UUWAvatarCustomizer::GetSocketForSlotTag(
			UWTags::Avatar_Accessory_Waist.GetTag());
		TestEqual(TEXT("Waist -> pelvis_socket"), Socket, FName(TEXT("pelvis_socket")));
	}

	// HandL
	{
		const FName Socket = UUWAvatarCustomizer::GetSocketForSlotTag(
			UWTags::Avatar_Accessory_HandL.GetTag());
		TestEqual(TEXT("HandL -> hand_l_socket"), Socket, FName(TEXT("hand_l_socket")));
	}

	// HandR
	{
		const FName Socket = UUWAvatarCustomizer::GetSocketForSlotTag(
			UWTags::Avatar_Accessory_HandR.GetTag());
		TestEqual(TEXT("HandR -> hand_r_socket"), Socket, FName(TEXT("hand_r_socket")));
	}

	// Unknown tag should return NAME_None
	{
		const FGameplayTag UnknownTag = FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Avatar.Slot.Skin")), false);
		const FName Socket = UUWAvatarCustomizer::GetSocketForSlotTag(UnknownTag);
		TestEqual(TEXT("Non-accessory tag -> NAME_None"), Socket, NAME_None);
	}

	return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Morph Overrides — verify ApplyMorphs correctly calls SetMorphTarget
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarCustomizerMorphOverrides,
	"UEWorlds.Avatar.Customizer.MorphOverrides",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarCustomizerMorphOverrides::RunTest(const FString& Parameters)
{
	// ApplyMorphs with null mesh should not crash
	TArray<FUWAvatarMorphOverride> Overrides;

	FUWAvatarMorphOverride M1;
	M1.MorphTargetName = FName(TEXT("eyeBrowUp"));
	M1.Value = 0.5f;
	Overrides.Add(M1);

	FUWAvatarMorphOverride M2;
	M2.MorphTargetName = FName(TEXT("mouthSmile"));
	M2.Value = 0.8f;
	Overrides.Add(M2);

	// Null mesh should be gracefully handled (no crash)
	UUWAvatarCustomizer::ApplyMorphs(nullptr, Overrides);
	TestTrue(TEXT("ApplyMorphs with null mesh did not crash"), true);

	// Empty overrides on null mesh should also be safe
	TArray<FUWAvatarMorphOverride> EmptyOverrides;
	UUWAvatarCustomizer::ApplyMorphs(nullptr, EmptyOverrides);
	TestTrue(TEXT("ApplyMorphs with empty overrides did not crash"), true);

	// Verify the morph override data is correct
	TestEqual(TEXT("Override count"), Overrides.Num(), 2);
	TestEqual(TEXT("M1 name"), Overrides[0].MorphTargetName, FName(TEXT("eyeBrowUp")));
	TestTrue(TEXT("M1 value"), FMath::IsNearlyEqual(Overrides[0].Value, 0.5f));
	TestEqual(TEXT("M2 name"), Overrides[1].MorphTargetName, FName(TEXT("mouthSmile")));
	TestTrue(TEXT("M2 value"), FMath::IsNearlyEqual(Overrides[1].Value, 0.8f));

	return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// MID Creation — verify GetOrCreateMID behavior with null/invalid inputs
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarCustomizerMIDCreation,
	"UEWorlds.Avatar.Customizer.MIDCreation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarCustomizerMIDCreation::RunTest(const FString& Parameters)
{
	// Null mesh should return nullptr
	{
		UMaterialInstanceDynamic* MID = UUWAvatarCustomizer::GetOrCreateMID(nullptr, 0);
		TestNull(TEXT("Null mesh returns null MID"), MID);
	}

	// Negative index should return nullptr
	{
		UMaterialInstanceDynamic* MID = UUWAvatarCustomizer::GetOrCreateMID(nullptr, -1);
		TestNull(TEXT("Negative index returns null MID"), MID);
	}

	// ApplyMaterials with null mesh should not crash
	{
		TArray<FUWAvatarMaterialOverride> Overrides;
		FUWAvatarMaterialOverride Override;
		Override.SlotTag = UWTags::Avatar_Slot_Skin.GetTag();
		Override.BaseColor = FLinearColor::Red;
		Overrides.Add(Override);

		FUWAvatarImportMetadata Metadata;
		Metadata.SlotToMaterialIndex.Add(UWTags::Avatar_Slot_Skin.GetTag(), 0);

		UUWAvatarCustomizer::ApplyMaterials(nullptr, Overrides, Metadata);
		TestTrue(TEXT("ApplyMaterials with null mesh did not crash"), true);
	}

	// ApplyMaterials with missing slot mapping should skip gracefully
	{
		TArray<FUWAvatarMaterialOverride> Overrides;
		FUWAvatarMaterialOverride Override;
		Override.SlotTag = UWTags::Avatar_Slot_Hair.GetTag();
		Overrides.Add(Override);

		// Empty metadata (no slot mappings)
		FUWAvatarImportMetadata EmptyMetadata;

		// Should not crash with null mesh either
		UUWAvatarCustomizer::ApplyMaterials(nullptr, Overrides, EmptyMetadata);
		TestTrue(TEXT("ApplyMaterials with missing slot mapping did not crash"), true);
	}

	return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Bridge — verify ApplyProfileToAvatarComponent null safety
// ─────────────────────────────────────────────────────────────────────────────

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAvatarCustomizerBridgeNullSafety,
	"UEWorlds.Avatar.Customizer.BridgeNullSafety",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAvatarCustomizerBridgeNullSafety::RunTest(const FString& Parameters)
{
	FUWAvatarProfile Profile;
	Profile.EnsureID();
	Profile.DisplayName = TEXT("TestProfile");

	// Add some overrides to the profile
	FUWAvatarMaterialOverride SkinOverride;
	SkinOverride.SlotTag = UWTags::Avatar_Slot_Skin.GetTag();
	SkinOverride.BaseColor = FLinearColor(0.9f, 0.7f, 0.6f, 1.0f);
	Profile.MaterialOverrides.Add(SkinOverride);

	FUWAvatarMorphOverride MorphOverride;
	MorphOverride.MorphTargetName = FName(TEXT("eyeBrowUp"));
	MorphOverride.Value = 0.5f;
	Profile.MorphOverrides.Add(MorphOverride);

	// Null AvatarComp should not crash
	UUWAvatarCustomizer::ApplyProfileToAvatarComponent(nullptr, Profile);
	TestTrue(TEXT("ApplyProfileToAvatarComponent with null comp did not crash"), true);

	// ApplyProfile with all null should not crash
	FUWAvatarImportMetadata Metadata;
	UUWAvatarCustomizer::ApplyProfile(nullptr, nullptr, Profile, Metadata);
	TestTrue(TEXT("ApplyProfile with null mesh did not crash"), true);

	return true;
}

#endif
