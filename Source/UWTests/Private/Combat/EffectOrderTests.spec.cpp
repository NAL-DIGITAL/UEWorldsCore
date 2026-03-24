// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Combat/UWEffectApplicationOrder.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWEffectOrderSpec, "UEWorlds.Combat.EffectApplicationOrder",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWEffectOrderSpec)

void FUWEffectOrderSpec::Define()
{
	Describe(TEXT("FUWEffectGroup"), [this]()
	{
		It(TEXT("should default to weight 0"), [this]()
		{
			FUWEffectGroup Group;
			TestEqual(TEXT("Default weight 0"), Group.Weight, 0);
			TestTrue(TEXT("Empty group name"), Group.GroupName.IsEmpty());
			TestEqual(TEXT("No effects"), Group.Effects.Num(), 0);
		});

		It(TEXT("should configure group with weight and name"), [this]()
		{
			FUWEffectGroup Group;
			Group.GroupName = TEXT("BaseStats");
			Group.Weight = 10;

			TestEqual(TEXT("Group name"), Group.GroupName, FString(TEXT("BaseStats")));
			TestEqual(TEXT("Weight 10"), Group.Weight, 10);
		});
	});

	Describe(TEXT("GroupOrdering"), [this]()
	{
		It(TEXT("should sort groups by weight ascending"), [this]()
		{
			TArray<FUWEffectGroup> Groups;

			FUWEffectGroup Boosts;
			Boosts.GroupName = TEXT("Boosts");
			Boosts.Weight = 30;
			Groups.Add(Boosts);

			FUWEffectGroup Ancestry;
			Ancestry.GroupName = TEXT("Ancestry");
			Ancestry.Weight = 0;
			Groups.Add(Ancestry);

			FUWEffectGroup ClassGroup;
			ClassGroup.GroupName = TEXT("Class");
			ClassGroup.Weight = 20;
			Groups.Add(ClassGroup);

			FUWEffectGroup Background;
			Background.GroupName = TEXT("Background");
			Background.Weight = 10;
			Groups.Add(Background);

			// Sort by weight (ascending = applied first)
			Groups.Sort([](const FUWEffectGroup& A, const FUWEffectGroup& B)
			{
				return A.Weight < B.Weight;
			});

			TestEqual(TEXT("First: Ancestry (0)"), Groups[0].GroupName, FString(TEXT("Ancestry")));
			TestEqual(TEXT("Second: Background (10)"), Groups[1].GroupName, FString(TEXT("Background")));
			TestEqual(TEXT("Third: Class (20)"), Groups[2].GroupName, FString(TEXT("Class")));
			TestEqual(TEXT("Fourth: Boosts (30)"), Groups[3].GroupName, FString(TEXT("Boosts")));
		});

		It(TEXT("should preserve insertion order for equal weights"), [this]()
		{
			TArray<FUWEffectGroup> Groups;

			FUWEffectGroup A;
			A.GroupName = TEXT("A");
			A.Weight = 10;
			Groups.Add(A);

			FUWEffectGroup B;
			B.GroupName = TEXT("B");
			B.Weight = 10;
			Groups.Add(B);

			// Stable sort preserves order for equal weights
			Groups.StableSort([](const FUWEffectGroup& X, const FUWEffectGroup& Y)
			{
				return X.Weight < Y.Weight;
			});

			TestEqual(TEXT("A before B (same weight)"), Groups[0].GroupName, FString(TEXT("A")));
			TestEqual(TEXT("B after A (same weight)"), Groups[1].GroupName, FString(TEXT("B")));
		});
	});

	Describe(TEXT("UUWEffectApplicationOrder"), [this]()
	{
		It(TEXT("should create with empty groups"), [this]()
		{
			UUWEffectApplicationOrder* Order = NewObject<UUWEffectApplicationOrder>();
			TestNotNull(TEXT("Order created"), Order);
			TestEqual(TEXT("No groups"), Order->Groups.Num(), 0);
		});

		It(TEXT("should populate groups matching OpenPF2 pattern"), [this]()
		{
			UUWEffectApplicationOrder* Order = NewObject<UUWEffectApplicationOrder>();

			FUWEffectGroup Ancestry;
			Ancestry.GroupName = TEXT("Ancestry");
			Ancestry.Weight = 0;
			Order->Groups.Add(Ancestry);

			FUWEffectGroup Background;
			Background.GroupName = TEXT("Background");
			Background.Weight = 10;
			Order->Groups.Add(Background);

			FUWEffectGroup ClassGroup;
			ClassGroup.GroupName = TEXT("Class");
			ClassGroup.Weight = 20;
			Order->Groups.Add(ClassGroup);

			FUWEffectGroup Boosts;
			Boosts.GroupName = TEXT("Boosts");
			Boosts.Weight = 30;
			Order->Groups.Add(Boosts);

			TestEqual(TEXT("4 groups"), Order->Groups.Num(), 4);

			// Verify ordering
			for (int32 i = 1; i < Order->Groups.Num(); ++i)
			{
				TestTrue(TEXT("Groups ordered by weight"),
					Order->Groups[i].Weight >= Order->Groups[i - 1].Weight);
			}
		});

		It(TEXT("should find group by name"), [this]()
		{
			UUWEffectApplicationOrder* Order = NewObject<UUWEffectApplicationOrder>();

			FUWEffectGroup Equipment;
			Equipment.GroupName = TEXT("Equipment");
			Equipment.Weight = 40;
			Order->Groups.Add(Equipment);

			FUWEffectGroup Buffs;
			Buffs.GroupName = TEXT("Buffs");
			Buffs.Weight = 50;
			Order->Groups.Add(Buffs);

			const FString TargetName = TEXT("Buffs");
			const FUWEffectGroup* Found = nullptr;
			for (const FUWEffectGroup& G : Order->Groups)
			{
				if (G.GroupName == TargetName)
				{
					Found = &G;
					break;
				}
			}

			TestNotNull(TEXT("Found Buffs group"), Found);
			if (Found)
			{
				TestEqual(TEXT("Buffs weight is 50"), Found->Weight, 50);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
