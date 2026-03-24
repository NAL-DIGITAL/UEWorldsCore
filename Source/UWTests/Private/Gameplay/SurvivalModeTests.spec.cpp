// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "GameModes/UWSurvivalTypes.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWSurvivalModeSpec, "UEWorlds.Gameplay.Survival",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWSurvivalModeSpec)

void FUWSurvivalModeSpec::Define()
{
	Describe(TEXT("FUWEnemySpawnEntry"), [this]()
	{
		It(TEXT("should have sensible defaults"), [this]()
		{
			FUWEnemySpawnEntry Entry;
			TestEqual(TEXT("Default count is 1"), Entry.Count, 1);
			TestEqual(TEXT("Default spawn cost is 10"), Entry.SpawnCost, 10);
			TestEqual(TEXT("Default spawn delay is 0.5"), Entry.SpawnDelay, 0.5f);
			TestEqual(TEXT("Default min wave is 1"), Entry.MinWave, 1);
			TestEqual(TEXT("Default selection weight is 1.0"), Entry.SelectionWeight, 1.0f);
			TestFalse(TEXT("Default enemy type tag is invalid"), Entry.EnemyTypeTag.IsValid());
		});

		It(TEXT("should configure enemy types with tags"), [this]()
		{
			FUWEnemySpawnEntry BossEntry;
			BossEntry.Count = 1;
			BossEntry.SpawnCost = 100;
			BossEntry.MinWave = 5;
			BossEntry.SelectionWeight = 0.1f;

			TestEqual(TEXT("Boss has cost 100"), BossEntry.SpawnCost, 100);
			TestEqual(TEXT("Boss needs wave 5+"), BossEntry.MinWave, 5);
		});
	});

	Describe(TEXT("FUWWaveDifficultyMultipliers"), [this]()
	{
		It(TEXT("should default to 1.0 (no scaling)"), [this]()
		{
			FUWWaveDifficultyMultipliers Mult;
			TestEqual(TEXT("Health multiplier 1.0"), Mult.HealthMultiplier, 1.0f);
			TestEqual(TEXT("Damage multiplier 1.0"), Mult.DamageMultiplier, 1.0f);
			TestEqual(TEXT("Speed multiplier 1.0"), Mult.SpeedMultiplier, 1.0f);
			TestEqual(TEXT("Count multiplier 1.0"), Mult.CountMultiplier, 1.0f);
		});

		It(TEXT("should calculate difficulty scaling per wave"), [this]()
		{
			// Simulate wave 5 with 10% scaling per wave
			float PerWaveScaling = 0.10f;
			int32 WaveNumber = 5;

			FUWWaveDifficultyMultipliers Mult;
			Mult.HealthMultiplier = 1.0f + (WaveNumber * PerWaveScaling);
			Mult.DamageMultiplier = 1.0f + (WaveNumber * PerWaveScaling * 0.5f);
			Mult.SpeedMultiplier = 1.0f + (WaveNumber * PerWaveScaling * 0.25f);
			Mult.CountMultiplier = 1.0f + (WaveNumber * PerWaveScaling * 0.5f);

			TestEqual(TEXT("Wave 5 health: 1.5x"), Mult.HealthMultiplier, 1.5f);
			TestEqual(TEXT("Wave 5 damage: 1.25x"), Mult.DamageMultiplier, 1.25f);
			TestTrue(TEXT("Wave 5 speed > 1.0"), Mult.SpeedMultiplier > 1.0f);
		});
	});

	Describe(TEXT("FUWWaveDefinition"), [this]()
	{
		It(TEXT("should detect predefined waves"), [this]()
		{
			FUWWaveDefinition Wave;

			FUWEnemySpawnEntry Entry;
			Entry.Count = 5;
			Wave.Enemies.Add(Entry);

			TestTrue(TEXT("Wave with enemies is predefined"), Wave.IsPredefined());
		});

		It(TEXT("should detect procedural waves"), [this]()
		{
			FUWWaveDefinition Wave;
			Wave.WaveBudget = 100;

			TestFalse(TEXT("Wave with budget but no enemies is procedural"), Wave.IsPredefined());
			TestEqual(TEXT("Budget is 100"), Wave.WaveBudget, 100);
		});

		It(TEXT("should configure boss waves"), [this]()
		{
			FUWWaveDefinition Wave;
			Wave.bBossWave = true;
			Wave.RestDuration = 20.0f;
			Wave.WaveDisplayName = FText::FromString(TEXT("Boss: Dark Dragon"));

			TestTrue(TEXT("Is boss wave"), Wave.bBossWave);
			TestEqual(TEXT("Rest duration 20s"), Wave.RestDuration, 20.0f);
		});

		It(TEXT("should support difficulty override"), [this]()
		{
			FUWWaveDefinition Wave;
			Wave.bUseDifficultyOverride = true;
			Wave.DifficultyOverride.HealthMultiplier = 3.0f;
			Wave.DifficultyOverride.DamageMultiplier = 2.0f;

			TestTrue(TEXT("Using difficulty override"), Wave.bUseDifficultyOverride);
			TestEqual(TEXT("Override health 3x"), Wave.DifficultyOverride.HealthMultiplier, 3.0f);
		});
	});

	Describe(TEXT("FUWWaveResult"), [this]()
	{
		It(TEXT("should track wave completion stats"), [this]()
		{
			FUWWaveResult Result;
			Result.WaveNumber = 3;
			Result.TotalEnemiesSpawned = 15;
			Result.ClearTime = 45.5f;
			Result.PlayerDeaths = 1;
			Result.bWasBossWave = false;
			Result.ScoreEarned = 1500;

			TestEqual(TEXT("Wave 3"), Result.WaveNumber, 3);
			TestEqual(TEXT("15 enemies spawned"), Result.TotalEnemiesSpawned, 15);
			TestEqual(TEXT("Cleared in 45.5s"), Result.ClearTime, 45.5f);
			TestEqual(TEXT("1 player death"), Result.PlayerDeaths, 1);
			TestFalse(TEXT("Not a boss wave"), Result.bWasBossWave);
			TestEqual(TEXT("Score earned 1500"), Result.ScoreEarned, 1500);
		});
	});

	Describe(TEXT("EUWSurvivalWaveState"), [this]()
	{
		It(TEXT("should have all expected states"), [this]()
		{
			TestEqual(TEXT("Idle is 0"), (uint8)EUWSurvivalWaveState::Idle, (uint8)0);
			TestEqual(TEXT("Active is 1"), (uint8)EUWSurvivalWaveState::Active, (uint8)1);
			TestEqual(TEXT("Rest is 2"), (uint8)EUWSurvivalWaveState::Rest, (uint8)2);
			TestEqual(TEXT("Complete is 3"), (uint8)EUWSurvivalWaveState::Complete, (uint8)3);
			TestEqual(TEXT("Defeat is 4"), (uint8)EUWSurvivalWaveState::Defeat, (uint8)4);
		});
	});

	Describe(TEXT("ProceduralWaveBudget"), [this]()
	{
		It(TEXT("should fill wave from budget using spawn costs"), [this]()
		{
			int32 Budget = 100;

			TArray<FUWEnemySpawnEntry> Pool;

			FUWEnemySpawnEntry Grunt;
			Grunt.SpawnCost = 10;
			Grunt.Count = 1;
			Pool.Add(Grunt);

			FUWEnemySpawnEntry Elite;
			Elite.SpawnCost = 25;
			Elite.Count = 1;
			Pool.Add(Elite);

			// Greedy fill
			int32 RemainingBudget = Budget;
			int32 TotalSpawned = 0;

			while (RemainingBudget >= Pool[0].SpawnCost)
			{
				// Always pick the cheapest for testing
				RemainingBudget -= Pool[0].SpawnCost;
				TotalSpawned++;
			}

			TestEqual(TEXT("Budget filled with 10 grunts"), TotalSpawned, 10);
			TestEqual(TEXT("Budget fully used"), RemainingBudget, 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
