// Copyright NALWorlds Team. All Rights Reserved.

#include "UWThermalMaterialComponent.h"
#include "UWMaterialComponent.h"
#include "UWMaterialDef.h"

#include "Core/UWSimulationTags.h"
#include "UWSimulationTypes.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "TimerManager.h"

// ThermoForge is an Optional dependency in practice — if a project removes
// the plugin we still want UWMaterial to compile, so the include is wrapped.
// In the current uplugin set ThermoForge is always present, so the regular
// path is used.
#include "ThermoForgeSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWThermal, Log, All);

UUWThermalMaterialComponent::UUWThermalMaterialComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false); // queries are server-side only
}

void UUWThermalMaterialComponent::BeginPlay()
{
	Super::BeginPlay();

	// Server-only: clients have no authority to swap MaterialTag.
	AActor* Owner = GetOwner();
	if (!IsValid(Owner) || !Owner->HasAuthority())
	{
		return;
	}

	UWorld* World = Owner->GetWorld();
	if (!World)
	{
		return;
	}

	const float Interval = FMath::Max(0.1f, QueryIntervalSec);
	World->GetTimerManager().SetTimer(
		QueryTimer,
		this,
		&UUWThermalMaterialComponent::QueryAndCheckTransition,
		Interval,
		/*bLoop=*/true,
		/*FirstDelay=*/Interval);
}

void UUWThermalMaterialComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(QueryTimer);
	}
	CachedMaterialComp.Reset();
	Super::EndPlay(EndPlayReason);
}

UUWMaterialComponent* UUWThermalMaterialComponent::ResolveMaterialComp()
{
	if (UUWMaterialComponent* Cached = CachedMaterialComp.Get())
	{
		return Cached;
	}
	AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return nullptr;
	}
	UUWMaterialComponent* Comp = Owner->FindComponentByClass<UUWMaterialComponent>();
	CachedMaterialComp = Comp;
	return Comp;
}

void UUWThermalMaterialComponent::QueryAndCheckTransition()
{
	// Timer path: keep the server-authority guard.
	RunThermalStep(/*bForceAuthority=*/false);
}

void UUWThermalMaterialComponent::AdvanceDeterministic(float DeltaSeconds)
{
	// DeltaSeconds intentionally unused: the transition test is a stateless
	// threshold query, not a time integration, so there is no dt to apply.
	(void)DeltaSeconds;
	// Harness is authority — bypass the per-actor authority guard so a bare
	// CreateWorld() actor still evaluates transitions.
	RunThermalStep(/*bForceAuthority=*/true);
}

void UUWThermalMaterialComponent::RunThermalStep(bool bForceAuthority)
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return;
	}
	if (!bForceAuthority && !Owner->HasAuthority())
	{
		return;
	}

	UWorld* World = Owner->GetWorld();
	if (!World)
	{
		return;
	}

	// ----- 1. Query ThermoForge for ambient temperature at the actor's pos -----
	UThermoForgeSubsystem* Thermo = World->GetSubsystem<UThermoForgeSubsystem>();
	if (!Thermo)
	{
		// Fail soft — keep the timer running so a hot-loaded ThermoForge can
		// pick up later, but throttle the warning.
		UE_LOG(LogUWThermal, Verbose,
			TEXT("ThermoForge subsystem unavailable on actor %s — skipping thermal query."),
			*Owner->GetName());
		return;
	}

	const FVector Loc = Owner->GetActorLocation();
	LastTemperatureC = Thermo->ComputeCurrentTemperatureAt(Loc, bWinter, TimeHours, WeatherAlpha01);

	// ----- 2. Resolve sibling material state -----
	UUWMaterialComponent* MaterialComp = ResolveMaterialComp();
	if (!MaterialComp)
	{
		return;
	}
	UUWMaterialDef* Def = MaterialComp->GetMaterialDef();
	if (!Def)
	{
		return;
	}

	const FGameplayTag OldTag = MaterialComp->MaterialTag;
	FGameplayTag NewTag;
	FGameplayTag EventTag;

	// ----- 3. Evaluate thresholds in priority order -----
	// Ignition trumps melt/freeze: if a flammable material exceeds its ignition
	// point, it ignites regardless of where it sits relative to melt.
	if (Def->bCombustible
		&& LastTemperatureC >= Def->IgnitionPointC
		&& Def->BurntResidueTag.IsValid())
	{
		NewTag = Def->BurntResidueTag;
		EventTag = UWTags::Event_PhaseTransition_Ignite;
	}
	else if (LastTemperatureC >= Def->MeltPointC && Def->MeltedFormTag.IsValid())
	{
		NewTag = Def->MeltedFormTag;
		// Vaporize vs melt: if there's no separate gas phase modelled, we
		// reuse the Melt event — projects that need true vapour add a
		// MeltedFormTag chain (liquid → gas via a second def).
		EventTag = UWTags::Event_PhaseTransition_Melt;
	}
	else if (LastTemperatureC <= Def->FreezePointC && Def->FrozenFormTag.IsValid())
	{
		NewTag = Def->FrozenFormTag;
		EventTag = UWTags::Event_PhaseTransition_Freeze;
	}
	else
	{
		return; // no transition this tick
	}

	if (!NewTag.IsValid() || NewTag == OldTag)
	{
		return;
	}

	// ----- 4. Apply + broadcast -----
	MaterialComp->SetMaterial(NewTag);
	BroadcastPhaseTransition(EventTag, OldTag, NewTag);
	OnPhaseTransition.Broadcast(EventTag, NewTag);
}

void UUWThermalMaterialComponent::BroadcastPhaseTransition(FGameplayTag EventTag, FGameplayTag OldMat, FGameplayTag NewMat)
{
	AActor* Owner = GetOwner();
	if (!IsValid(Owner))
	{
		return;
	}

	// Architectural rule: route the event through GameplayMessageSubsystem
	// (Lyra's template-typed bus) so any subscribed reaction rule can react
	// without us calling those subsystems directly.
	UGameplayMessageSubsystem& Bus = UGameplayMessageSubsystem::Get(this);

	FUWReactionMessage Payload;
	Payload.Source = Owner;
	Payload.Target = nullptr;
	Payload.EventTag = EventTag;
	Payload.Location = Owner->GetActorLocation();
	Payload.ContextTags.AddTag(OldMat);
	Payload.ContextTags.AddTag(NewMat);
	Payload.Magnitude = LastTemperatureC;

	Bus.BroadcastMessage(EventTag, Payload);

	UE_LOG(LogUWThermal, Log,
		TEXT("Phase transition on %s @ %.1f°C: %s -> %s (event %s)"),
		*Owner->GetName(),
		LastTemperatureC,
		*OldMat.ToString(),
		*NewMat.ToString(),
		*EventTag.ToString());
}
