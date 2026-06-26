// Copyright NALWorlds Team. All Rights Reserved.

#include "UWProcessRuleSubsystem.h"
#include "UWProcessComponent.h"
#include "UWSimulationSettings.h"
#include "UWSimulationCsvHelper.h"
#include "UWSimulationTypes.h"

#include "Engine/World.h"
#include "Engine/DataTable.h"
#include "TimerManager.h"
#include "GameFramework/Actor.h"
#include "AbilitySystemComponent.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameplayEffect.h"
#include "Subsystems/SubsystemCollection.h"

#include "Core/UWSimulationTags.h"

// ThermoForge is now a hard public dependency of UWSimulation (see Build.cs).
#include "ThermoForgeSubsystem.h"

namespace UWProcessRule_Internal
{
	static float SafeQueryThermoForge(UWorld* World, const FVector& Location)
	{
		if (!World)
		{
			return 20.0f;
		}
		UThermoForgeSubsystem* Sub = World->GetSubsystem<UThermoForgeSubsystem>();
		if (!Sub)
		{
			return 20.0f;
		}
		return Sub->ComputeCurrentTemperatureAt(Location, /*bWinter*/ false, /*TimeHours*/ 12.0f, /*WeatherAlpha01*/ 0.5f);
	}
} // namespace UWProcessRule_Internal

void UUWProcessRuleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Auto-load the project-wide default process table if configured.
	if (const UUWSimulationSettings* Settings = UUWSimulationSettings::Get())
	{
		if (Settings->bAutoLoadTablesOnInit)
		{
			UDataTable* Loaded = nullptr;
			if (Settings->DefaultProcessTable.IsValid())
			{
				Loaded = Cast<UDataTable>(Settings->DefaultProcessTable.TryLoad());
			}
			// CSV fallback when no DataTable asset configured.
			if (!Loaded && !Settings->ProcessCsvPath.IsEmpty())
			{
				Loaded = FUWSimulationCsvHelper::CreateTransientTableFromCsv(
					Settings->ProcessCsvPath,
					FUWProcessDef::StaticStruct(),
					this);
			}
			if (Loaded)
			{
				LoadProcessesFromTable(Loaded);
			}
		}
	}

	// Server-authoritative gate is checked inside TickProcesses; we still
	// schedule the timer here so listen servers and standalone work.
	World->GetTimerManager().SetTimer(
		TickTimer,
		FTimerDelegate::CreateUObject(this, &UUWProcessRuleSubsystem::TickProcesses),
		TickIntervalSec,
		/*bLoop=*/true);
}

void UUWProcessRuleSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimer);
	}

	RegisteredComponents.Reset();
	ProcessRegistry.Reset();

	Super::Deinitialize();
}

void UUWProcessRuleSubsystem::RegisterComponent(UUWProcessComponent* Component)
{
	if (!Component)
	{
		return;
	}

	// Skip duplicates.
	for (const TWeakObjectPtr<UUWProcessComponent>& Existing : RegisteredComponents)
	{
		if (Existing.Get() == Component)
		{
			return;
		}
	}

	RegisteredComponents.Add(Component);
}

void UUWProcessRuleSubsystem::UnregisterComponent(UUWProcessComponent* Component)
{
	if (!Component)
	{
		return;
	}

	RegisteredComponents.RemoveAll([Component](const TWeakObjectPtr<UUWProcessComponent>& Ref)
	{
		return !Ref.IsValid() || Ref.Get() == Component;
	});
}

void UUWProcessRuleSubsystem::LoadProcessesFromTable(UDataTable* ProcessTable)
{
	if (!ProcessTable)
	{
		return;
	}

	if (ProcessTable->GetRowStruct() != FUWProcessDef::StaticStruct())
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWProcessRuleSubsystem::LoadProcessesFromTable: table %s is not FUWProcessDef"),
			*ProcessTable->GetName());
		return;
	}

	TArray<FUWProcessDef*> Rows;
	ProcessTable->GetAllRows<FUWProcessDef>(TEXT("UWProcessRuleSubsystem"), Rows);

	for (FUWProcessDef* Row : Rows)
	{
		if (!Row || !Row->ProcessTag.IsValid())
		{
			continue;
		}
		ProcessRegistry.Add(Row->ProcessTag, *Row);
	}
}

bool UUWProcessRuleSubsystem::FindProcess(FGameplayTag ProcessTag, FUWProcessDef& OutDef) const
{
	if (const FUWProcessDef* Found = ProcessRegistry.Find(ProcessTag))
	{
		OutDef = *Found;
		return true;
	}
	return false;
}

void UUWProcessRuleSubsystem::TickProcesses()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Server-authoritative gate.
	const ENetMode NetMode = World->GetNetMode();
	if (NetMode == NM_Client)
	{
		return;
	}

	const float HoursDelta = TickIntervalSec / 3600.0f;

	// Compact dead components first.
	RegisteredComponents.RemoveAll([](const TWeakObjectPtr<UUWProcessComponent>& Ref)
	{
		return !Ref.IsValid();
	});

	for (const TWeakObjectPtr<UUWProcessComponent>& Weak : RegisteredComponents)
	{
		UUWProcessComponent* Comp = Weak.Get();
		if (!Comp)
		{
			continue;
		}

		AActor* Owner = Comp->GetOwner();
		if (!Owner)
		{
			continue;
		}

		// Owner tags from ASC if present, otherwise empty.
		FGameplayTagContainer OwnerTags;
		UAbilitySystemComponent* ASC = Owner->FindComponentByClass<UAbilitySystemComponent>();
		if (ASC)
		{
			ASC->GetOwnedGameplayTags(OwnerTags);
		}

		const float TempC = QueryTemperatureAt(Owner->GetActorLocation());

		// Snapshot active processes by tag — ApplyDelta may resize.
		TArray<FGameplayTag> ActiveTags;
		ActiveTags.Reserve(Comp->GetActiveProcesses().Num());
		for (const FUWActiveProcess& Proc : Comp->GetActiveProcesses())
		{
			ActiveTags.Add(Proc.ProcessTag);
		}

		for (const FGameplayTag& Tag : ActiveTags)
		{
			const FUWProcessDef* Def = ProcessRegistry.Find(Tag);
			if (!Def)
			{
				continue;
			}

			const float Multiplier = ComputeRateMultiplier(*Def, OwnerTags, TempC);
			const float Delta = Def->BaseRatePerHour * Multiplier * HoursDelta;

			Comp->ApplyDelta(Tag, Delta, HoursDelta);

			// Re-read after delta to evaluate transition.
			const FUWActiveProcess* Live = nullptr;
			for (const FUWActiveProcess& P : Comp->GetActiveProcesses())
			{
				if (P.ProcessTag == Tag)
				{
					Live = &P;
					break;
				}
			}
			if (!Live)
			{
				continue;
			}

			if (!Live->bTransitioned && Live->CurrentValue >= Def->TransitionThreshold)
			{
				HandleTransition(Comp, *Def);
				Comp->MarkTransitioned(Tag);
			}
		}
	}
}

float UUWProcessRuleSubsystem::ComputeRateMultiplier(const FUWProcessDef& Def, const FGameplayTagContainer& OwnerTags, float TemperatureC) const
{
	float Multiplier = 1.0f;

	for (const TPair<FGameplayTag, float>& Pair : Def.AccelerateTags)
	{
		if (Pair.Key.IsValid() && OwnerTags.HasTag(Pair.Key))
		{
			Multiplier += Pair.Value;
		}
	}

	for (const TPair<FGameplayTag, float>& Pair : Def.SlowTags)
	{
		if (Pair.Key.IsValid() && OwnerTags.HasTag(Pair.Key))
		{
			Multiplier -= Pair.Value;
		}
	}

	if (!FMath::IsNearlyZero(Def.TempCoefficient))
	{
		Multiplier *= (1.0f + (TemperatureC - Def.BaseTempC) * Def.TempCoefficient);
	}

	return FMath::Clamp(Multiplier, 0.01f, 100.0f);
}

float UUWProcessRuleSubsystem::QueryTemperatureAt(const FVector& Location) const
{
	return UWProcessRule_Internal::SafeQueryThermoForge(GetWorld(), Location);
}

void UUWProcessRuleSubsystem::HandleTransition(UUWProcessComponent* Component, const FUWProcessDef& Def)
{
	if (!Component)
	{
		return;
	}

	AActor* Owner = Component->GetOwner();
	if (!Owner)
	{
		return;
	}

	UAbilitySystemComponent* ASC = Owner->FindComponentByClass<UAbilitySystemComponent>();

	// Apply the transition GameplayEffect via ASC if available and loaded.
	if (ASC && !Def.OnTransitionEffect.IsNull())
	{
		if (UClass* EffectClass = Def.OnTransitionEffect.LoadSynchronous())
		{
			if (UGameplayEffect* EffectCDO = Cast<UGameplayEffect>(EffectClass->GetDefaultObject()))
			{
				FGameplayEffectContextHandle Ctx = ASC->MakeEffectContext();
				Ctx.AddInstigator(Owner, Owner);
				ASC->ApplyGameplayEffectToSelf(EffectCDO, 1.0f, Ctx);
			}
		}
	}

	// Tag replacement on owner.
	if (ASC && Def.ReplaceTagFrom.IsValid())
	{
		ASC->RemoveLooseGameplayTag(Def.ReplaceTagFrom);
	}
	if (ASC && Def.ReplaceTagTo.IsValid())
	{
		ASC->AddLooseGameplayTag(Def.ReplaceTagTo);
	}

	// Broadcast UW.Event.PhaseTransition with reaction message payload.
	if (UWorld* World = GetWorld())
	{
		if (UGameplayMessageSubsystem::HasInstance(World))
		{
			UGameplayMessageSubsystem& Msg = UGameplayMessageSubsystem::Get(World);

			FUWReactionMessage Payload;
			Payload.Source = Owner;
			Payload.Target = Owner;
			Payload.EventTag = UWTags::Event_PhaseTransition;
			Payload.Location = Owner->GetActorLocation();
			Payload.Magnitude = 1.0f;
			Payload.ContextTags.AddTag(Def.ProcessTag);

			Msg.BroadcastMessage(UWTags::Event_PhaseTransition, Payload);
		}
	}
}
