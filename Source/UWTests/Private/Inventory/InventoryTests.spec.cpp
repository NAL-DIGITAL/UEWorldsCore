// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "GameplayTagsManager.h"
#include "Core/UWGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventorySlotTags,
	"UEWorlds.Inventory.SlotTagsExist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FInventorySlotTags::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("MainHand slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.MainHand"), false).IsValid());
	TestTrue(TEXT("OffHand slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.OffHand"), false).IsValid());
	TestTrue(TEXT("TwoHanded slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.TwoHanded"), false).IsValid());
	TestTrue(TEXT("Head slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Head"), false).IsValid());
	TestTrue(TEXT("Chest slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Chest"), false).IsValid());
	TestTrue(TEXT("Hands slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Hands"), false).IsValid());
	TestTrue(TEXT("Legs slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Legs"), false).IsValid());
	TestTrue(TEXT("Feet slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Feet"), false).IsValid());
	TestTrue(TEXT("Back slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Back"), false).IsValid());
	TestTrue(TEXT("Accessory1 slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Accessory1"), false).IsValid());
	TestTrue(TEXT("Accessory2 slot tag"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Accessory2"), false).IsValid());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInventorySlotTagHierarchy,
	"UEWorlds.Inventory.SlotTagHierarchyMatching",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FInventorySlotTagHierarchy::RunTest(const FString& Parameters)
{
	// All slot tags should match the parent UW.Slot query
	FGameplayTag SlotParent = FGameplayTag::RequestGameplayTag(TEXT("UW.Slot"), false);
	FGameplayTag MainHand = FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.MainHand"), false);

	if (SlotParent.IsValid() && MainHand.IsValid())
	{
		TestTrue(TEXT("MainHand matches Slot parent"), MainHand.MatchesTag(SlotParent));
	}

	// Equipped item container filtering
	FGameplayTagContainer EquippedSlots;
	FGameplayTag HeadTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Head"), false);
	FGameplayTag ChestTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Chest"), false);

	if (HeadTag.IsValid()) EquippedSlots.AddTag(HeadTag);
	if (ChestTag.IsValid()) EquippedSlots.AddTag(ChestTag);

	if (HeadTag.IsValid())
	{
		TestTrue(TEXT("Container has Head"), EquippedSlots.HasTagExact(HeadTag));
	}

	FGameplayTag FeetTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Feet"), false);
	if (FeetTag.IsValid())
	{
		TestFalse(TEXT("Container does not have Feet"), EquippedSlots.HasTagExact(FeetTag));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
