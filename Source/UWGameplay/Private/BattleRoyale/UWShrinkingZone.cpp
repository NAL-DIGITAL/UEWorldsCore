// Copyright NALWorlds Team. All Rights Reserved.

#include "BattleRoyale/UWShrinkingZone.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"

DEFINE_LOG_CATEGORY(LogUWBR);

AUWShrinkingZone::AUWShrinkingZone()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	CurrentRadius = InitialRadius;
	TargetRadius = InitialRadius;
}

void AUWShrinkingZone::BeginPlay()
{
	Super::BeginPlay();

	CurrentCenter = GetActorLocation();
	TargetCenter = CurrentCenter;
	CurrentRadius = InitialRadius;
	TargetRadius = InitialRadius;
}

void AUWShrinkingZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWShrinkingZone, CurrentCenter);
	DOREPLIFETIME(AUWShrinkingZone, CurrentRadius);
	DOREPLIFETIME(AUWShrinkingZone, TargetCenter);
	DOREPLIFETIME(AUWShrinkingZone, TargetRadius);
	DOREPLIFETIME(AUWShrinkingZone, CurrentPhase);
	DOREPLIFETIME(AUWShrinkingZone, bIsShrinking);
	DOREPLIFETIME(AUWShrinkingZone, PhaseTimeRemaining);
}

void AUWShrinkingZone::StartGame()
{
	if (!HasAuthority())
	{
		return;
	}

	bGameStarted = true;
	CurrentPhase = 0;
	bIsShrinking = false;
	bInWaitPeriod = true;
	PhaseTimeRemaining = PhaseWaitTime;
	DamageTimer = 0.0f;

	UE_LOG(LogUWBR, Log, TEXT("ShrinkingZone: Game started. Waiting %.1fs before phase 1 shrink. Initial radius: %.0f"),
		PhaseWaitTime, CurrentRadius);
}

void AUWShrinkingZone::BeginNextPhase()
{
	if (!HasAuthority())
	{
		return;
	}

	CurrentPhase++;

	// Calculate new target radius using exponential interpolation
	TargetRadius = CalculateRadiusForPhase(CurrentPhase);

	// Calculate drifted center (the new center the zone shrinks toward)
	TargetCenter = CalculateDriftedCenter(CurrentCenter, TargetRadius);

	// Store the starting state for lerp
	ShrinkStartCenter = CurrentCenter;
	ShrinkStartRadius = CurrentRadius;
	ShrinkTotalTime = PhaseDuration;
	ShrinkElapsed = 0.0f;

	bIsShrinking = true;
	bInWaitPeriod = false;
	PhaseTimeRemaining = PhaseDuration;

	OnPhaseStarted.Broadcast(CurrentPhase);

	UE_LOG(LogUWBR, Log, TEXT("ShrinkingZone: Phase %d started. Shrinking from %.0f to %.0f over %.1fs. Center drifting from (%s) to (%s). Damage: %.1f/s"),
		CurrentPhase, CurrentRadius, TargetRadius, PhaseDuration,
		*CurrentCenter.ToString(), *TargetCenter.ToString(), GetCurrentDamage());
}

void AUWShrinkingZone::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || !bGameStarted)
	{
		return;
	}

	// Handle wait period between phases
	if (bInWaitPeriod)
	{
		PhaseTimeRemaining -= DeltaTime;
		if (PhaseTimeRemaining <= 0.0f)
		{
			PhaseTimeRemaining = 0.0f;

			if (CurrentPhase < NumPhases)
			{
				BeginNextPhase();
			}
		}

		// Still apply damage during wait periods (at current zone boundary)
		ApplyZoneDamage(DeltaTime);
		return;
	}

	// Handle shrinking
	if (bIsShrinking)
	{
		ShrinkElapsed += DeltaTime;
		PhaseTimeRemaining -= DeltaTime;

		// Calculate lerp alpha with smooth ease-in-out
		float Alpha = FMath::Clamp(ShrinkElapsed / ShrinkTotalTime, 0.0f, 1.0f);
		// Smooth step for more natural visual feel
		float SmoothAlpha = FMath::SmoothStep(0.0f, 1.0f, Alpha);

		CurrentRadius = FMath::Lerp(ShrinkStartRadius, TargetRadius, SmoothAlpha);
		CurrentCenter = FMath::Lerp(ShrinkStartCenter, TargetCenter, SmoothAlpha);

		if (Alpha >= 1.0f)
		{
			// Snap to target
			CurrentRadius = TargetRadius;
			CurrentCenter = TargetCenter;
			bIsShrinking = false;
			PhaseTimeRemaining = 0.0f;

			OnShrinkComplete.Broadcast();

			UE_LOG(LogUWBR, Log, TEXT("ShrinkingZone: Phase %d shrink complete. Radius: %.0f. Center: (%s)"),
				CurrentPhase, CurrentRadius, *CurrentCenter.ToString());

			// If more phases remain, start wait period for the next one
			if (CurrentPhase < NumPhases)
			{
				bInWaitPeriod = true;
				PhaseTimeRemaining = PhaseWaitTime;

				UE_LOG(LogUWBR, Log, TEXT("ShrinkingZone: Waiting %.1fs before phase %d"),
					PhaseWaitTime, CurrentPhase + 1);
			}
			else
			{
				UE_LOG(LogUWBR, Log, TEXT("ShrinkingZone: All %d phases complete. Final radius: %.0f"),
					NumPhases, CurrentRadius);
			}
		}
	}

	// Apply damage to players outside the zone
	ApplyZoneDamage(DeltaTime);
}

bool AUWShrinkingZone::IsInsideZone(const FVector& InLocation) const
{
	// 2D distance check (ignore Z)
	FVector2D Center2D(CurrentCenter.X, CurrentCenter.Y);
	FVector2D Location2D(InLocation.X, InLocation.Y);
	float Distance2D = FVector2D::Distance(Center2D, Location2D);
	return Distance2D <= CurrentRadius;
}

float AUWShrinkingZone::GetDistanceOutsideZone(const FVector& InLocation) const
{
	FVector2D Center2D(CurrentCenter.X, CurrentCenter.Y);
	FVector2D Location2D(InLocation.X, InLocation.Y);
	float Distance2D = FVector2D::Distance(Center2D, Location2D);
	return FMath::Max(0.0f, Distance2D - CurrentRadius);
}

float AUWShrinkingZone::GetCurrentDamage() const
{
	if (CurrentPhase <= 0)
	{
		return DamagePerSecond;
	}
	return DamagePerSecond * FMath::Pow(DamageScalePerPhase, static_cast<float>(CurrentPhase - 1));
}

void AUWShrinkingZone::ApplyZoneDamage(float DeltaTime)
{
	DamageTimer += DeltaTime;
	if (DamageTimer < DamageTickInterval)
	{
		return;
	}

	float AccumulatedTime = DamageTimer;
	DamageTimer = 0.0f;

	float BaseDamage = GetCurrentDamage() * AccumulatedTime;

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		APawn* PlayerPawn = PC->GetPawn();
		if (!PlayerPawn)
		{
			continue;
		}

		if (IsInsideZone(PlayerPawn->GetActorLocation()))
		{
			continue;
		}

		// Scale damage by how far outside the zone the player is
		float DistanceOutside = GetDistanceOutsideZone(PlayerPawn->GetActorLocation());
		// Minimum 1x damage, scales up to 2x at double the zone radius distance
		float DistanceScale = 1.0f + FMath::Clamp(DistanceOutside / FMath::Max(CurrentRadius, 1.0f), 0.0f, 1.0f);
		float FinalDamage = BaseDamage * DistanceScale;

		// Apply damage via UE damage system
		FDamageEvent DamageEvent;
		PlayerPawn->TakeDamage(FinalDamage, DamageEvent, nullptr, this);

		OnZoneDamageApplied.Broadcast(PC, FinalDamage);
	}
}

float AUWShrinkingZone::CalculateRadiusForPhase(int32 InPhaseIndex) const
{
	if (InPhaseIndex <= 0)
	{
		return InitialRadius;
	}
	if (InPhaseIndex >= NumPhases)
	{
		return FinalRadius;
	}

	// Exponential interpolation so early phases shrink more, later phases shrink less
	float Alpha = static_cast<float>(InPhaseIndex) / static_cast<float>(NumPhases);
	// Use power curve for more dramatic early shrinks
	float CurvedAlpha = FMath::Pow(Alpha, 0.7f);
	return FMath::Lerp(InitialRadius, FinalRadius, CurvedAlpha);
}

FVector AUWShrinkingZone::CalculateDriftedCenter(const FVector& InCurrentCenter, float InTargetRadius) const
{
	if (ZoneCenterDriftMax <= 0.0f)
	{
		return InCurrentCenter;
	}

	// Scale drift by how much the zone has shrunk (smaller zone = less drift)
	float RadiusRatio = FMath::Clamp(InTargetRadius / InitialRadius, 0.0f, 1.0f);
	float MaxDrift = ZoneCenterDriftMax * RadiusRatio;

	// Random 2D offset
	float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
	float Distance = FMath::FRandRange(0.0f, MaxDrift);

	FVector Offset(
		FMath::Cos(Angle) * Distance,
		FMath::Sin(Angle) * Distance,
		0.0f
	);

	FVector NewCenter = InCurrentCenter + Offset;

	// Ensure the new target circle stays within the current circle
	// The new center must be close enough that the new circle fits inside the current one
	FVector2D CurrentCenter2D(InCurrentCenter.X, InCurrentCenter.Y);
	FVector2D NewCenter2D(NewCenter.X, NewCenter.Y);
	float CenterDistance = FVector2D::Distance(CurrentCenter2D, NewCenter2D);

	// The new circle (centered at NewCenter with InTargetRadius) must fit within
	// the current circle (centered at InCurrentCenter with CurrentRadius)
	float MaxCenterOffset = CurrentRadius - InTargetRadius;
	if (MaxCenterOffset > 0.0f && CenterDistance > MaxCenterOffset)
	{
		// Clamp the offset to keep the new circle inside the current one
		FVector2D Direction = (NewCenter2D - CurrentCenter2D).GetSafeNormal();
		NewCenter2D = CurrentCenter2D + Direction * MaxCenterOffset;
		NewCenter.X = NewCenter2D.X;
		NewCenter.Y = NewCenter2D.Y;
	}

	// Preserve Z from the original center
	NewCenter.Z = InCurrentCenter.Z;

	return NewCenter;
}
