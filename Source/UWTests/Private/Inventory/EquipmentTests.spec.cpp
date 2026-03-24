// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "GameplayTagsManager.h"
#include "Inventory/UWInventoryTypes.h"
#include "Inventory/UWItem.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWEquipmentSpec, "UEWorlds.Inventory.Equipment",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UUWItem* CreateEquippableItem(FName ItemID, const FString& SlotTagName,
		EUWItemRarity Rarity = EUWItemRarity::Common)
	{
		UUWItem* Item = NewObject<UUWItem>();
		Item->ItemID = ItemID;
		Item->Rarity = Rarity;
		Item->SlotTag = FGameplayTag::RequestGameplayTag(FName(*SlotTagName), false);
		Item->bStackable = false;
		return Item;
	}

	UUWItem* CreateNonEquippableItem(FName ItemID)
	{
		UUWItem* Item = NewObject<UUWItem>();
		Item->ItemID = ItemID;
		// SlotTag left invalid = not equippable
		return Item;
	}

END_DEFINE_SPEC(FUWEquipmentSpec)

void FUWEquipmentSpec::Define()
{
	Describe(TEXT("IsEquippable"), [this]()
	{
		It(TEXT("should return true for items with a valid slot tag"), [this]()
		{
			UUWItem* Sword = CreateEquippableItem(TEXT("IronSword"), TEXT("UW.Slot.MainHand"));
			if (Sword->SlotTag.IsValid())
			{
				TestTrue(TEXT("Sword is equippable"), Sword->IsEquippable());
			}
			else
			{
				AddWarning(TEXT("UW.Slot.MainHand tag not registered, skipping"));
			}
		});

		It(TEXT("should return false for items without a slot tag"), [this]()
		{
			UUWItem* Potion = CreateNonEquippableItem(TEXT("HealthPotion"));
			TestFalse(TEXT("Potion is not equippable"), Potion->IsEquippable());
		});
	});

	Describe(TEXT("FUWEquipmentEntry"), [this]()
	{
		It(TEXT("should construct with slot tag and item stack"), [this]()
		{
			FGameplayTag SlotTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Head"), false);
			FUWItemStack Stack;
			Stack.Item = CreateEquippableItem(TEXT("IronHelm"), TEXT("UW.Slot.Head"));
			Stack.Count = 1;

			if (SlotTag.IsValid())
			{
				FUWEquipmentEntry Entry(SlotTag, Stack);
				TestTrue(TEXT("Entry slot tag matches"), Entry.SlotTag == SlotTag);
				TestNotNull(TEXT("Entry item is set"), Entry.ItemStack.Item.Get());
				TestEqual(TEXT("Entry count is 1"), Entry.ItemStack.Count, 1);
			}
			else
			{
				AddWarning(TEXT("UW.Slot.Head tag not registered, skipping"));
			}
		});

		It(TEXT("should default construct with invalid state"), [this]()
		{
			FUWEquipmentEntry Entry;
			TestFalse(TEXT("Default slot tag is invalid"), Entry.SlotTag.IsValid());
			TestFalse(TEXT("Default item stack is invalid"), Entry.ItemStack.IsValid());
		});
	});

	Describe(TEXT("SlotValidation"), [this]()
	{
		It(TEXT("should validate equipment for correct slot"), [this]()
		{
			UUWItem* Helm = CreateEquippableItem(TEXT("IronHelm"), TEXT("UW.Slot.Head"));
			FGameplayTag HeadTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Head"), false);

			if (Helm->SlotTag.IsValid() && HeadTag.IsValid())
			{
				TestTrue(TEXT("Helm slot matches Head"), Helm->SlotTag.MatchesTagExact(HeadTag));
			}
			else
			{
				AddWarning(TEXT("Slot tags not registered, skipping"));
			}
		});

		It(TEXT("should reject equipment for wrong slot"), [this]()
		{
			UUWItem* Helm = CreateEquippableItem(TEXT("IronHelm"), TEXT("UW.Slot.Head"));
			FGameplayTag ChestTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.Chest"), false);

			if (Helm->SlotTag.IsValid() && ChestTag.IsValid())
			{
				TestFalse(TEXT("Helm slot does not match Chest"), Helm->SlotTag.MatchesTagExact(ChestTag));
			}
			else
			{
				AddWarning(TEXT("Slot tags not registered, skipping"));
			}
		});
	});

	Describe(TEXT("ItemRequirements"), [this]()
	{
		It(TEXT("should define equip requirements on items"), [this]()
		{
			UUWItem* EliteSword = CreateEquippableItem(TEXT("EliteSword"), TEXT("UW.Slot.MainHand"), EUWItemRarity::Epic);

			FUWItemRequirement Req;
			Req.MetricName = TEXT("Strength");
			Req.MinValue = 50.0f;
			EliteSword->EquipRequirements.Add(Req);

			TestEqual(TEXT("One equip requirement"), EliteSword->EquipRequirements.Num(), 1);
			TestEqual(TEXT("Requirement metric is Strength"), EliteSword->EquipRequirements[0].MetricName, FName(TEXT("Strength")));
			TestEqual(TEXT("Requirement min is 50"), EliteSword->EquipRequirements[0].MinValue, 50.0f);
		});

		It(TEXT("should define equip effects on items"), [this]()
		{
			UUWItem* Armor = CreateEquippableItem(TEXT("ChainMail"), TEXT("UW.Slot.Chest"));

			FUWItemEffect Effect;
			Effect.TargetMetric = TEXT("Armor");
			Effect.Value = 25.0f;
			Effect.Duration = 0.0f; // Permanent while equipped
			Armor->EquipEffects.Add(Effect);

			TestEqual(TEXT("One equip effect"), Armor->EquipEffects.Num(), 1);
			TestEqual(TEXT("Effect targets Armor metric"), Armor->EquipEffects[0].TargetMetric, FName(TEXT("Armor")));
			TestEqual(TEXT("Effect value is 25"), Armor->EquipEffects[0].Value, 25.0f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
