// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Inventory/UWCraftingComponent.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "Inventory/UWInventoryTypes.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWCraftingSpec, "UEWorlds.Inventory.Crafting",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	UUWItem* CreateItem(FName ItemID, bool bCraftable = false)
	{
		UUWItem* Item = NewObject<UUWItem>();
		Item->ItemID = ItemID;
		Item->bStackable = true;
		Item->MaxStackSize = 99;
		Item->bCraftable = bCraftable;
		return Item;
	}

	/** Create an actor with both inventory and crafting components */
	AActor* CreateCraftingActor()
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* Actor = TestWorld->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		return Actor;
	}

END_DEFINE_SPEC(FUWCraftingSpec)

void FUWCraftingSpec::Define()
{
	BeforeEach([this]()
	{
		TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("TestWorld created"), TestWorld);
	});

	AfterEach([this]()
	{
		if (TestWorld)
		{
			TestWorld->DestroyWorld(false);
			TestWorld = nullptr;
		}
	});

	Describe(TEXT("EUWCraftResult"), [this]()
	{
		It(TEXT("should have expected enum values"), [this]()
		{
			TestEqual(TEXT("Success is 0"), (uint8)EUWCraftResult::Success, (uint8)0);
			TestEqual(TEXT("NotCraftable is 1"), (uint8)EUWCraftResult::NotCraftable, (uint8)1);
			TestEqual(TEXT("MissingIngredients is 2"), (uint8)EUWCraftResult::MissingIngredients, (uint8)2);
			TestEqual(TEXT("InventoryFull is 3"), (uint8)EUWCraftResult::InventoryFull, (uint8)3);
			TestEqual(TEXT("OnCooldown is 4"), (uint8)EUWCraftResult::OnCooldown, (uint8)4);
			TestEqual(TEXT("Failed is 5"), (uint8)EUWCraftResult::Failed, (uint8)5);
		});
	});

	Describe(TEXT("RecipeDefinition"), [this]()
	{
		It(TEXT("should define a crafting recipe on an item"), [this]()
		{
			UUWItem* IronIngot = CreateItem(TEXT("IronIngot"));
			UUWItem* Wood = CreateItem(TEXT("Wood"));

			UUWItem* Sword = CreateItem(TEXT("IronSword"), true);
			Sword->CraftingRecipe.Add(IronIngot, 3);
			Sword->CraftingRecipe.Add(Wood, 1);

			TestTrue(TEXT("Sword is craftable"), Sword->bCraftable);
			TestEqual(TEXT("Recipe has 2 ingredients"), Sword->CraftingRecipe.Num(), 2);
			TestEqual(TEXT("Requires 3 iron ingots"), Sword->CraftingRecipe[IronIngot], 3);
			TestEqual(TEXT("Requires 1 wood"), Sword->CraftingRecipe[Wood], 1);
		});

		It(TEXT("should mark non-craftable items correctly"), [this]()
		{
			UUWItem* BasicItem = CreateItem(TEXT("BasicItem"), false);
			TestFalse(TEXT("BasicItem is not craftable"), BasicItem->bCraftable);
			TestEqual(TEXT("Empty recipe"), BasicItem->CraftingRecipe.Num(), 0);
		});
	});

	Describe(TEXT("CraftingComponent"), [this]()
	{
		It(TEXT("should have configurable cooldown"), [this]()
		{
			UUWCraftingComponent* CraftComp = NewObject<UUWCraftingComponent>();
			TestEqual(TEXT("Default cooldown is 0.5s"), CraftComp->CraftCooldown, 0.5f);

			CraftComp->CraftCooldown = 2.0f;
			TestEqual(TEXT("Cooldown set to 2.0s"), CraftComp->CraftCooldown, 2.0f);
		});

		It(TEXT("should support known recipes filtering"), [this]()
		{
			UUWCraftingComponent* CraftComp = NewObject<UUWCraftingComponent>();

			UUWItem* Sword = CreateItem(TEXT("IronSword"), true);
			UUWItem* Shield = CreateItem(TEXT("IronShield"), true);

			CraftComp->KnownRecipes.Add(Sword);

			TestEqual(TEXT("One known recipe"), CraftComp->KnownRecipes.Num(), 1);
			TestTrue(TEXT("Sword is known"), CraftComp->KnownRecipes.Contains(Sword));
			TestFalse(TEXT("Shield is not known"), CraftComp->KnownRecipes.Contains(Shield));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
