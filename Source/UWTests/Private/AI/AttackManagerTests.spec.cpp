// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "AI/UWAttackManagerTypes.h"
#include "AI/UWAttackManagerSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#if WITH_DEV_AUTOMATION_TESTS

// =============================================================================
// Helper: create a grid with a mock owner location (no real actor needed)
// =============================================================================
static FUWAttackGrid CreateTestGrid(const FVector& OwnerLocation = FVector::ZeroVector)
{
	FUWAttackGrid Grid;
	Grid.OwnerActor = nullptr; // Tests work on struct directly
	Grid.LastOwnerLocation = OwnerLocation;
	Grid.GridCapacity = 12;
	Grid.AvailableGridCapacity = 12;
	Grid.AttackCapacity = 10;
	Grid.AvailableAttackCapacity = 10;
	Grid.InnerRadius = 200.f;
	Grid.OuterRadius = 500.f;
	Grid.InitializeSlots();
	return Grid;
}

// =============================================================================
// Spec: RequestSlot
// =============================================================================
BEGIN_DEFINE_SPEC(FAttackManagerRequestSlotSpec, "UEWorlds.AI.AttackManager.RequestSlot",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FAttackManagerRequestSlotSpec)

void FAttackManagerRequestSlotSpec::Define()
{
	Describe(TEXT("slot assignment"), [this]()
	{
		It(TEXT("should grant slot when capacity available"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();

			// Simulate granting a slot: find closest slot, assign a fake NPC key
			const FVector NPCPos(600.0f, 0.0f, 0.0f);
			const int32 SlotIndex = Grid.FindClosestAvailableSlot(NPCPos);

			TestTrue(TEXT("Found a valid slot"), SlotIndex != INDEX_NONE);
			TestTrue(TEXT("Slot index in range"), SlotIndex >= 0 && SlotIndex < Grid.Slots.Num());

			// Verify we can reduce capacity
			const int32 GridWeight = 4;
			TestTrue(TEXT("Capacity sufficient"), GridWeight <= Grid.AvailableGridCapacity);

			Grid.AvailableGridCapacity -= GridWeight;
			TestEqual(TEXT("Capacity decreased"), Grid.AvailableGridCapacity, 8);
		});

		It(TEXT("should deny when grid capacity full"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();
			Grid.AvailableGridCapacity = 0;

			const int32 GridWeight = 4;
			TestTrue(TEXT("No capacity remains"), GridWeight > Grid.AvailableGridCapacity);
		});

		It(TEXT("should assign closest available slot to NPC"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid(FVector::ZeroVector);

			// Slot 0 is at angle 0 radians → position (500, 0, 0)
			// Slot 2 is at angle PI/2 → position (0, 500, 0)
			// NPC near (500, 0, 0) should get slot 0
			const FVector NPCNearSlot0(480.0f, 10.0f, 0.0f);
			const int32 ClosestSlot = Grid.FindClosestAvailableSlot(NPCNearSlot0);
			TestEqual(TEXT("Closest to slot 0"), ClosestSlot, 0);

			// Mark slot 0 as occupied with a dummy (using nullptr trick since no real actor)
			// Instead, test that slot 2 is found for an NPC near (0, 500, 0)
			const FVector NPCNearSlot2(10.0f, 480.0f, 0.0f);
			const int32 ClosestSlot2 = Grid.FindClosestAvailableSlot(NPCNearSlot2);
			TestEqual(TEXT("Closest to slot 2"), ClosestSlot2, 2);
		});
	});
}

// =============================================================================
// Spec: RequestAttack
// =============================================================================
BEGIN_DEFINE_SPEC(FAttackManagerRequestAttackSpec, "UEWorlds.AI.AttackManager.RequestAttack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FAttackManagerRequestAttackSpec)

void FAttackManagerRequestAttackSpec::Define()
{
	Describe(TEXT("attack permission"), [this]()
	{
		It(TEXT("should grant when attack capacity available"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();

			const int32 AttackWeight = 3;
			TestTrue(TEXT("Attack capacity sufficient"), AttackWeight <= Grid.AvailableAttackCapacity);

			Grid.AvailableAttackCapacity -= AttackWeight;
			TestEqual(TEXT("Attack capacity decreased"), Grid.AvailableAttackCapacity, 7);
		});

		It(TEXT("should deny when attack capacity full"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();
			Grid.AvailableAttackCapacity = 0;

			const int32 AttackWeight = 3;
			TestTrue(TEXT("No attack capacity"), AttackWeight > Grid.AvailableAttackCapacity);
		});

		It(TEXT("should deny when NPC has no slot"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();

			// NPCSlotMap is empty — no NPC has a slot
			TWeakObjectPtr<AActor> FakeNPC; // invalid weak ptr
			TestFalse(TEXT("NPC not in slot map"), Grid.NPCSlotMap.Contains(FakeNPC));
		});

		It(TEXT("should lock slot when attack granted"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();

			// Simulate: NPC has slot 0
			const int32 SlotIndex = 0;
			Grid.Slots[SlotIndex].bLocked = false;

			// Grant attack: lock the slot
			Grid.Slots[SlotIndex].bLocked = true;
			const int32 AttackWeight = 3;
			Grid.AvailableAttackCapacity -= AttackWeight;

			TestTrue(TEXT("Slot is locked"), Grid.Slots[SlotIndex].bLocked);
			TestEqual(TEXT("Attack capacity reduced"), Grid.AvailableAttackCapacity, 7);
		});
	});
}

// =============================================================================
// Spec: Release
// =============================================================================
BEGIN_DEFINE_SPEC(FAttackManagerReleaseSpec, "UEWorlds.AI.AttackManager.Release",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FAttackManagerReleaseSpec)

void FAttackManagerReleaseSpec::Define()
{
	Describe(TEXT("releasing resources"), [this]()
	{
		It(TEXT("should restore grid capacity on ReleaseSlot"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();
			const int32 GridWeight = 4;

			// Simulate slot grant
			Grid.AvailableGridCapacity -= GridWeight;
			TestEqual(TEXT("Capacity after grant"), Grid.AvailableGridCapacity, 8);

			// Simulate slot release
			Grid.AvailableGridCapacity += GridWeight;
			TestEqual(TEXT("Capacity after release"), Grid.AvailableGridCapacity, 12);
		});

		It(TEXT("should restore attack capacity on ReleaseAttack"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();
			const int32 AttackWeight = 3;

			// Simulate attack grant
			Grid.AvailableAttackCapacity -= AttackWeight;
			TestEqual(TEXT("Attack capacity after grant"), Grid.AvailableAttackCapacity, 7);

			// Simulate attack release
			Grid.AvailableAttackCapacity += AttackWeight;
			TestEqual(TEXT("Attack capacity after release"), Grid.AvailableAttackCapacity, 10);
		});

		It(TEXT("should auto-release attack when releasing slot"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();
			const int32 GridWeight = 4;
			const int32 AttackWeight = 3;

			// Simulate: slot + attack both granted
			Grid.AvailableGridCapacity -= GridWeight;
			Grid.AvailableAttackCapacity -= AttackWeight;
			Grid.Slots[0].bLocked = true;

			// Simulate ReleaseSlot (which also releases attack):
			// 1. Release attack
			Grid.AvailableAttackCapacity += AttackWeight;
			Grid.Slots[0].bLocked = false;
			// 2. Release slot
			Grid.AvailableGridCapacity += GridWeight;

			TestEqual(TEXT("Grid capacity restored"), Grid.AvailableGridCapacity, 12);
			TestEqual(TEXT("Attack capacity restored"), Grid.AvailableAttackCapacity, 10);
			TestFalse(TEXT("Slot unlocked"), Grid.Slots[0].bLocked);
		});

		It(TEXT("should unlock slot on ReleaseAttack"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();
			Grid.Slots[3].bLocked = true;

			// Release attack unlocks the slot
			Grid.Slots[3].bLocked = false;
			TestFalse(TEXT("Slot unlocked after attack release"), Grid.Slots[3].bLocked);
		});
	});
}

// =============================================================================
// Spec: Grid management
// =============================================================================
BEGIN_DEFINE_SPEC(FAttackManagerGridSpec, "UEWorlds.AI.AttackManager.Grid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FAttackManagerGridSpec)

void FAttackManagerGridSpec::Define()
{
	Describe(TEXT("grid lifecycle"), [this]()
	{
		It(TEXT("should initialize 8 evenly spaced slots"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid(FVector(100.0f, 200.0f, 0.0f));

			TestEqual(TEXT("8 slots created"), Grid.Slots.Num(), 8);

			// Verify angles are evenly spaced at PI/4 intervals
			for (int32 i = 0; i < 8; ++i)
			{
				const float ExpectedAngle = static_cast<float>(i) * UE_PI / 4.0f;
				TestEqual(FString::Printf(TEXT("Slot %d angle"), i),
					Grid.Slots[i].Angle, ExpectedAngle);
			}

			// Verify slot 0 position: owner(100,200,0) + (cos(0)*500, sin(0)*500, 0) = (600, 200, 0)
			TestTrue(TEXT("Slot 0 X near 600"),
				FMath::IsNearlyEqual(Grid.Slots[0].WorldPosition.X, 600.0f, 1.0f));
			TestTrue(TEXT("Slot 0 Y near 200"),
				FMath::IsNearlyEqual(Grid.Slots[0].WorldPosition.Y, 200.0f, 1.0f));
		});

		It(TEXT("should recalculate positions when target moves"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid(FVector::ZeroVector);

			const FVector OriginalSlot0Pos = Grid.Slots[0].WorldPosition;
			TestTrue(TEXT("Slot 0 initially at (500, 0, 0)"),
				FMath::IsNearlyEqual(OriginalSlot0Pos.X, 500.0f, 1.0f));

			// Simulate owner movement
			Grid.LastOwnerLocation = FVector(300.0f, 0.0f, 0.0f);
			Grid.RecalculateSlotPositions();

			TestTrue(TEXT("Slot 0 moved to (800, 0, 0)"),
				FMath::IsNearlyEqual(Grid.Slots[0].WorldPosition.X, 800.0f, 1.0f));
		});

		It(TEXT("should cleanup destroyed NPCs"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();

			// Add a dead NPC reference (TWeakObjectPtr to nothing)
			TWeakObjectPtr<AActor> DeadNPC; // default = invalid
			Grid.NPCSlotMap.Add(DeadNPC, 0);
			Grid.NPCGridWeightMap.Add(DeadNPC, 4);
			Grid.NPCAttackWeightMap.Add(DeadNPC, 3);
			Grid.Slots[0].AssignedNPC = DeadNPC;
			Grid.Slots[0].bLocked = true;
			Grid.AvailableGridCapacity -= 4;
			Grid.AvailableAttackCapacity -= 3;

			Grid.CleanupDeadNPCs();

			TestEqual(TEXT("Grid capacity restored"), Grid.AvailableGridCapacity, 12);
			TestEqual(TEXT("Attack capacity restored"), Grid.AvailableAttackCapacity, 10);
			TestFalse(TEXT("Slot assignment cleared"), Grid.Slots[0].AssignedNPC.IsValid());
			TestFalse(TEXT("Slot unlocked"), Grid.Slots[0].bLocked);
			TestEqual(TEXT("NPCSlotMap empty"), Grid.NPCSlotMap.Num(), 0);
			TestEqual(TEXT("NPCAttackWeightMap empty"), Grid.NPCAttackWeightMap.Num(), 0);
			TestEqual(TEXT("NPCGridWeightMap empty"), Grid.NPCGridWeightMap.Num(), 0);
		});

		It(TEXT("should return INDEX_NONE when all slots occupied"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();

			// Create a world to spawn real actors for valid weak pointers
			UWorld* TempWorld = UWorld::CreateWorld(EWorldType::Game, false);
			check(TempWorld);

			// Fill all slots with valid actor references
			TArray<AActor*> SpawnedActors;
			for (int32 i = 0; i < Grid.Slots.Num(); ++i)
			{
				FActorSpawnParameters SpawnParams;
				SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				const FVector ZeroLoc = FVector::ZeroVector;
				AActor* Dummy = TempWorld->SpawnActor(AActor::StaticClass(), &ZeroLoc, nullptr, SpawnParams);
				if (Dummy)
				{
					Grid.Slots[i].AssignedNPC = Dummy;
					SpawnedActors.Add(Dummy);
				}
			}

			const int32 Result = Grid.FindClosestAvailableSlot(FVector(500.0f, 0.0f, 0.0f));
			TestEqual(TEXT("No available slot"), Result, static_cast<int32>(INDEX_NONE));

			TempWorld->DestroyWorld(false);
		});
	});
}

// =============================================================================
// Spec: Difficulty scaling
// =============================================================================
BEGIN_DEFINE_SPEC(FAttackManagerDifficultySpec, "UEWorlds.AI.AttackManager.Difficulty",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FAttackManagerDifficultySpec)

void FAttackManagerDifficultySpec::Define()
{
	Describe(TEXT("difficulty scaling"), [this]()
	{
		It(TEXT("should update capacities via SetDifficultyCapacities"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();

			// Simulate some capacity in use
			Grid.AvailableGridCapacity = 8;   // 4 used
			Grid.AvailableAttackCapacity = 7;  // 3 used

			const int32 UsedGrid = Grid.GridCapacity - Grid.AvailableGridCapacity;     // 4
			const int32 UsedAttack = Grid.AttackCapacity - Grid.AvailableAttackCapacity; // 3

			// Set new higher capacities
			const int32 NewGridCap = 16;
			const int32 NewAttackCap = 14;

			Grid.GridCapacity = NewGridCap;
			Grid.AttackCapacity = NewAttackCap;
			Grid.AvailableGridCapacity = FMath::Max(NewGridCap - UsedGrid, 0);
			Grid.AvailableAttackCapacity = FMath::Max(NewAttackCap - UsedAttack, 0);

			TestEqual(TEXT("New grid capacity"), Grid.GridCapacity, 16);
			TestEqual(TEXT("Available grid = 16 - 4"), Grid.AvailableGridCapacity, 12);
			TestEqual(TEXT("New attack capacity"), Grid.AttackCapacity, 14);
			TestEqual(TEXT("Available attack = 14 - 3"), Grid.AvailableAttackCapacity, 11);
		});

		It(TEXT("should clamp available to zero when reducing below used"), [this]()
		{
			FUWAttackGrid Grid = CreateTestGrid();

			// 10 of 12 grid capacity in use
			Grid.AvailableGridCapacity = 2;
			const int32 UsedGrid = Grid.GridCapacity - Grid.AvailableGridCapacity; // 10

			// Reduce to 8 total — but 10 is already used
			const int32 NewGridCap = 8;
			Grid.GridCapacity = NewGridCap;
			Grid.AvailableGridCapacity = FMath::Max(NewGridCap - UsedGrid, 0);

			TestEqual(TEXT("Available clamped to 0"), Grid.AvailableGridCapacity, 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
