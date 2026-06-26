// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "UWSimulationTypes.h"
#include "UWContagionComponent.h"
#include "UWContagionSubsystem.h"

#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWContagionTestHelpers
{
	static FGameplayTag InfluenzaTag()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Contagion.Disease.Influenza")), /*ErrorIfNotFound=*/false);
	}

	static FGameplayTag PlagueTag()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Contagion.Disease.Plague")), /*ErrorIfNotFound=*/false);
	}

	static FGameplayTag RumorTag()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Contagion.Rumor")), /*ErrorIfNotFound=*/false);
	}
}

BEGIN_DEFINE_SPEC(FUWContagionSpec, "UEWorlds.Simulation.Contagion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FUWContagionSpec)

void FUWContagionSpec::Define()
{
	Describe(TEXT("FUWContagionDef defaults"), [this]()
	{
		It(TEXT("should expose sane default propagation values"), [this]()
		{
			FUWContagionDef Def;
			TestEqual(TEXT("InitialStrength defaults to 1"), Def.InitialStrength, 1.0f);
			TestEqual(TEXT("DecayPerHour defaults to 0.05"), Def.DecayPerHour, 0.05f);
			TestEqual(TEXT("TransmissionRadiusCm defaults to 200"), Def.TransmissionRadiusCm, 200.0f);
			TestEqual(TEXT("TransmissionProbabilityPerTick defaults to 0.1"),
				Def.TransmissionProbabilityPerTick, 0.1f);
			TestEqual(TEXT("ResistanceMultiplier defaults to 0.1"), Def.ResistanceMultiplier, 0.1f);
			TestFalse(TEXT("bSpreadThroughSocial defaults to false"), Def.bSpreadThroughSocial);
		});
	});

	Describe(TEXT("UUWContagionComponent state"), [this]()
	{
		It(TEXT("should start empty"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			TestNotNull(TEXT("Component created"), Comp);

			TestEqual(TEXT("No carried payloads on construction"),
				Comp->GetCarriedPayloads().Num(), 0);
			TestFalse(TEXT("IsCarrying returns false for unseen tag"),
				Comp->IsCarrying(UWContagionTestHelpers::InfluenzaTag()));
		});

		It(TEXT("should add a payload via Infect"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();
			const FGameplayTag Content = FGameplayTag(); // empty content is allowed

			Comp->Infect(Payload, Content, 1.0f);

			TestTrue(TEXT("IsCarrying returns true after Infect"), Comp->IsCarrying(Payload));
			TestEqual(TEXT("One payload present"), Comp->GetCarriedPayloads().Num(), 1);

			const FUWCarriedPayload& Entry = Comp->GetCarriedPayloads()[0];
			TestEqual(TEXT("Payload tag stored"), Entry.PayloadTag, Payload);
			TestEqual(TEXT("Strength stored"), Entry.Strength, 1.0f);
		});

		It(TEXT("should not add payload when strength is zero or negative"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();

			Comp->Infect(Payload, FGameplayTag(), 0.0f);
			TestFalse(TEXT("Zero-strength infect is rejected"), Comp->IsCarrying(Payload));

			Comp->Infect(Payload, FGameplayTag(), -1.0f);
			TestFalse(TEXT("Negative-strength infect is rejected"), Comp->IsCarrying(Payload));

			TestEqual(TEXT("No payloads stored"), Comp->GetCarriedPayloads().Num(), 0);
		});

		It(TEXT("should remove payload on Cure"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();

			Comp->Infect(Payload, FGameplayTag(), 0.8f);
			TestTrue(TEXT("Carrying before cure"), Comp->IsCarrying(Payload));

			Comp->Cure(Payload);
			TestFalse(TEXT("Not carrying after cure"), Comp->IsCarrying(Payload));
			TestEqual(TEXT("No payloads remain"), Comp->GetCarriedPayloads().Num(), 0);
		});

		It(TEXT("should track multiple distinct payloads"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag FluTag = UWContagionTestHelpers::InfluenzaTag();
			const FGameplayTag RumorTag = UWContagionTestHelpers::RumorTag();

			Comp->Infect(FluTag, FGameplayTag(), 1.0f);
			Comp->Infect(RumorTag, FGameplayTag(), 0.5f);

			TestEqual(TEXT("Two distinct payloads tracked"),
				Comp->GetCarriedPayloads().Num(), 2);
			TestTrue(TEXT("Flu carried"), Comp->IsCarrying(FluTag));
			TestTrue(TEXT("Rumor carried"), Comp->IsCarrying(RumorTag));
		});

		It(TEXT("should refresh existing payload with stronger strength"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();

			Comp->Infect(Payload, FGameplayTag(), 0.4f);
			Comp->Infect(Payload, FGameplayTag(), 0.9f);

			TestEqual(TEXT("Still single payload entry"), Comp->GetCarriedPayloads().Num(), 1);
			TestEqual(TEXT("Strength taken as max"),
				Comp->GetCarriedPayloads()[0].Strength, 0.9f);
		});
	});

	Describe(TEXT("UUWContagionComponent::ApplyDecay"), [this]()
	{
		It(TEXT("should leave strength unchanged when hours <= 0"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();
			Comp->Infect(Payload, FGameplayTag(), 1.0f);

			Comp->ApplyDecay(0.f);

			TestEqual(TEXT("Still carrying"), Comp->GetCarriedPayloads().Num(), 1);
			TestEqual(TEXT("Strength preserved"),
				Comp->GetCarriedPayloads()[0].Strength, 1.0f);
		});

		It(TEXT("should remove payload after enough decay hours (fallback 0.05/hr)"), [this]()
		{
			// With no UWContagionSubsystem (no world) ApplyDecay uses the 0.05/hour
			// fallback. After 25 hours strength 1.0 -> -0.25 → entry removed.
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::InfluenzaTag();
			Comp->Infect(Payload, FGameplayTag(), 1.0f);

			Comp->ApplyDecay(25.0f);

			TestFalse(TEXT("Payload pruned after full decay"), Comp->IsCarrying(Payload));
			TestEqual(TEXT("List empty"), Comp->GetCarriedPayloads().Num(), 0);
		});

		It(TEXT("should reduce but retain payload when only partially decayed"), [this]()
		{
			UUWContagionComponent* Comp = NewObject<UUWContagionComponent>();
			const FGameplayTag Payload = UWContagionTestHelpers::PlagueTag();
			Comp->Infect(Payload, FGameplayTag(), 1.0f);

			// 10 hours @ 0.05/hr = 0.5 decrement. Strength becomes 0.5, payload kept.
			Comp->ApplyDecay(10.0f);

			TestTrue(TEXT("Still carrying"), Comp->IsCarrying(Payload));
			TestTrue(TEXT("Strength halved (approx 0.5)"),
				FMath::IsNearlyEqual(Comp->GetCarriedPayloads()[0].Strength, 0.5f, 0.001f));
		});
	});

	// =========================================================================
	// Deterministic spatial-spread RNG path (Task 5.5 — closes Critic gap M1).
	//
	// The single-carrier village scenario never gives DoSpatialSpread a neighbour
	// to spread to, so the seeded `DetRng->FRand()` draw is never exercised there.
	// These tests build a one-carrier / many-neighbour world (all in range) so the
	// seeded stream IS consumed once per neighbour, and prove the roll is:
	//   (a) actually drawn (spread is gated, not all-or-nothing),
	//   (b) reproducible for a fixed seed (bit-identical across two full runs),
	//   (c) seed-driven (a different seed yields a different infection pattern).
	// Decay is disabled (DecayPerHour = 0) so the only RNG-sensitive output is the
	// set of neighbours that got infected and their (constant 0.8) carried strength.
	// =========================================================================
	Describe(TEXT("UUWContagionSubsystem deterministic spread"), [this]()
	{
		// Builds an isolated world: one infected carrier at origin + NumNeighbours
		// uninfected components packed within transmission radius, seeds the stream,
		// runs ONE deterministic step, and returns each neighbour's carried strength
		// (0 = never infected). Bit-for-bit pure function of (Seed, NumNeighbours).
		auto RunSpread = [](int32 Seed, int32 NumNeighbours) -> TArray<float>
		{
			TArray<float> Out;

			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!World) { return Out; }

			UUWContagionSubsystem* Sub = World->GetSubsystem<UUWContagionSubsystem>();
			if (!Sub) { World->DestroyWorld(false); return Out; }

			const FGameplayTag Flu = UWContagionTestHelpers::InfluenzaTag();

			// Register a contagion def with a guaranteed-reachable radius and a
			// MODERATE probability so the per-neighbour roll genuinely gates spread.
			UDataTable* Table = NewObject<UDataTable>(World);
			Table->RowStruct = FUWContagionDef::StaticStruct();
			FUWContagionDef Def;
			Def.PayloadTag = Flu;
			Def.InitialStrength = 1.0f;
			Def.DecayPerHour = 0.0f;                       // isolate spread from decay
			Def.TransmissionRadiusCm = 100000.0f;          // every neighbour in range
			Def.TransmissionProbabilityPerTick = 0.5f;     // roll matters at p = 0.5
			Def.ResistanceMultiplier = 0.1f;
			Table->AddRow(FName("Influenza"), Def);
			Sub->LoadContagionsFromTable(Table);

			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			// Carrier at origin, pre-infected via RNG-free Infect().
			AActor* CarrierActor = World->SpawnActor<AActor>(
				AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P);
			UUWContagionComponent* Carrier = NewObject<UUWContagionComponent>(CarrierActor);
			CarrierActor->AddInstanceComponent(Carrier);
			Carrier->RegisterComponent();
			Sub->RegisterComponent(Carrier);
			Carrier->Infect(Flu, FGameplayTag(), 1.0f);

			// Neighbours along +X, 50 cm apart — all well inside the radius. They are
			// registered in a stable order, which keeps the roll→neighbour mapping
			// (and thus the result) deterministic.
			TArray<UUWContagionComponent*> Neighbours;
			Neighbours.Reserve(NumNeighbours);
			for (int32 i = 0; i < NumNeighbours; ++i)
			{
				AActor* A = World->SpawnActor<AActor>(
					AActor::StaticClass(),
					FVector(50.f * (i + 1), 0.f, 0.f), FRotator::ZeroRotator, P);
				UUWContagionComponent* C = NewObject<UUWContagionComponent>(A);
				A->AddInstanceComponent(C);
				C->RegisterComponent();
				Sub->RegisterComponent(C);
				Neighbours.Add(C);
			}

			// Seed THEN advance: spread pass draws DetRng->FRand() once per neighbour.
			Sub->SeedDeterministic(Seed);
			Sub->AdvanceDeterministic(1.0f);

			for (UUWContagionComponent* C : Neighbours)
			{
				float Strength = 0.f;
				for (const FUWCarriedPayload& Pay : C->GetCarriedPayloads())
				{
					if (Pay.PayloadTag == Flu) { Strength = Pay.Strength; break; }
				}
				Out.Add(Strength);
			}

			World->DestroyWorld(false);
			return Out;
		};

		It(TEXT("draws the seeded stream once per neighbour and actually gates spread"), [this, RunSpread]()
		{
			const int32 N = 16;
			const TArray<float> Result = RunSpread(/*Seed=*/20260627, N);

			if (!TestEqual(TEXT("one result per neighbour"), Result.Num(), N)) { return; }

			int32 Infected = 0;
			for (float S : Result)
			{
				if (S > 0.f)
				{
					++Infected;
					// Infected neighbours take 80% of carrier strength (1.0 -> 0.8),
					// decay disabled, so the carried strength is exactly 0.8.
					TestEqual(TEXT("infected neighbour carries 0.8"), S, 0.8f);
				}
			}

			// Proof the seeded roll is consumed AND compared: with p = 0.5 over 16
			// neighbours the outcome is neither "none" nor "all". A constant/no roll
			// would infect either 0 or all 16.
			TestTrue(TEXT("spread happened (>=1 neighbour infected)"), Infected >= 1);
			TestTrue(TEXT("spread is gated by the roll (<N infected)"), Infected < N);
		});

		It(TEXT("is bit-identical across two runs with the same seed"), [this, RunSpread]()
		{
			const int32 N = 16;
			const int32 Seed = 20260627;
			const TArray<float> A = RunSpread(Seed, N);
			const TArray<float> B = RunSpread(Seed, N);

			if (!TestEqual(TEXT("both runs sized N"), A.Num(), N)) { return; }
			// Element-wise exact (bit-for-bit) equality of carried strengths.
			TestEqual(TEXT("same seed -> identical carried strengths"), A, B);
		});

		It(TEXT("yields a different infection pattern for a different seed"), [this, RunSpread]()
		{
			const int32 N = 16;
			const TArray<float> A = RunSpread(/*Seed=*/20260627, N);
			const TArray<float> C = RunSpread(/*Seed=*/987654321, N);

			if (!TestEqual(TEXT("run A sized N"), A.Num(), N)) { return; }
			if (!TestEqual(TEXT("run C sized N"), C.Num(), N)) { return; }

			int32 Differences = 0;
			for (int32 i = 0; i < N; ++i)
			{
				if (A[i] != C[i]) { ++Differences; }
			}
			// If the roll were constant (not seed-driven) both seeds would match.
			TestTrue(TEXT("different seed -> different pattern (roll is seed-driven)"),
				Differences > 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
