// Copyright NALWorlds Team. All Rights Reserved.

#include "Character/UWStealthComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "UWCharacterModule.h"

UUWStealthComponent::UUWStealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UUWStealthComponent::BeginPlay()
{
	Super::BeginPlay();

	// Initialize cached state
	PreviousVisibilityLevel = VisibilityLevel;
	PreviousDetectionValue = DetectionValue;

	UE_LOG(LogUWCharacter, Verbose, TEXT("StealthComponent: Initialized on %s (BaseVisibility=%.2f)"),
		*GetOwner()->GetName(), BaseVisibility);
}

void UUWStealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Replicate to owning client only — prevents stealth info leak to other players
	FDoRepLifetimeParams OwnerOnlyParams;
	OwnerOnlyParams.Condition = COND_OwnerOnly;

	DOREPLIFETIME_WITH_PARAMS(UUWStealthComponent, DetectionValue, OwnerOnlyParams);
	DOREPLIFETIME_WITH_PARAMS(UUWStealthComponent, VisibilityLevel, OwnerOnlyParams);
}

// ============================================================================
// Tick
// ============================================================================

void UUWStealthComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Only the server computes stealth state; clients receive via replication
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	// Update forced exposed timer
	if (ForceExposedRemaining > 0.0f)
	{
		ForceExposedRemaining -= DeltaTime;
		if (ForceExposedRemaining <= 0.0f)
		{
			ForceExposedRemaining = 0.0f;
			bIsAttacking = false;
		}
	}

	// Auto-read crouch/sprint from the character's movement component
	ReadMovementState();

	// Decay noise entries
	UpdateNoise(DeltaTime);

	// Calculate visibility from all modifiers
	CalculateVisibility();

	// Decay detection for detectors that did NOT call IncrementDetection() this frame
	for (auto It = DetectorProgress.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
			continue;
		}

		if (!ActiveDetectorsThisFrame.Contains(It->Key))
		{
			const float OldProgress = It->Value;
			It->Value = FMath::Max(0.0f, It->Value - DetectionDecayRate * DeltaTime);

			// Fire "became hidden" for this detector if it drops below suspicion
			if (OldProgress >= SuspicionThreshold && It->Value < SuspicionThreshold)
			{
				// Per-detector suspicion lost — aggregate check happens below
			}
		}
	}

	// Clear the per-frame active detector set
	ActiveDetectorsThisFrame.Empty();

	// Clean up null weak pointers and zero-progress entries
	CleanupStaleDetectors();

	// Recompute aggregate detection
	UpdateAggregateDetection();

	// Fire delegates for detection state changes
	const bool bNowSuspicious = DetectionValue >= SuspicionThreshold && DetectionValue < DetectionThreshold;
	const bool bNowFullyDetected = DetectionValue >= DetectionThreshold;

	if (bNowFullyDetected && !bWasFullyDetected)
	{
		bFullyDetected = true;
		bSuspicious = false;
		// Find the detector with highest progress to report
		AActor* TopDetector = nullptr;
		float TopProgress = 0.0f;
		for (const auto& Pair : DetectorProgress)
		{
			if (Pair.Key.IsValid() && Pair.Value > TopProgress)
			{
				TopProgress = Pair.Value;
				TopDetector = Pair.Key.Get();
			}
		}
		OnFullyDetected.Broadcast(TopDetector);
	}
	else if (!bNowFullyDetected && bWasFullyDetected)
	{
		bFullyDetected = false;
	}

	if (bNowSuspicious && !bWasSuspicious)
	{
		bSuspicious = true;
		AActor* TopDetector = nullptr;
		float TopProgress = 0.0f;
		for (const auto& Pair : DetectorProgress)
		{
			if (Pair.Key.IsValid() && Pair.Value > TopProgress)
			{
				TopProgress = Pair.Value;
				TopDetector = Pair.Key.Get();
			}
		}
		OnSuspicionRaised.Broadcast(TopDetector);
	}
	else if (!bNowSuspicious && bWasSuspicious)
	{
		bSuspicious = false;
	}

	// Fire "became hidden" if detection dropped to zero and we were previously known
	if (DetectionValue < KINDA_SMALL_NUMBER &&
		PreviousDetectionValue >= SuspicionThreshold)
	{
		OnBecameHidden.Broadcast();
	}

	bWasFullyDetected = bNowFullyDetected;
	bWasSuspicious = bNowSuspicious;
	PreviousDetectionValue = DetectionValue;
}

// ============================================================================
// Visibility Calculation
// ============================================================================

void UUWStealthComponent::CalculateVisibility()
{
	const float Score = ComputeRawVisibilityScore();
	const EUWVisibilityLevel NewLevel = ScoreToLevel(Score);

	if (NewLevel != VisibilityLevel)
	{
		const EUWVisibilityLevel OldLevel = VisibilityLevel;
		VisibilityLevel = NewLevel;

		OnVisibilityChanged.Broadcast(OldLevel, NewLevel);

		UE_LOG(LogUWCharacter, Verbose, TEXT("StealthComponent %s: Visibility %d -> %d (score=%.3f)"),
			*GetOwner()->GetName(),
			static_cast<int32>(OldLevel), static_cast<int32>(NewLevel), Score);
	}

	PreviousVisibilityLevel = VisibilityLevel;
}

float UUWStealthComponent::ComputeRawVisibilityScore() const
{
	// Forced exposed overrides everything
	if (ForceExposedRemaining > 0.0f || bIsAttacking)
	{
		return 1.0f;
	}

	float Score = BaseVisibility;

	if (bIsCrouching)
	{
		Score += CrouchModifier;
	}

	if (bIsSprinting)
	{
		Score += SprintModifier;
	}

	if (bInDarkness)
	{
		Score += DarknessModifier;
	}

	if (bInLight)
	{
		Score += LightModifier;
	}

	if (bInHidingSpot)
	{
		Score += HidingSpotModifier;
	}

	// Noise (sum of all active entries, weighted by remaining fraction)
	Score += NoiseModifier;

	return FMath::Clamp(Score, 0.0f, 1.0f);
}

float UUWStealthComponent::GetVisibilityScore() const
{
	return ComputeRawVisibilityScore();
}

EUWVisibilityLevel UUWStealthComponent::ScoreToLevel(float Score)
{
	if (Score >= 0.9f)
	{
		return EUWVisibilityLevel::Exposed;
	}
	if (Score >= 0.65f)
	{
		return EUWVisibilityLevel::High;
	}
	if (Score >= 0.35f)
	{
		return EUWVisibilityLevel::Medium;
	}
	if (Score >= 0.1f)
	{
		return EUWVisibilityLevel::Low;
	}
	return EUWVisibilityLevel::Hidden;
}

// ============================================================================
// Detection
// ============================================================================

void UUWStealthComponent::IncrementDetection(float DeltaTime, AActor* Detector)
{
	if (!Detector || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	// Mark this detector as active this frame (prevents auto-decay)
	TWeakObjectPtr<AActor> WeakDetector(Detector);
	ActiveDetectorsThisFrame.Add(WeakDetector);

	// Compute effective detection increment: DetectionRate scaled by visibility
	const float VisScore = GetVisibilityScore();
	const float Increment = DetectionRate * VisScore * DeltaTime;

	float& Progress = DetectorProgress.FindOrAdd(WeakDetector, 0.0f);
	const float OldProgress = Progress;
	Progress = FMath::Min(1.0f, Progress + Increment);

	// Fire per-detector threshold crossing delegates
	if (OldProgress < DetectionThreshold && Progress >= DetectionThreshold)
	{
		OnFullyDetected.Broadcast(Detector);

		UE_LOG(LogUWCharacter, Log, TEXT("StealthComponent %s: Fully detected by %s (progress=%.3f)"),
			*GetOwner()->GetName(), *Detector->GetName(), Progress);
	}
	else if (OldProgress < SuspicionThreshold && Progress >= SuspicionThreshold)
	{
		OnSuspicionRaised.Broadcast(Detector);

		UE_LOG(LogUWCharacter, Verbose, TEXT("StealthComponent %s: Suspicion raised by %s (progress=%.3f)"),
			*GetOwner()->GetName(), *Detector->GetName(), Progress);
	}
}

void UUWStealthComponent::DecrementDetection(float DeltaTime)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	// Decay all detectors that are NOT in the active set
	for (auto& Pair : DetectorProgress)
	{
		if (!ActiveDetectorsThisFrame.Contains(Pair.Key))
		{
			Pair.Value = FMath::Max(0.0f, Pair.Value - DetectionDecayRate * DeltaTime);
		}
	}
}

void UUWStealthComponent::UpdateAggregateDetection()
{
	// Aggregate = max of all per-detector progress values
	float MaxProgress = 0.0f;
	for (const auto& Pair : DetectorProgress)
	{
		if (Pair.Key.IsValid())
		{
			MaxProgress = FMath::Max(MaxProgress, Pair.Value);
		}
	}

	const float OldDetection = DetectionValue;
	DetectionValue = MaxProgress;

	if (!FMath::IsNearlyEqual(OldDetection, DetectionValue, 0.001f))
	{
		OnDetectionChanged.Broadcast(OldDetection, DetectionValue);
	}
}

void UUWStealthComponent::CleanupStaleDetectors()
{
	for (auto It = DetectorProgress.CreateIterator(); It; ++It)
	{
		// Remove entries with null weak pointers or zero progress
		if (!It->Key.IsValid() || It->Value <= KINDA_SMALL_NUMBER)
		{
			It.RemoveCurrent();
		}
	}
}

bool UUWStealthComponent::IsDetectedBy(AActor* Detector) const
{
	if (!Detector)
	{
		return false;
	}

	const TWeakObjectPtr<AActor> WeakDetector(Detector);
	const float* Progress = DetectorProgress.Find(WeakDetector);
	return Progress && *Progress >= SuspicionThreshold;
}

float UUWStealthComponent::GetDetectionProgressFor(AActor* Detector) const
{
	if (!Detector)
	{
		return 0.0f;
	}

	const TWeakObjectPtr<AActor> WeakDetector(Detector);
	const float* Progress = DetectorProgress.Find(WeakDetector);
	return Progress ? *Progress : 0.0f;
}

void UUWStealthComponent::ResetDetection()
{
	const float OldDetection = DetectionValue;

	DetectorProgress.Empty();
	ActiveDetectorsThisFrame.Empty();
	DetectionValue = 0.0f;
	bFullyDetected = false;
	bSuspicious = false;
	bWasFullyDetected = false;
	bWasSuspicious = false;

	if (OldDetection > KINDA_SMALL_NUMBER)
	{
		OnDetectionChanged.Broadcast(OldDetection, 0.0f);
		OnBecameHidden.Broadcast();
	}

	UE_LOG(LogUWCharacter, Verbose, TEXT("StealthComponent %s: Detection reset"),
		GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"));
}

// ============================================================================
// State Setters
// ============================================================================

void UUWStealthComponent::SetInHidingSpot(bool bHiding)
{
	bInHidingSpot = bHiding;

	UE_LOG(LogUWCharacter, Verbose, TEXT("StealthComponent %s: InHidingSpot=%s"),
		GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"),
		bHiding ? TEXT("true") : TEXT("false"));
}

void UUWStealthComponent::SetInDarkness(bool bDark)
{
	bInDarkness = bDark;
	if (bDark)
	{
		bInLight = false; // Mutually exclusive
	}
}

void UUWStealthComponent::SetInLight(bool bLit)
{
	bInLight = bLit;
	if (bLit)
	{
		bInDarkness = false; // Mutually exclusive
	}
}

void UUWStealthComponent::SetLightLevel(float LightValue)
{
	// Threshold-based conversion from continuous light value to boolean flags.
	// < 0.3 = dark, > 0.7 = lit, else neutral (neither dark nor lit).
	const float DarkThreshold = 0.3f;
	const float LightThreshold = 0.7f;

	if (LightValue < DarkThreshold)
	{
		bInDarkness = true;
		bInLight = false;
	}
	else if (LightValue > LightThreshold)
	{
		bInDarkness = false;
		bInLight = true;
	}
	else
	{
		bInDarkness = false;
		bInLight = false;
	}
}

// ============================================================================
// Noise
// ============================================================================

void UUWStealthComponent::MakeNoise(float InNoiseLevel, float Duration)
{
	if (InNoiseLevel <= 0.0f || Duration <= 0.0f)
	{
		return;
	}

	FNoiseEntry Entry;
	Entry.NoiseLevel = InNoiseLevel;
	Entry.Remaining = Duration;
	Entry.Duration = Duration;
	ActiveNoiseEntries.Add(Entry);

	UE_LOG(LogUWCharacter, Verbose, TEXT("StealthComponent %s: MakeNoise(%.2f, %.2fs)"),
		GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"),
		InNoiseLevel, Duration);
}

void UUWStealthComponent::UpdateNoise(float DeltaTime)
{
	float TotalNoise = 0.0f;

	for (int32 i = ActiveNoiseEntries.Num() - 1; i >= 0; --i)
	{
		FNoiseEntry& Entry = ActiveNoiseEntries[i];
		Entry.Remaining -= DeltaTime;

		if (Entry.Remaining <= 0.0f)
		{
			ActiveNoiseEntries.RemoveAtSwap(i);
			continue;
		}

		// Linear decay: noise contribution = original * (remaining / duration)
		const float Fraction = Entry.Remaining / Entry.Duration;
		TotalNoise += Entry.NoiseLevel * Fraction;
	}

	NoiseModifier = FMath::Clamp(TotalNoise, 0.0f, 1.0f);
}

// ============================================================================
// Force Exposed
// ============================================================================

void UUWStealthComponent::ForceExposed(float Duration)
{
	bIsAttacking = true;
	ForceExposedRemaining = FMath::Max(ForceExposedRemaining, Duration);

	// If Duration is 0, the exposed state lasts one frame (cleared next tick)
	if (Duration <= 0.0f)
	{
		ForceExposedRemaining = 0.0f;
		// bIsAttacking will force Exposed for this frame's visibility calculation,
		// but will be cleared only when ForceExposedRemaining ticks down or manually reset
		// For single-frame, we set a tiny positive value so the next tick clears it
		ForceExposedRemaining = KINDA_SMALL_NUMBER;
	}

	UE_LOG(LogUWCharacter, Verbose, TEXT("StealthComponent %s: ForceExposed(%.2fs)"),
		GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"), Duration);
}

// ============================================================================
// Movement State Auto-Read
// ============================================================================

void UUWStealthComponent::ReadMovementState()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		return;
	}

	bIsCrouching = MoveComp->IsCrouching();

	// Sprint detection: check if velocity exceeds a sprint threshold.
	// ALS uses a DesiredGait tag, but we fall back to a speed-based heuristic:
	// sprinting = moving at >80% of MaxWalkSpeed (which ALS overrides during sprint).
	const float Speed = MoveComp->Velocity.Size2D();
	const float SprintThreshold = MoveComp->MaxWalkSpeed * 0.8f;
	bIsSprinting = (Speed > SprintThreshold) && !bIsCrouching && !MoveComp->IsFalling();
}

// ============================================================================
// Replication Callbacks
// ============================================================================

void UUWStealthComponent::OnRep_DetectionValue()
{
	// Client-side: update HUD meter, play detection sound, etc.
	// Delegates fire on authority; clients can bind to OnRep in Blueprints.
	OnDetectionChanged.Broadcast(PreviousDetectionValue, DetectionValue);
	PreviousDetectionValue = DetectionValue;
}

void UUWStealthComponent::OnRep_VisibilityLevel()
{
	// Client-side: update stealth indicator UI
	if (PreviousVisibilityLevel != VisibilityLevel)
	{
		OnVisibilityChanged.Broadcast(PreviousVisibilityLevel, VisibilityLevel);
		PreviousVisibilityLevel = VisibilityLevel;
	}
}
