// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Inventory/UWInventoryTypes.h"
#include "Inventory/UWItem.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWItemStackSpec, "UEWorlds.Inventory.ItemStack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UUWItem* CreateItem(FName ID, bool bStackable = true, int32 MaxStack = 99)
	{
		UUWItem* Item = NewObject<UUWItem>();
		Item->ItemID = ID;
		Item->bStackable = bStackable;
		Item->MaxStackSize = MaxStack;
		Item->Weight = 1.0f;
		return Item;
	}

END_DEFINE_SPEC(FUWItemStackSpec)

void FUWItemStackSpec::Define()
{
	Describe(TEXT("FUWItemStack"), [this]()
	{
		It(TEXT("should be invalid when empty"), [this]()
		{
			FUWItemStack Stack;
			TestFalse(TEXT("Default stack is invalid"), Stack.IsValid());
		});

		It(TEXT("should be valid with item and positive count"), [this]()
		{
			FUWItemStack Stack;
			Stack.Item = CreateItem(TEXT("Apple"));
			Stack.Count = 5;

			TestTrue(TEXT("Stack is valid"), Stack.IsValid());
		});

		It(TEXT("should be invalid with null item"), [this]()
		{
			FUWItemStack Stack;
			Stack.Item = nullptr;
			Stack.Count = 5;

			TestFalse(TEXT("Null item invalid"), Stack.IsValid());
		});

		It(TEXT("should be invalid with zero count"), [this]()
		{
			FUWItemStack Stack;
			Stack.Item = CreateItem(TEXT("Apple"));
			Stack.Count = 0;

			TestFalse(TEXT("Zero count invalid"), Stack.IsValid());
		});

		It(TEXT("should store custom data"), [this]()
		{
			FUWItemStack Stack;
			Stack.Item = CreateItem(TEXT("EnchantedSword"));
			Stack.Count = 1;
			Stack.CustomData.Add(TEXT("FireDamage"), 25.0f);
			Stack.CustomData.Add(TEXT("AttackSpeed"), 1.5f);

			TestEqual(TEXT("2 custom data entries"), Stack.CustomData.Num(), 2);
			TestEqual(TEXT("FireDamage is 25"), Stack.CustomData[TEXT("FireDamage")], 25.0f);
			TestEqual(TEXT("AttackSpeed is 1.5"), Stack.CustomData[TEXT("AttackSpeed")], 1.5f);
		});

		It(TEXT("should track durability"), [this]()
		{
			FUWItemStack Stack;
			Stack.Item = CreateItem(TEXT("IronSword"), false);
			Stack.Item->bHasDurability = true;
			Stack.Item->MaxDurability = 100.0f;
			Stack.Count = 1;
			Stack.Durability = 75.0f;

			TestEqual(TEXT("Durability is 75"), Stack.Durability, 75.0f);
			TestTrue(TEXT("Has durability"), Stack.Item->bHasDurability);
		});

		It(TEXT("should default to infinite durability (-1)"), [this]()
		{
			FUWItemStack Stack;
			TestEqual(TEXT("Default durability is -1"), Stack.Durability, -1.0f);
		});

		It(TEXT("should have unique instance IDs for non-stackable items"), [this]()
		{
			FUWItemStack Stack1;
			Stack1.Item = CreateItem(TEXT("UniqueSword"), false);
			Stack1.Count = 1;
			Stack1.InstanceID = FGuid::NewGuid();

			FUWItemStack Stack2;
			Stack2.Item = CreateItem(TEXT("UniqueSword"), false);
			Stack2.Count = 1;
			Stack2.InstanceID = FGuid::NewGuid();

			TestTrue(TEXT("Stack1 has valid GUID"), Stack1.InstanceID.IsValid());
			TestTrue(TEXT("Stack2 has valid GUID"), Stack2.InstanceID.IsValid());
			TestFalse(TEXT("GUIDs are different"), Stack1.InstanceID == Stack2.InstanceID);
		});
	});

	Describe(TEXT("FUWInventorySlot"), [this]()
	{
		It(TEXT("should be empty by default"), [this]()
		{
			FUWInventorySlot Slot;
			TestTrue(TEXT("Default slot is empty"), Slot.IsEmpty());
			TestFalse(TEXT("Not locked"), Slot.bLocked);
			TestEqual(TEXT("Slot index -1"), Slot.SlotIndex, -1);
		});

		It(TEXT("should not be empty with valid item"), [this]()
		{
			FUWInventorySlot Slot;
			Slot.ItemStack.Item = CreateItem(TEXT("Apple"));
			Slot.ItemStack.Count = 3;

			TestFalse(TEXT("Slot not empty"), Slot.IsEmpty());
		});

		It(TEXT("should support tag-based slot filtering"), [this]()
		{
			FUWInventorySlot Slot;
			FGameplayTag WeaponTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.MainHand"), false);
			if (WeaponTag.IsValid())
			{
				Slot.AllowedTags.AddTag(WeaponTag);
				TestTrue(TEXT("Slot has allowed tags"), Slot.AllowedTags.HasTag(WeaponTag));
			}
			else
			{
				AddWarning(TEXT("UW.Slot.MainHand not registered, skipping"));
			}
		});
	});

	Describe(TEXT("UUWItem Properties"), [this]()
	{
		It(TEXT("should identify equippable items"), [this]()
		{
			UUWItem* Sword = CreateItem(TEXT("Sword"), false);
			Sword->SlotTag = FGameplayTag::RequestGameplayTag(TEXT("UW.Slot.MainHand"), false);

			if (Sword->SlotTag.IsValid())
			{
				TestTrue(TEXT("Sword is equippable"), Sword->IsEquippable());
			}
			else
			{
				AddWarning(TEXT("Slot tag not registered, skipping"));
			}
		});

		It(TEXT("should return rarity color"), [this]()
		{
			UUWItem* Item = CreateItem(TEXT("LegendaryBlade"));
			Item->Rarity = EUWItemRarity::Legendary;

			FLinearColor Color = Item->GetRarityColor();
			// Just verify it returns a valid color (not crashing)
			TestTrue(TEXT("Color has valid components"),
				Color.R >= 0.0f && Color.G >= 0.0f && Color.B >= 0.0f);
		});

		It(TEXT("should return category display name"), [this]()
		{
			UUWItem* Item = CreateItem(TEXT("HealthPotion"));
			Item->Category = EUWItemCategory::Consumable;

			FText Name = Item->GetCategoryName();
			TestFalse(TEXT("Category name not empty"), Name.IsEmpty());
		});

		It(TEXT("should have all expected rarity levels"), [this]()
		{
			TestEqual(TEXT("Common is 0"), (uint8)EUWItemRarity::Common, (uint8)0);
			TestEqual(TEXT("Uncommon is 1"), (uint8)EUWItemRarity::Uncommon, (uint8)1);
			TestEqual(TEXT("Rare is 2"), (uint8)EUWItemRarity::Rare, (uint8)2);
			TestEqual(TEXT("Epic is 3"), (uint8)EUWItemRarity::Epic, (uint8)3);
			TestEqual(TEXT("Legendary is 4"), (uint8)EUWItemRarity::Legendary, (uint8)4);
			TestEqual(TEXT("Unique is 5"), (uint8)EUWItemRarity::Unique, (uint8)5);
		});

		It(TEXT("should have all expected item categories"), [this]()
		{
			TestEqual(TEXT("Generic is 0"), (uint8)EUWItemCategory::Generic, (uint8)0);
			TestEqual(TEXT("Weapon is 1"), (uint8)EUWItemCategory::Weapon, (uint8)1);
			TestEqual(TEXT("Armor is 2"), (uint8)EUWItemCategory::Armor, (uint8)2);
			TestEqual(TEXT("Consumable is 3"), (uint8)EUWItemCategory::Consumable, (uint8)3);
			TestEqual(TEXT("Quest is 4"), (uint8)EUWItemCategory::Quest, (uint8)4);
			TestEqual(TEXT("Material is 5"), (uint8)EUWItemCategory::Material, (uint8)5);
			TestEqual(TEXT("Key is 6"), (uint8)EUWItemCategory::Key, (uint8)6);
			TestEqual(TEXT("Currency is 7"), (uint8)EUWItemCategory::Currency, (uint8)7);
			TestEqual(TEXT("Misc is 8"), (uint8)EUWItemCategory::Misc, (uint8)8);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
