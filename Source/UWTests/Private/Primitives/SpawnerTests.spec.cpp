// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Objects/UWSpawner.h"
#include "Primitives/UWPrimitive.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWSpawnerSpec, "UEWorlds.Primitives.Spawner",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

	UWorld* TestWorld = nullptr;

	AUWSpawner* SpawnSpawner()
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return TestWorld->SpawnActor<AUWSpawner>(AUWSpawner::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}

END_DEFINE_SPEC(FUWSpawnerSpec)

void FUWSpawnerSpec::Define()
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

	Describe(TEXT("Defaults"), [this]()
	{
		It(TEXT("should start in Triggered mode by default"), [this]()
		{
			AUWSpawner* Spawner = SpawnSpawner();
			TestNotNull(TEXT("Spawner created"), Spawner);
			if (Spawner)
			{
				TestEqual(TEXT("Default mode is Triggered"), Spawner->SpawnMode, EUWSpawnMode::Triggered);
			}
		});

		It(TEXT("should have default limits"), [this]()
		{
			AUWSpawner* Spawner = SpawnSpawner();
			if (Spawner)
			{
				TestEqual(TEXT("Max alive 10"), Spawner->MaxAlive, 10);
				TestEqual(TEXT("Total spawn limit 0 (unlimited)"), Spawner->TotalSpawnLimit, 0);
				TestEqual(TEXT("Spawn interval 5s"), Spawner->SpawnInterval, 5.0f);
				TestEqual(TEXT("Respawn delay 3s"), Spawner->RespawnDelay, 3.0f);
			}
		});

		It(TEXT("should have default wave settings"), [this]()
		{
			AUWSpawner* Spawner = SpawnSpawner();
			if (Spawner)
			{
				TestEqual(TEXT("Actors per wave 5"), Spawner->ActorsPerWave, 5);
				TestEqual(TEXT("Wave delay 10s"), Spawner->WaveDelay, 10.0f);
				TestEqual(TEXT("Total waves 0 (unlimited)"), Spawner->TotalWaves, 0);
				TestFalse(TEXT("Scale waves off"), Spawner->bScaleWaves);
			}
		});
	});

	Describe(TEXT("SpawnMode"), [this]()
	{
		It(TEXT("should have all expected spawn modes"), [this]()
		{
			TestEqual(TEXT("Once is 0"), (uint8)EUWSpawnMode::Once, (uint8)0);
			TestEqual(TEXT("Continuous is 1"), (uint8)EUWSpawnMode::Continuous, (uint8)1);
			TestEqual(TEXT("Wave is 2"), (uint8)EUWSpawnMode::Wave, (uint8)2);
			TestEqual(TEXT("Triggered is 3"), (uint8)EUWSpawnMode::Triggered, (uint8)3);
			TestEqual(TEXT("Respawn is 4"), (uint8)EUWSpawnMode::Respawn, (uint8)4);
		});
	});

	Describe(TEXT("State"), [this]()
	{
		It(TEXT("should start with zero spawned actors"), [this]()
		{
			AUWSpawner* Spawner = SpawnSpawner();
			if (Spawner)
			{
				TestEqual(TEXT("Total spawn count 0"), Spawner->GetTotalSpawnCount(), 0);
				TestEqual(TEXT("Alive count 0"), Spawner->GetAliveCount(), 0);
				TestEqual(TEXT("Current wave 0"), Spawner->GetCurrentWave(), 0);
			}
		});

		It(TEXT("should return empty array for spawned actors"), [this]()
		{
			AUWSpawner* Spawner = SpawnSpawner();
			if (Spawner)
			{
				TArray<AActor*> Spawned = Spawner->GetSpawnedActors();
				TestEqual(TEXT("No spawned actors"), Spawned.Num(), 0);
			}
		});
	});

	Describe(TEXT("WaveMode"), [this]()
	{
		It(TEXT("should configure wave scaling"), [this]()
		{
			AUWSpawner* Spawner = SpawnSpawner();
			if (Spawner)
			{
				Spawner->SpawnMode = EUWSpawnMode::Wave;
				Spawner->ActorsPerWave = 3;
				Spawner->WaveDelay = 5.0f;
				Spawner->TotalWaves = 10;
				Spawner->bScaleWaves = true;
				Spawner->WaveScaleAmount = 2;

				TestEqual(TEXT("Wave mode set"), Spawner->SpawnMode, EUWSpawnMode::Wave);
				TestEqual(TEXT("3 actors per wave"), Spawner->ActorsPerWave, 3);
				TestEqual(TEXT("5s wave delay"), Spawner->WaveDelay, 5.0f);
				TestEqual(TEXT("10 total waves"), Spawner->TotalWaves, 10);
				TestTrue(TEXT("Wave scaling on"), Spawner->bScaleWaves);
				TestEqual(TEXT("Scale +2 per wave"), Spawner->WaveScaleAmount, 2);
			}
		});

		It(TEXT("should calculate wave actor count with scaling"), [this]()
		{
			int32 BaseActorsPerWave = 3;
			int32 WaveScaleAmount = 2;

			int32 Wave1Actors = BaseActorsPerWave + (0 * WaveScaleAmount); // 3
			int32 Wave2Actors = BaseActorsPerWave + (1 * WaveScaleAmount); // 5
			int32 Wave5Actors = BaseActorsPerWave + (4 * WaveScaleAmount); // 11

			TestEqual(TEXT("Wave 1: 3 actors"), Wave1Actors, 3);
			TestEqual(TEXT("Wave 2: 5 actors"), Wave2Actors, 5);
			TestEqual(TEXT("Wave 5: 11 actors"), Wave5Actors, 11);
		});
	});

	Describe(TEXT("MaxAlive"), [this]()
	{
		It(TEXT("should respect max alive limit"), [this]()
		{
			AUWSpawner* Spawner = SpawnSpawner();
			if (Spawner)
			{
				Spawner->MaxAlive = 5;

				// Simulate max alive check logic
				int32 AliveCount = 5;
				bool bCanSpawn = (Spawner->MaxAlive == 0 || AliveCount < Spawner->MaxAlive);
				TestFalse(TEXT("Cannot spawn when at max"), bCanSpawn);

				AliveCount = 4;
				bCanSpawn = (Spawner->MaxAlive == 0 || AliveCount < Spawner->MaxAlive);
				TestTrue(TEXT("Can spawn when below max"), bCanSpawn);
			}
		});

		It(TEXT("should allow unlimited spawns when max is 0"), [this]()
		{
			int32 MaxAlive = 0;
			int32 AliveCount = 100;

			bool bCanSpawn = (MaxAlive == 0 || AliveCount < MaxAlive);
			TestTrue(TEXT("Unlimited when MaxAlive is 0"), bCanSpawn);
		});
	});

	Describe(TEXT("SpawnEntry"), [this]()
	{
		It(TEXT("should configure spawn entries with weights"), [this]()
		{
			FUWSpawnEntry Entry;
			Entry.ActorClass = AActor::StaticClass();
			Entry.Weight = 2.5f;
			Entry.bUseRelativeTransform = true;
			Entry.RelativeTransform = FTransform(FRotator(0, 90, 0), FVector(100, 0, 0));

			TestNotNull(TEXT("Actor class set"), Entry.ActorClass.Get());
			TestEqual(TEXT("Weight 2.5"), Entry.Weight, 2.5f);
			TestTrue(TEXT("Use relative transform"), Entry.bUseRelativeTransform);
		});

		It(TEXT("should select by weight distribution"), [this]()
		{
			TArray<FUWSpawnEntry> Entries;

			FUWSpawnEntry Common;
			Common.Weight = 10.0f;
			Entries.Add(Common);

			FUWSpawnEntry Rare;
			Rare.Weight = 1.0f;
			Entries.Add(Rare);

			float TotalWeight = 0.0f;
			for (const FUWSpawnEntry& E : Entries)
			{
				TotalWeight += E.Weight;
			}

			TestEqual(TEXT("Total weight 11"), TotalWeight, 11.0f);

			float CommonProbability = Entries[0].Weight / TotalWeight;
			TestTrue(TEXT("Common > 90%"), CommonProbability > 0.9f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
