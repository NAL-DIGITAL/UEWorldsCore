// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Inventory/UWLootTable.h"
#include "Inventory/UWItem.h"
#include "Inventory/UWInventoryTypes.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWLootTableSpec, "UEWorlds.Inventory.LootTable",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UUWItem* CreateTestItem(FName ItemID, EUWItemRarity Rarity = EUWItemRarity::Common)
	{
		UUWItem* Item = NewObject<UUWItem>();
		Item->ItemID = ItemID;
		Item->Rarity = Rarity;
		Item->bStackable = true;
		Item->MaxStackSize = 99;
		return Item;
	}

	UUWLootTable* CreateTestTable()
	{
		return NewObject<UUWLootTable>();
	}

END_DEFINE_SPEC(FUWLootTableSpec)

void FUWLootTableSpec::Define()
{
	Describe(TEXT("GenerateLoot"), [this]()
	{
		It(TEXT("should return items when table has entries"), [this]()
		{
			UUWLootTable* Table = CreateTestTable();
			Table->RollCount = 1;
			Table->DropChance = 1.0f;

			FUWLootEntry Entry;
			Entry.Item = CreateTestItem(TEXT("Sword"));
			Entry.Weight = 1.0f;
			Entry.MinCount = 1;
			Entry.MaxCount = 1;
			Table->Entries.Add(Entry);

			TArray<FUWItemStack> Loot = Table->GenerateLoot(0, 1.0f);
			TestTrue(TEXT("Generated at least one item"), Loot.Num() > 0);
			if (Loot.Num() > 0)
			{
				TestNotNull(TEXT("Item is not null"), Loot[0].Item.Get());
				TestTrue(TEXT("Count is positive"), Loot[0].Count > 0);
			}
		});

		It(TEXT("should return empty when table has no entries"), [this]()
		{
			UUWLootTable* Table = CreateTestTable();
			Table->RollCount = 1;
			Table->DropChance = 1.0f;

			TArray<FUWItemStack> Loot = Table->GenerateLoot(0, 1.0f);
			TestEqual(TEXT("No loot from empty table"), Loot.Num(), 0);
		});

		It(TEXT("should respect level filtering on entries"), [this]()
		{
			UUWLootTable* Table = CreateTestTable();
			Table->RollCount = 3;
			Table->DropChance = 1.0f;

			// Low-level item (1-5)
			FUWLootEntry LowEntry;
			LowEntry.Item = CreateTestItem(TEXT("WoodSword"));
			LowEntry.Weight = 1.0f;
			LowEntry.MinLevel = 1;
			LowEntry.MaxLevel = 5;
			Table->Entries.Add(LowEntry);

			// High-level item (10+)
			FUWLootEntry HighEntry;
			HighEntry.Item = CreateTestItem(TEXT("DiamondSword"), EUWItemRarity::Epic);
			HighEntry.Weight = 1.0f;
			HighEntry.MinLevel = 10;
			HighEntry.MaxLevel = 0;  // No cap
			Table->Entries.Add(HighEntry);

			// At level 3, only WoodSword is eligible
			TArray<FUWItemStack> LowLoot = Table->GenerateLoot(3, 1.0f);
			for (const FUWItemStack& Stack : LowLoot)
			{
				if (Stack.Item)
				{
					TestEqual(TEXT("Low level only gets WoodSword"), Stack.Item->ItemID, FName(TEXT("WoodSword")));
				}
			}

			// At level 15, only DiamondSword is eligible
			TArray<FUWItemStack> HighLoot = Table->GenerateLoot(15, 1.0f);
			for (const FUWItemStack& Stack : HighLoot)
			{
				if (Stack.Item)
				{
					TestEqual(TEXT("High level only gets DiamondSword"), Stack.Item->ItemID, FName(TEXT("DiamondSword")));
				}
			}
		});

		It(TEXT("should produce multiple items with multiple roll count"), [this]()
		{
			UUWLootTable* Table = CreateTestTable();
			Table->RollCount = 5;
			Table->DropChance = 1.0f;

			FUWLootEntry Entry;
			Entry.Item = CreateTestItem(TEXT("Potion"));
			Entry.Weight = 1.0f;
			Table->Entries.Add(Entry);

			TArray<FUWItemStack> Loot = Table->GenerateLoot(0, 1.0f);
			TestEqual(TEXT("5 rolls produce 5 items"), Loot.Num(), 5);
		});
	});

	Describe(TEXT("LootEntry.IsEligible"), [this]()
	{
		It(TEXT("should be eligible when no level restrictions"), [this]()
		{
			FUWLootEntry Entry;
			Entry.Item = CreateTestItem(TEXT("Apple"));
			Entry.MinLevel = 0;
			Entry.MaxLevel = 0;

			TestTrue(TEXT("Eligible at level 0"), Entry.IsEligible(0));
			TestTrue(TEXT("Eligible at level 100"), Entry.IsEligible(100));
		});

		It(TEXT("should be ineligible when level too low"), [this]()
		{
			FUWLootEntry Entry;
			Entry.Item = CreateTestItem(TEXT("EliteSword"));
			Entry.MinLevel = 10;
			Entry.MaxLevel = 0;

			TestFalse(TEXT("Not eligible at level 5"), Entry.IsEligible(5));
			TestTrue(TEXT("Eligible at level 10"), Entry.IsEligible(10));
		});

		It(TEXT("should be ineligible when level too high"), [this]()
		{
			FUWLootEntry Entry;
			Entry.Item = CreateTestItem(TEXT("TrainerSword"));
			Entry.MinLevel = 0;
			Entry.MaxLevel = 5;

			TestTrue(TEXT("Eligible at level 3"), Entry.IsEligible(3));
			TestFalse(TEXT("Not eligible at level 10"), Entry.IsEligible(10));
		});

		It(TEXT("should be ineligible when item is null"), [this]()
		{
			FUWLootEntry Entry;
			Entry.Item = nullptr;
			Entry.MinLevel = 0;
			Entry.MaxLevel = 0;

			TestFalse(TEXT("Not eligible with null item"), Entry.IsEligible(0));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
