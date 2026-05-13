// Copyright NALWorlds Team. All Rights Reserved.

#include "Flight/UWFlightAssistantSubsystem.h"
#include "Flight/UWFlightComponent.h"
#include "UWGameplay.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Actor.h"
#include "Stats/Stats.h"

// =========================================================================
// Lifecycle
// =========================================================================

void UUWFlightAssistantSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UUWFlightAssistantSubsystem::Deinitialize()
{
	Entries.Reset();
	Super::Deinitialize();
}

TStatId UUWFlightAssistantSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWFlightAssistantSubsystem, STATGROUP_Tickables);
}

bool UUWFlightAssistantSubsystem::IsTickable() const
{
	return Entries.Num() > 0;
}

// =========================================================================
// Tick
// =========================================================================

void UUWFlightAssistantSubsystem::Tick(float DeltaTime)
{
	GarbageCollect();

	for (FUWFlightAutopilotEntry& E : Entries)
	{
		if (!E.bActive) continue;
		APawn* Pawn = E.Pawn.Get();
		if (!Pawn) continue;
		UUWFlightComponent* Flight = GetFlight(Pawn);
		if (!Flight) continue;

		// Combat: aim at TrackedTarget if set.
		if (AActor* Tracked = E.TrackedTarget.Get())
		{
			SteerToward(Pawn, Flight, Tracked->GetActorLocation(), E, /*bSetThrottle=*/false);
		}

		// Waypoint flight.
		if (!E.TargetWaypoint.IsNearlyZero() || E.TrackedTarget.IsValid() == false)
		{
			const bool bArrived = SteerToward(Pawn, Flight, E.TargetWaypoint, E, /*bSetThrottle=*/true);
			if (bArrived)
			{
				Flight->SetThrottle(0.0f);
				E.bActive = (E.TrackedTarget.IsValid()); // Keep ticking only if tracking.
			}
		}
	}
}

// =========================================================================
// Public API
// =========================================================================

void UUWFlightAssistantSubsystem::SetTargetWaypoint(APawn* Pawn, FVector Destination)
{
	FlyTo(Pawn, Destination, 0.6f);
}

void UUWFlightAssistantSubsystem::FlyTo(APawn* Pawn, FVector Destination, float SpeedNorm)
{
	if (!Pawn) return;
	FUWFlightAutopilotEntry& E = FindOrAddEntry(Pawn);
	E.TargetWaypoint = Destination;
	E.DesiredThrottleNorm = FMath::Clamp(SpeedNorm, 0.0f, 1.0f);
	E.bActive = true;
}

void UUWFlightAssistantSubsystem::TrackTarget(APawn* Pawn, AActor* Target)
{
	if (!Pawn) return;
	FUWFlightAutopilotEntry& E = FindOrAddEntry(Pawn);
	E.TrackedTarget = Target;
	E.bActive = (Target != nullptr) || !E.TargetWaypoint.IsNearlyZero();
}

void UUWFlightAssistantSubsystem::StopAutopilot(APawn* Pawn)
{
	if (FUWFlightAutopilotEntry* E = FindEntry(Pawn))
	{
		E->bActive = false;
		E->TargetWaypoint = FVector::ZeroVector;
		E->TrackedTarget = nullptr;
	}
}

bool UUWFlightAssistantSubsystem::IsAutopilotActive(APawn* Pawn) const
{
	for (const FUWFlightAutopilotEntry& E : Entries)
	{
		if (E.Pawn.Get() == Pawn) return E.bActive;
	}
	return false;
}

// =========================================================================
// Helpers
// =========================================================================

FUWFlightAutopilotEntry* UUWFlightAssistantSubsystem::FindEntry(APawn* Pawn)
{
	return Entries.FindByPredicate([Pawn](const FUWFlightAutopilotEntry& E){ return E.Pawn.Get() == Pawn; });
}

FUWFlightAutopilotEntry& UUWFlightAssistantSubsystem::FindOrAddEntry(APawn* Pawn)
{
	if (FUWFlightAutopilotEntry* Existing = FindEntry(Pawn))
	{
		return *Existing;
	}
	FUWFlightAutopilotEntry New;
	New.Pawn = Pawn;
	return Entries.Add_GetRef(New);
}

void UUWFlightAssistantSubsystem::GarbageCollect()
{
	Entries.RemoveAllSwap([](const FUWFlightAutopilotEntry& E)
	{
		return !E.Pawn.IsValid();
	});
}

UUWFlightComponent* UUWFlightAssistantSubsystem::GetFlight(APawn* Pawn)
{
	return Pawn ? Pawn->FindComponentByClass<UUWFlightComponent>() : nullptr;
}

bool UUWFlightAssistantSubsystem::SteerToward(APawn* Pawn, UUWFlightComponent* Flight,
	const FVector& TargetWorld, const FUWFlightAutopilotEntry& Entry,
	bool bSetThrottle) const
{
	if (!Pawn || !Flight) return false;

	const FVector PawnLoc = Pawn->GetActorLocation();
	const FVector ToTarget = TargetWorld - PawnLoc;
	const float Dist = ToTarget.Size();
	if (Dist < Entry.AcceptanceRadius) return true;

	const FVector ToTargetN = ToTarget / Dist;
	const FVector Forward = Pawn->GetActorForwardVector();
	const FVector Right = Pawn->GetActorRightVector();
	const FVector Up = Pawn->GetActorUpVector();

	// Yaw error: dot of (target proj onto pawn horizontal plane) with right vector.
	const float YawErr = FVector::DotProduct(ToTargetN, Right);
	// Pitch error: dot with up vector.
	const float PitchErr = FVector::DotProduct(ToTargetN, Up);

	// Proportional control with a gain that snaps faster when far off-axis.
	constexpr float Gain = 2.5f;
	const float YawCmd = FMath::Clamp(YawErr * Gain, -1.0f, 1.0f);
	const float PitchCmd = FMath::Clamp(PitchErr * Gain, -1.0f, 1.0f);
	Flight->SetYaw(YawCmd);
	Flight->SetPitch(PitchCmd);

	// Auto-level roll toward zero (no banking input -> autopilot)
	Flight->SetRoll(0.0f);

	if (bSetThrottle)
	{
		// Throttle scales down on sharp turns to ease the steering radius.
		const float FacingAlignment = FMath::Clamp(FVector::DotProduct(Forward, ToTargetN), 0.0f, 1.0f);
		const float Throttle = Entry.DesiredThrottleNorm * Flight->Config.MaxThrottle *
			FMath::Lerp(0.5f, 1.0f, FacingAlignment);
		Flight->SetThrottle(Throttle);
	}

	return false;
}
