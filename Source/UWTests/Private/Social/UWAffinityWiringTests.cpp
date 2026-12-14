// Copyright NALWorlds Team. All Rights Reserved.
//
// Wave D3 (2026-09-08): NPC affinity was a complete implementation that nothing
// used. UUWAffinityComponent was never created by anything, DecayInactivePlayers
// was never called, SaveState/LoadState were never reached from the save system,
// and UUWGiftItem::ApplyTo demanded a component the caller had no way to get.
//
// These tests cover the wiring that was missing, not the meter arithmetic that
// already worked: creation, the id registry, aggregate-tick decay, the save
// round trip, the load-before-spawn ordering, and the gift entry point.
// See UWLife/docs/DUPLICATES_AND_OWNERSHIP.md §5.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Actor.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#include "Affinity/UWAffinityComponent.h"
#include "Affinity/UWAffinitySubsystem.h"
#include "Affinity/UWAffinityTypes.h"
#include "Affinity/UWGiftItem.h"

namespace UWAffinityWiringTest
{
	/** A game instance is the only legal outer for a UGameInstanceSubsystem. */
	static UUWAffinitySubsystem* MakeSubsystem()
	{
		UGameInstance* OwningInstance = NewObject<UGameInstance>(GetTransientPackage());
		return NewObject<UUWAffinitySubsystem>(OwningInstance);
	}

	static AActor* SpawnActor(UWorld* World)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<AActor>(SpawnParams);
	}

	/**
	 * A component attached to NPC with an explicit id.
	 *
	 * Built by hand rather than through FindOrCreateFor because BeginPlay does
	 * not run in a world that has not begun play, and these tests want the
	 * registry step to be explicit and observable.
	 */
	static UUWAffinityComponent* AttachComponent(AActor* NPC, FName NPCID)
	{
		UUWAffinityComponent* Component = NewObject<UUWAffinityComponent>(NPC);
		Component->NPCID = NPCID;
		Component->SetupDefaultLevels();
		Component->RegisterComponent();
		return Component;
	}
}

// ---------------------------------------------------------------------------
// 1. Something finally creates the component.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWAffinity_FindOrCreateTest,
	"UEWorlds.Social.Affinity.FindOrCreate",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWAffinity_FindOrCreateTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("TestWorld"), TestWorld);
	if (!TestWorld) { return false; }

	{
		AActor* NPC = UWAffinityWiringTest::SpawnActor(TestWorld);
		TestNotNull(TEXT("NPC"), NPC);

		if (NPC)
		{
			// Before: an NPC carries no relationship meter.
			TestNull(TEXT("FindFor returns null for an NPC that has never had one"),
				UUWAffinitySubsystem::FindFor(NPC));

			UUWAffinityComponent* Created = UUWAffinitySubsystem::FindOrCreateFor(NPC);
			TestNotNull(TEXT("FindOrCreateFor creates a component"), Created);
			TestTrue(TEXT("The component is attached to the NPC"),
				Created && Created->GetOwner() == NPC);

			// Idempotent: a second call must not attach a second meter, or two
			// systems talking to the same NPC would keep two opinions of it.
			UUWAffinityComponent* Again = UUWAffinitySubsystem::FindOrCreateFor(NPC);
			TestTrue(TEXT("A second call returns the same component"), Again == Created);

			TArray<UUWAffinityComponent*> Attached;
			NPC->GetComponents<UUWAffinityComponent>(Attached);
			TestEqual(TEXT("The NPC has exactly one affinity component"), Attached.Num(), 1);

			TestTrue(TEXT("FindFor now finds it"),
				UUWAffinitySubsystem::FindFor(NPC) == Created);

			// With no explicit id the owner's name stands in, so the meter is
			// still addressable and still saveable.
			TestTrue(TEXT("GetNPCID falls back to the owner's name"),
				Created && Created->GetNPCID() == NPC->GetFName());
		}

		// Negative control: a null actor produces null, not a component parented
		// to nothing and not a crash.
		TestNull(TEXT("FindOrCreateFor(null) is null"), UUWAffinitySubsystem::FindOrCreateFor(nullptr));
		TestNull(TEXT("FindFor(null) is null"), UUWAffinitySubsystem::FindFor(nullptr));
	}

	TestWorld->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// 2. The registry answers "which NPC is called X?".
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWAffinity_RegistryTest,
	"UEWorlds.Social.Affinity.Registry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWAffinity_RegistryTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("TestWorld"), TestWorld);
	if (!TestWorld) { return false; }

	{
		UUWAffinitySubsystem* Subsystem = UWAffinityWiringTest::MakeSubsystem();
		AActor* Jane = UWAffinityWiringTest::SpawnActor(TestWorld);
		AActor* Bob  = UWAffinityWiringTest::SpawnActor(TestWorld);
		TestNotNull(TEXT("Subsystem"), Subsystem);
		TestNotNull(TEXT("Jane"), Jane);
		TestNotNull(TEXT("Bob"), Bob);

		if (Subsystem && Jane && Bob)
		{
			TestEqual(TEXT("Nothing is registered to begin with"),
				Subsystem->GetRegisteredNPCIDs().Num(), 0);

			UUWAffinityComponent* JaneMeter =
				UWAffinityWiringTest::AttachComponent(Jane, FName(TEXT("Jane")));
			UUWAffinityComponent* BobMeter =
				UWAffinityWiringTest::AttachComponent(Bob, FName(TEXT("Bob")));

			Subsystem->RegisterComponent(JaneMeter);
			Subsystem->RegisterComponent(BobMeter);

			TestEqual(TEXT("Both NPCs are registered"),
				Subsystem->GetRegisteredNPCIDs().Num(), 2);
			TestTrue(TEXT("Jane resolves to Jane's meter"),
				Subsystem->FindByNPCID(FName(TEXT("Jane"))) == JaneMeter);
			TestTrue(TEXT("Bob resolves to Bob's meter"),
				Subsystem->FindByNPCID(FName(TEXT("Bob"))) == BobMeter);

			// Negative control: an id nobody claims resolves to nothing rather
			// than to whichever meter happens to be first.
			TestNull(TEXT("An unknown id resolves to null"),
				Subsystem->FindByNPCID(FName(TEXT("Nobody"))));

			// Registering twice is safe and does not duplicate the row.
			Subsystem->RegisterComponent(JaneMeter);
			TestEqual(TEXT("Re-registering does not add a second row"),
				Subsystem->GetRegisteredNPCIDs().Num(), 2);

			Subsystem->UnregisterComponent(JaneMeter);
			TestNull(TEXT("Jane is gone after unregistering"),
				Subsystem->FindByNPCID(FName(TEXT("Jane"))));
			TestTrue(TEXT("Bob is untouched"),
				Subsystem->FindByNPCID(FName(TEXT("Bob"))) == BobMeter);
		}
	}

	TestWorld->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// 3. Decay is driven, and only when a designer asked for it.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWAffinity_AggregateTickDecayTest,
	"UEWorlds.Social.Affinity.AggregateTickDecay",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWAffinity_AggregateTickDecayTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("TestWorld"), TestWorld);
	if (!TestWorld) { return false; }

	{
		AActor* NPC    = UWAffinityWiringTest::SpawnActor(TestWorld);
		AActor* Player = UWAffinityWiringTest::SpawnActor(TestWorld);
		TestNotNull(TEXT("NPC"), NPC);
		TestNotNull(TEXT("Player"), Player);

		if (NPC && Player)
		{
			UUWAffinityComponent* Meter =
				UWAffinityWiringTest::AttachComponent(NPC, FName(TEXT("Merchant")));

			Meter->AddAffinity(Player, 40, FName(TEXT("Test")), FText::GetEmpty());
			TestEqual(TEXT("Affinity was granted"), Meter->GetAffinity(Player), 40);

			// The default is no decay at all: every NPC that existed before decay
			// was driven kept its meter forever, and turning that into silent
			// erosion would be a behaviour change nobody asked for.
			TestEqual(TEXT("Decay is off by default"), Meter->DecayRatePerSecond, 0.0f);

			// Open the inactivity gate so the rate gate is the only thing left
			// holding decay back. Without this the assertion below passes even
			// when AggregateTick ignores DecayRatePerSecond entirely — proven by
			// running it against a build that did exactly that.
			Meter->DecayInactivityThreshold = 0.0f;
			for (int32 i = 0; i < 10; ++i)
			{
				Meter->AggregateTick(1.0f);
			}
			TestEqual(TEXT("An unconfigured NPC does not forget the player"),
				Meter->GetAffinity(Player), 40);

			// Opt in, and the same tick now erodes the meter.
			Meter->DecayRatePerSecond = 2.0f;
			Meter->AggregateTick(1.0f);
			TestEqual(TEXT("One tick of decay costs the configured amount"),
				Meter->GetAffinity(Player), 38);

			for (int32 i = 0; i < 4; ++i)
			{
				Meter->AggregateTick(1.0f);
			}
			TestEqual(TEXT("Decay keeps applying while the player stays away"),
				Meter->GetAffinity(Player), 30);

			// Negative control on the threshold: an NPC whose player has just
			// interacted must not decay. World time is 0 here, so a threshold in
			// the future is what "recently seen" looks like.
			Meter->DecayInactivityThreshold = 60.0f;
			const int32 Before = Meter->GetAffinity(Player);
			for (int32 i = 0; i < 10; ++i)
			{
				Meter->AggregateTick(1.0f);
			}
			TestEqual(TEXT("A recent interaction suppresses decay"),
				Meter->GetAffinity(Player), Before);
		}
	}

	TestWorld->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// 4. The meter survives a save and a load.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWAffinity_SaveRoundTripTest,
	"UEWorlds.Social.Affinity.SaveRoundTrip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWAffinity_SaveRoundTripTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("TestWorld"), TestWorld);
	if (!TestWorld) { return false; }

	{
		AActor* NPC    = UWAffinityWiringTest::SpawnActor(TestWorld);
		AActor* Player = UWAffinityWiringTest::SpawnActor(TestWorld);

		UUWAffinitySubsystem* Saving = UWAffinityWiringTest::MakeSubsystem();
		TestNotNull(TEXT("Saving subsystem"), Saving);

		TArray<uint8> Bytes;
		FString PlayerKeyProbe;

		if (NPC && Player && Saving)
		{
			TestTrue(TEXT("The save key is stable"),
				Saving->GetSaveKey() == FName(TEXT("Affinity")));

			UUWAffinityComponent* Meter =
				UWAffinityWiringTest::AttachComponent(NPC, FName(TEXT("Jane")));
			Saving->RegisterComponent(Meter);

			Meter->AddAffinity(Player, 55, FName(TEXT("UW.Affinity.Action.GaveGift")),
				FText::FromString(TEXT("Gave a rose")));
			TestEqual(TEXT("Affinity before saving"), Meter->GetAffinity(Player), 55);

			const TArray<FUWAffinitySaveEntry> Snapshot = Meter->SaveState();
			TestEqual(TEXT("One player row exists"), Snapshot.Num(), 1);
			if (Snapshot.Num() == 1)
			{
				PlayerKeyProbe = Snapshot[0].PlayerKey;
				TestEqual(TEXT("History was recorded"), Snapshot[0].History.Num(), 1);
			}

			FMemoryWriter Writer(Bytes);
			Saving->WriteSaveData(Writer);
			TestTrue(TEXT("Something was written"), Bytes.Num() > 0);
		}

		// A fresh session: a new subsystem, a new NPC, a new component.
		{
			UUWAffinitySubsystem* Loading = UWAffinityWiringTest::MakeSubsystem();
			AActor* NewNPC = UWAffinityWiringTest::SpawnActor(TestWorld);
			TestNotNull(TEXT("Loading subsystem"), Loading);
			TestNotNull(TEXT("NewNPC"), NewNPC);

			if (Loading && NewNPC && Bytes.Num() > 0)
			{
				UUWAffinityComponent* NewMeter =
					UWAffinityWiringTest::AttachComponent(NewNPC, FName(TEXT("Jane")));
				Loading->RegisterComponent(NewMeter);
				TestEqual(TEXT("A fresh meter starts empty"), NewMeter->SaveState().Num(), 0);

				FMemoryReader Reader(Bytes);
				Loading->ReadSaveData(Reader);

				const TArray<FUWAffinitySaveEntry> Restored = NewMeter->SaveState();
				TestEqual(TEXT("The player row came back"), Restored.Num(), 1);
				if (Restored.Num() == 1)
				{
					TestEqual(TEXT("The value came back"), Restored[0].Value, 55);
					TestEqual(TEXT("The player key came back"), Restored[0].PlayerKey, PlayerKeyProbe);
					TestEqual(TEXT("The history came back"), Restored[0].History.Num(), 1);
					if (Restored[0].History.Num() == 1)
					{
						TestEqual(TEXT("The history text came back"),
							Restored[0].History[0].Description.ToString(),
							FString(TEXT("Gave a rose")));
						TestEqual(TEXT("The history delta came back"),
							Restored[0].History[0].ValueDelta, 55);
					}
				}
			}
		}

		// Negative control: a buffer that is not ours must restore nothing rather
		// than read a value out of unrelated bytes. Without this the round trip
		// above could be passing on a reader that ignores its input entirely.
		{
			UUWAffinitySubsystem* Garbage = UWAffinityWiringTest::MakeSubsystem();
			AActor* GarbageNPC = UWAffinityWiringTest::SpawnActor(TestWorld);
			if (Garbage && GarbageNPC)
			{
				UUWAffinityComponent* Meter =
					UWAffinityWiringTest::AttachComponent(GarbageNPC, FName(TEXT("Jane")));
				Garbage->RegisterComponent(Meter);

				TArray<uint8> Wrong;
				FMemoryWriter Writer(Wrong);
				int32 WrongVersion = 99;
				Writer << WrongVersion;

				FMemoryReader Reader(Wrong);
				Garbage->ReadSaveData(Reader);
				TestEqual(TEXT("A foreign save restores nothing"), Meter->SaveState().Num(), 0);
			}
		}
	}

	TestWorld->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// 5. Load order: the save arrives before the NPC does.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWAffinity_LoadBeforeSpawnTest,
	"UEWorlds.Social.Affinity.LoadBeforeSpawn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWAffinity_LoadBeforeSpawnTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("TestWorld"), TestWorld);
	if (!TestWorld) { return false; }

	{
		TArray<uint8> Bytes;

		// Write a save with one NPC in it.
		{
			UUWAffinitySubsystem* Saving = UWAffinityWiringTest::MakeSubsystem();
			AActor* NPC    = UWAffinityWiringTest::SpawnActor(TestWorld);
			AActor* Player = UWAffinityWiringTest::SpawnActor(TestWorld);
			if (Saving && NPC && Player)
			{
				UUWAffinityComponent* Meter =
					UWAffinityWiringTest::AttachComponent(NPC, FName(TEXT("Hermit")));
				Saving->RegisterComponent(Meter);
				Meter->AddAffinity(Player, 70, FName(TEXT("Test")), FText::GetEmpty());

				FMemoryWriter Writer(Bytes);
				Saving->WriteSaveData(Writer);
			}
		}

		// Read it back with no NPCs present at all — the normal case, since a
		// save is restored before the level's actors exist.
		UUWAffinitySubsystem* Loading = UWAffinityWiringTest::MakeSubsystem();
		TestNotNull(TEXT("Loading subsystem"), Loading);

		if (Loading && Bytes.Num() > 0)
		{
			FMemoryReader Reader(Bytes);
			Loading->ReadSaveData(Reader);

			TestEqual(TEXT("No NPC is registered yet"),
				Loading->GetRegisteredNPCIDs().Num(), 0);
			TestNull(TEXT("And the id resolves to nothing yet"),
				Loading->FindByNPCID(FName(TEXT("Hermit"))));

			// Now the NPC spawns. Registering is what hands the state over.
			AActor* LateNPC = UWAffinityWiringTest::SpawnActor(TestWorld);
			UUWAffinityComponent* LateMeter =
				UWAffinityWiringTest::AttachComponent(LateNPC, FName(TEXT("Hermit")));
			TestEqual(TEXT("The late meter is empty before registering"),
				LateMeter->SaveState().Num(), 0);

			Loading->RegisterComponent(LateMeter);

			const TArray<FUWAffinitySaveEntry> Restored = LateMeter->SaveState();
			TestEqual(TEXT("Registering delivered the held state"), Restored.Num(), 1);
			if (Restored.Num() == 1)
			{
				TestEqual(TEXT("With the saved value"), Restored[0].Value, 70);
			}

			// Negative control: an NPC the save never mentioned gets nothing, so
			// the delivery above is keyed on the id and not handed to whoever
			// registers first.
			AActor* StrangerNPC = UWAffinityWiringTest::SpawnActor(TestWorld);
			UUWAffinityComponent* StrangerMeter =
				UWAffinityWiringTest::AttachComponent(StrangerNPC, FName(TEXT("Stranger")));
			Loading->RegisterComponent(StrangerMeter);
			TestEqual(TEXT("An NPC absent from the save stays empty"),
				StrangerMeter->SaveState().Num(), 0);
		}
	}

	TestWorld->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// 6. Streaming out and back in does not cost the relationship.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWAffinity_RestreamTest,
	"UEWorlds.Social.Affinity.Restream",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWAffinity_RestreamTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("TestWorld"), TestWorld);
	if (!TestWorld) { return false; }

	{
		UUWAffinitySubsystem* Subsystem = UWAffinityWiringTest::MakeSubsystem();
		AActor* NPC    = UWAffinityWiringTest::SpawnActor(TestWorld);
		AActor* Player = UWAffinityWiringTest::SpawnActor(TestWorld);

		if (Subsystem && NPC && Player)
		{
			UUWAffinityComponent* Meter =
				UWAffinityWiringTest::AttachComponent(NPC, FName(TEXT("Guard")));
			Subsystem->RegisterComponent(Meter);
			Meter->AddAffinity(Player, 25, FName(TEXT("Test")), FText::GetEmpty());

			// The NPC is unloaded.
			Subsystem->UnregisterComponent(Meter);
			TestNull(TEXT("The meter is no longer reachable"),
				Subsystem->FindByNPCID(FName(TEXT("Guard"))));

			// And comes back as a fresh component on a fresh actor.
			AActor* Restreamed = UWAffinityWiringTest::SpawnActor(TestWorld);
			UUWAffinityComponent* NewMeter =
				UWAffinityWiringTest::AttachComponent(Restreamed, FName(TEXT("Guard")));
			TestEqual(TEXT("The new meter starts empty"), NewMeter->SaveState().Num(), 0);

			Subsystem->RegisterComponent(NewMeter);
			const TArray<FUWAffinitySaveEntry> Restored = NewMeter->SaveState();
			TestEqual(TEXT("The relationship came back"), Restored.Num(), 1);
			if (Restored.Num() == 1)
			{
				TestEqual(TEXT("With the same value"), Restored[0].Value, 25);
			}
		}
	}

	TestWorld->DestroyWorld(false);
	return true;
}

// ---------------------------------------------------------------------------
// 7. A gift can be given without the caller knowing the component or the id.
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FUWAffinity_GiftGiveToTest,
	"UEWorlds.Social.Affinity.GiftGiveTo",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWAffinity_GiftGiveToTest::RunTest(const FString& Parameters)
{
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false);
	TestNotNull(TEXT("TestWorld"), TestWorld);
	if (!TestWorld) { return false; }

	{
		AActor* Jane   = UWAffinityWiringTest::SpawnActor(TestWorld);
		AActor* Bob    = UWAffinityWiringTest::SpawnActor(TestWorld);
		AActor* Player = UWAffinityWiringTest::SpawnActor(TestWorld);

		UUWGiftItem* Rose = NewObject<UUWGiftItem>(GetTransientPackage());
		Rose->ItemID = FName(TEXT("Rose"));
		Rose->DisplayName = FText::FromString(TEXT("a rose"));
		Rose->DefaultAffinityDelta = 1;
		Rose->NPCAffinityModifiers.Add(FName(TEXT("Jane")), 10);
		Rose->NPCAffinityModifiers.Add(FName(TEXT("Bob")), -5);

		if (Jane && Bob && Player)
		{
			// Jane already has a meter with a name of her own.
			UUWAffinityComponent* JaneMeter =
				UWAffinityWiringTest::AttachComponent(Jane, FName(TEXT("Jane")));

			TestTrue(TEXT("Jane accepts the rose"), Rose->GiveTo(Jane, Player));
			TestEqual(TEXT("Jane liked it"), JaneMeter->GetAffinity(Player), 10);

			const TArray<FUWAffinityHistory> History = JaneMeter->GetAffinityHistory(Player);
			TestEqual(TEXT("The gift was recorded"), History.Num(), 1);
			if (History.Num() == 1)
			{
				TestEqual(TEXT("With the display name in the description"),
					History[0].Description.ToString(), FString(TEXT("Gave a rose")));
			}

			// Bob has no meter at all. GiveTo has to make one — this is the whole
			// point of the entry point: gameplay does not have to know.
			TestNull(TEXT("Bob has no meter to start with"),
				UUWAffinitySubsystem::FindFor(Bob));

			// Bob's id is his actor name, which is not in the reaction table, so
			// he reacts with the default rather than with the -5 meant for "Bob".
			// Set the id explicitly, the way a placed NPC would.
			UUWAffinityComponent* BobMeter = UUWAffinitySubsystem::FindOrCreateFor(Bob);
			BobMeter->NPCID = FName(TEXT("Bob"));
			BobMeter->SetupDefaultLevels();
			BobMeter->DefaultMinValue = -100;

			TestTrue(TEXT("Bob reacts to the rose"), Rose->GiveTo(Bob, Player));
			TestEqual(TEXT("Bob disliked it"), BobMeter->GetAffinity(Player), -5);

			// Negative control 1: a gift worth nothing changes nothing and says so.
			UUWGiftItem* Pebble = NewObject<UUWGiftItem>(GetTransientPackage());
			Pebble->ItemID = FName(TEXT("Pebble"));
			Pebble->DefaultAffinityDelta = 0;
			TestFalse(TEXT("A gift with no reaction is refused"), Pebble->GiveTo(Jane, Player));
			TestEqual(TEXT("And Jane's meter is unchanged"),
				JaneMeter->GetAffinity(Player), 10);

			// Negative control 2: no NPC and no player mean no crash and no change.
			TestFalse(TEXT("Giving to nobody fails"), Rose->GiveTo(nullptr, Player));
			TestFalse(TEXT("Giving from nobody fails"), Rose->GiveTo(Jane, nullptr));
			TestEqual(TEXT("Jane's meter is still unchanged"),
				JaneMeter->GetAffinity(Player), 10);
		}
	}

	TestWorld->DestroyWorld(false);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
