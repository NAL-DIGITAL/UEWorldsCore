// Copyright NALWorlds Team. All Rights Reserved.

#include "UWContagionSubsystem.h"
#include "UWContagionComponent.h"
#include "UWSimulationSettings.h"
#include "UWSimulationCsvHelper.h"
#include "UWSimulationTypes.h"

#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "TimerManager.h"
#include "GameFramework/Actor.h"
#include "AbilitySystemComponent.h"
#include "GameplayTagContainer.h"
#include "GameplayEffect.h"
#include "GameFramework/GameplayMessageSubsystem.h"

#include "Core/UWSimulationTags.h"

void UUWContagionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Auto-load the project-wide default contagion table if configured.
	if (const UUWSimulationSettings* Settings = UUWSimulationSettings::Get())
	{
		if (Settings->bAutoLoadTablesOnInit)
		{
			UDataTable* Loaded = nullptr;
			if (Settings->DefaultContagionTable.IsValid())
			{
				Loaded = Cast<UDataTable>(Settings->DefaultContagionTable.TryLoad());
			}
			if (!Loaded && !Settings->ContagionCsvPath.IsEmpty())
			{
				Loaded = FUWSimulationCsvHelper::CreateTransientTableFromCsv(
					Settings->ContagionCsvPath,
					FUWContagionDef::StaticStruct(),
					this);
			}
			if (Loaded)
			{
				LoadContagionsFromTable(Loaded);
			}
		}
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			TickTimer,
			FTimerDelegate::CreateUObject(this, &UUWContagionSubsystem::TickContagion),
			TickIntervalSec,
			/*bLoop=*/true);
	}
}

void UUWContagionSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimer);
	}

	RegisteredComponents.Reset();
	ContagionRegistry.Reset();

	Super::Deinitialize();
}

void UUWContagionSubsystem::RegisterComponent(UUWContagionComponent* Component)
{
	if (!Component)
	{
		return;
	}

	for (const TWeakObjectPtr<UUWContagionComponent>& Existing : RegisteredComponents)
	{
		if (Existing.Get() == Component)
		{
			return;
		}
	}

	RegisteredComponents.Add(Component);
}

void UUWContagionSubsystem::UnregisterComponent(UUWContagionComponent* Component)
{
	if (!Component)
	{
		return;
	}

	RegisteredComponents.RemoveAll([Component](const TWeakObjectPtr<UUWContagionComponent>& Ref)
	{
		return !Ref.IsValid() || Ref.Get() == Component;
	});
}

void UUWContagionSubsystem::LoadContagionsFromTable(UDataTable* ContagionTable)
{
	if (!ContagionTable)
	{
		return;
	}

	if (ContagionTable->GetRowStruct() != FUWContagionDef::StaticStruct())
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWContagionSubsystem::LoadContagionsFromTable: table %s is not FUWContagionDef"),
			*ContagionTable->GetName());
		return;
	}

	TArray<FUWContagionDef*> Rows;
	ContagionTable->GetAllRows<FUWContagionDef>(TEXT("UWContagionSubsystem"), Rows);
	for (FUWContagionDef* Row : Rows)
	{
		if (!Row || !Row->PayloadTag.IsValid())
		{
			continue;
		}
		ContagionRegistry.Add(Row->PayloadTag, *Row);
	}
}

bool UUWContagionSubsystem::FindContagion(FGameplayTag PayloadTag, FUWContagionDef& OutDef) const
{
	if (const FUWContagionDef* Found = ContagionRegistry.Find(PayloadTag))
	{
		OutDef = *Found;
		return true;
	}
	return false;
}

void UUWContagionSubsystem::IgniteContagion(FGameplayTag PayloadTag, const FVector& Origin, float InitialStrength)
{
	if (!PayloadTag.IsValid())
	{
		return;
	}

	const FUWContagionDef* Def = ContagionRegistry.Find(PayloadTag);
	if (!Def)
	{
		// Definition not registered — still try to seed any nearby component within a default radius.
		// We use a fallback radius of 200cm for unknown payloads.
	}

	const float Radius = Def ? Def->TransmissionRadiusCm : 200.0f;
	const float RadiusSq = Radius * Radius;

	for (const TWeakObjectPtr<UUWContagionComponent>& Weak : RegisteredComponents)
	{
		UUWContagionComponent* Comp = Weak.Get();
		if (!Comp)
		{
			continue;
		}
		AActor* Owner = Comp->GetOwner();
		if (!Owner)
		{
			continue;
		}

		const FVector::FReal DistSq = FVector::DistSquared(Owner->GetActorLocation(), Origin);
		if (DistSq <= RadiusSq)
		{
			Comp->Infect(PayloadTag, Def ? Def->ContentTag : FGameplayTag(), InitialStrength);
		}
	}
}

void UUWContagionSubsystem::TickContagion()
{
	// Timer path: fixed 1 Hz slice, non-deterministic spread (FMath::FRand via
	// nullptr stream) — preserves the original self-tick behaviour exactly.
	RunContagionStep(TickIntervalSec / 3600.0f, /*InDetRng=*/nullptr);
}

void UUWContagionSubsystem::RunContagionStep(float HoursDelta, FRandomStream* InDetRng)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const ENetMode NetMode = World->GetNetMode();
	if (NetMode == NM_Client)
	{
		return;
	}

	// Compact dead components.
	RegisteredComponents.RemoveAll([](const TWeakObjectPtr<UUWContagionComponent>& Ref)
	{
		return !Ref.IsValid();
	});

	// First pass: spatial spread.
	// Snapshot carriers + their current payloads so newly-infected actors don't
	// cascade-spread within the same tick.
	struct FCarrierSnapshot
	{
		TWeakObjectPtr<UUWContagionComponent> Comp;
		TArray<FGameplayTag> Payloads;
	};

	TArray<FCarrierSnapshot> Snapshot;
	Snapshot.Reserve(RegisteredComponents.Num());
	for (const TWeakObjectPtr<UUWContagionComponent>& Weak : RegisteredComponents)
	{
		UUWContagionComponent* Comp = Weak.Get();
		if (!Comp)
		{
			continue;
		}
		const TArray<FUWCarriedPayload>& Carried = Comp->GetCarriedPayloads();
		if (Carried.Num() == 0)
		{
			continue;
		}
		FCarrierSnapshot Entry;
		Entry.Comp = Comp;
		Entry.Payloads.Reserve(Carried.Num());
		for (const FUWCarriedPayload& P : Carried)
		{
			Entry.Payloads.Add(P.PayloadTag);
		}
		Snapshot.Add(MoveTemp(Entry));
	}

	for (const FCarrierSnapshot& Entry : Snapshot)
	{
		UUWContagionComponent* Carrier = Entry.Comp.Get();
		if (!Carrier)
		{
			continue;
		}

		for (const FGameplayTag& PayloadTag : Entry.Payloads)
		{
			const FUWContagionDef* Def = ContagionRegistry.Find(PayloadTag);
			if (!Def)
			{
				continue;
			}
			DoSpatialSpread(Carrier, *Def, InDetRng);
		}
	}

	// Second pass: decay all carried payloads.
	for (const TWeakObjectPtr<UUWContagionComponent>& Weak : RegisteredComponents)
	{
		UUWContagionComponent* Comp = Weak.Get();
		if (!Comp)
		{
			continue;
		}
		Comp->ApplyDecay(HoursDelta);
	}
}

void UUWContagionSubsystem::DoSpatialSpread(UUWContagionComponent* Carrier, const FUWContagionDef& Def, FRandomStream* InDetRng)
{
	if (!Carrier)
	{
		return;
	}
	AActor* CarrierOwner = Carrier->GetOwner();
	if (!CarrierOwner)
	{
		return;
	}

	// Skip if no spatial spread configured.
	if (Def.TransmissionRadiusCm <= 0.f || Def.TransmissionProbabilityPerTick <= 0.f)
	{
		return;
	}

	// Look up the carrier's current strength for this payload.
	float CarrierStrength = 0.f;
	for (const FUWCarriedPayload& P : Carrier->GetCarriedPayloads())
	{
		if (P.PayloadTag == Def.PayloadTag)
		{
			CarrierStrength = P.Strength;
			break;
		}
	}
	if (CarrierStrength <= 0.f)
	{
		return;
	}

	FGameplayTag ContentTag;
	for (const FUWCarriedPayload& P : Carrier->GetCarriedPayloads())
	{
		if (P.PayloadTag == Def.PayloadTag)
		{
			ContentTag = P.ContentTag;
			break;
		}
	}

	const FVector CarrierLoc = CarrierOwner->GetActorLocation();
	const float RadiusSq = Def.TransmissionRadiusCm * Def.TransmissionRadiusCm;

	for (const TWeakObjectPtr<UUWContagionComponent>& Weak : RegisteredComponents)
	{
		UUWContagionComponent* Neighbour = Weak.Get();
		if (!Neighbour || Neighbour == Carrier)
		{
			continue;
		}
		AActor* NbOwner = Neighbour->GetOwner();
		if (!NbOwner)
		{
			continue;
		}

		// Already carrying this payload — skip.
		if (Neighbour->IsCarrying(Def.PayloadTag))
		{
			continue;
		}

		const FVector::FReal DistSq = FVector::DistSquared(CarrierLoc, NbOwner->GetActorLocation());
		if (DistSq > RadiusSq)
		{
			continue;
		}

		// Compute probability.
		float Probability = Def.TransmissionProbabilityPerTick * CarrierStrength;

		// Apply resistance reductions.
		if (Def.ResistanceTags.Num() > 0)
		{
			FGameplayTagContainer NbTags;
			if (UAbilitySystemComponent* ASC = NbOwner->FindComponentByClass<UAbilitySystemComponent>())
			{
				ASC->GetOwnedGameplayTags(NbTags);
			}

			for (const FGameplayTag& ResTag : Def.ResistanceTags)
			{
				if (NbTags.HasTag(ResTag))
				{
					Probability *= Def.ResistanceMultiplier;
				}
			}
		}

		Probability = FMath::Clamp(Probability, 0.f, 1.f);

		// Deterministic-advance path uses the seeded stream; timer path keeps the
		// original non-deterministic FMath::FRand() roll unchanged.
		const float Roll = InDetRng ? InDetRng->FRand() : FMath::FRand();
		if (Roll >= Probability)
		{
			continue;
		}

		// Infect with 80% of the carrier strength.
		const float NewStrength = CarrierStrength * 0.8f;
		Neighbour->Infect(Def.PayloadTag, ContentTag, NewStrength);

		// Apply OnInfectEffect via the neighbour's ASC.
		if (!Def.OnInfectEffect.IsNull())
		{
			if (UAbilitySystemComponent* ASC = NbOwner->FindComponentByClass<UAbilitySystemComponent>())
			{
				if (UClass* EffectClass = Def.OnInfectEffect.LoadSynchronous())
				{
					if (UGameplayEffect* EffectCDO = Cast<UGameplayEffect>(EffectClass->GetDefaultObject()))
					{
						FGameplayEffectContextHandle Ctx = ASC->MakeEffectContext();
						Ctx.AddInstigator(CarrierOwner, CarrierOwner);
						ASC->ApplyGameplayEffectToSelf(EffectCDO, 1.0f, Ctx);
					}
				}
			}
		}

		// Broadcast UW.Event.ConditionApplied via GameplayMessageSubsystem.
		if (UWorld* World = GetWorld())
		{
			if (UGameplayMessageSubsystem::HasInstance(World))
			{
				UGameplayMessageSubsystem& Msg = UGameplayMessageSubsystem::Get(World);

				FUWReactionMessage Payload;
				Payload.Source = CarrierOwner;
				Payload.Target = NbOwner;
				Payload.EventTag = UWTags::Event_ConditionApplied;
				Payload.Location = NbOwner->GetActorLocation();
				Payload.Magnitude = NewStrength;
				Payload.ContextTags.AddTag(Def.PayloadTag);
				if (ContentTag.IsValid())
				{
					Payload.ContextTags.AddTag(ContentTag);
				}

				Msg.BroadcastMessage(UWTags::Event_ConditionApplied, Payload);
			}
		}
	}
}
