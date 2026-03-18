// Copyright NALWorlds Team. All Rights Reserved.

#include "Horror/UWTensionManagerComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY(LogUWHorror);

UUWTensionManagerComponent::UUWTensionManagerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f; // 10 Hz is sufficient for pacing
}

void UUWTensionManagerComponent::BeginPlay()
{
	Super::BeginPlay();

	CalmTimer = 0.0f;
	PeakTimer = 0.0f;
	FadeTimer = 0.0f;
	bCalmDurationSatisfied = false;
	GlobalTension = 0.0f;
	CurrentPhase = EUWTensionPhase::Calm;

	UE_LOG(LogUWHorror, Log, TEXT("TensionManager: Initialized on %s — MinCalm=%.1fs, PeakDur=%.1fs, FadeDur=%.1fs"),
		*GetOwner()->GetName(), MinCalmDuration, PeakDuration, FadeDuration);
}

void UUWTensionManagerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	PruneStaleEntries();
	UpdateTension(DeltaTime);
	UpdatePhase(DeltaTime);
}

// ========== Public API ==========

void UUWTensionManagerComponent::AddTension(APlayerController* InPC, float InAmount)
{
	if (!InPC || InAmount <= 0.0f)
	{
		return;
	}

	float& PlayerTension = PlayerTensionMap.FindOrAdd(TWeakObjectPtr<APlayerController>(InPC), 0.0f);
	const float OldTension = PlayerTension;
	PlayerTension = FMath::Clamp(PlayerTension + InAmount, 0.0f, 1.0f);

	if (!FMath::IsNearlyEqual(OldTension, PlayerTension, 0.001f))
	{
		OnPlayerTensionChanged.Broadcast(InPC, PlayerTension);
	}
}

void UUWTensionManagerComponent::AddGlobalTension(float InAmount)
{
	if (InAmount <= 0.0f)
	{
		return;
	}

	// If no players tracked yet, register all current player controllers
	if (PlayerTensionMap.Num() == 0)
	{
		UWorld* World = GetWorld();
		if (!World)
		{
			return;
		}

		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC)
			{
				PlayerTensionMap.Add(TWeakObjectPtr<APlayerController>(PC), 0.0f);
			}
		}
	}

	for (auto& Pair : PlayerTensionMap)
	{
		if (APlayerController* PC = Pair.Key.Get())
		{
			const float OldTension = Pair.Value;
			Pair.Value = FMath::Clamp(Pair.Value + InAmount, 0.0f, 1.0f);

			if (!FMath::IsNearlyEqual(OldTension, Pair.Value, 0.001f))
			{
				OnPlayerTensionChanged.Broadcast(PC, Pair.Value);
			}
		}
	}
}

float UUWTensionManagerComponent::GetPlayerTension(APlayerController* InPC) const
{
	if (!InPC)
	{
		return 0.0f;
	}

	const float* Found = PlayerTensionMap.Find(TWeakObjectPtr<APlayerController>(InPC));
	return Found ? *Found : 0.0f;
}

float UUWTensionManagerComponent::GetGlobalTension() const
{
	return GlobalTension;
}

EUWTensionPhase UUWTensionManagerComponent::GetCurrentPhase() const
{
	return CurrentPhase;
}

bool UUWTensionManagerComponent::ShouldSpawnThreat() const
{
	return (CurrentPhase == EUWTensionPhase::BuildUp) && bCalmDurationSatisfied;
}

bool UUWTensionManagerComponent::ShouldRetreatThreat() const
{
	if (CurrentPhase == EUWTensionPhase::Fade)
	{
		return true;
	}
	if (CurrentPhase == EUWTensionPhase::Peak && PeakTimer >= PeakDuration)
	{
		return true;
	}
	return false;
}

float UUWTensionManagerComponent::GetEncounterIntensityMultiplier() const
{
	// Scale intensity based on how long since last calm and current tension
	// Range: 0.5 (minimal) to 1.5 (maximum) based on global tension
	return 0.5f + GlobalTension;
}

// ========== Private Implementation ==========

void UUWTensionManagerComponent::UpdateTension(float DeltaTime)
{
	// Determine decay rate based on current phase
	float CurrentDecayRate = 0.0f;
	switch (CurrentPhase)
	{
	case EUWTensionPhase::Calm:
		CurrentDecayRate = TensionDecayRate;
		break;
	case EUWTensionPhase::BuildUp:
		// Slight ambient decay so tension doesn't stay artificially high without events
		CurrentDecayRate = TensionDecayRate * 0.3f;
		break;
	case EUWTensionPhase::Peak:
		// No decay during peak — let it ride
		CurrentDecayRate = 0.0f;
		break;
	case EUWTensionPhase::Sustain:
		CurrentDecayRate = TensionDecayRate * 0.5f;
		break;
	case EUWTensionPhase::Fade:
		// Accelerated decay (3x) during fade
		CurrentDecayRate = TensionDecayRate * 3.0f;
		break;
	}

	// Apply decay to each player
	if (CurrentDecayRate > 0.0f)
	{
		for (auto& Pair : PlayerTensionMap)
		{
			if (APlayerController* PC = Pair.Key.Get())
			{
				const float OldTension = Pair.Value;
				Pair.Value = FMath::Max(Pair.Value - CurrentDecayRate * DeltaTime, 0.0f);

				if (!FMath::IsNearlyEqual(OldTension, Pair.Value, 0.001f))
				{
					OnPlayerTensionChanged.Broadcast(PC, Pair.Value);
				}
			}
		}
	}

	// Compute global tension as average of all tracked players
	if (PlayerTensionMap.Num() > 0)
	{
		float Sum = 0.0f;
		int32 ValidCount = 0;
		for (const auto& Pair : PlayerTensionMap)
		{
			if (Pair.Key.IsValid())
			{
				Sum += Pair.Value;
				++ValidCount;
			}
		}
		GlobalTension = (ValidCount > 0) ? (Sum / static_cast<float>(ValidCount)) : 0.0f;
	}
	else
	{
		GlobalTension = 0.0f;
	}
}

void UUWTensionManagerComponent::UpdatePhase(float DeltaTime)
{
	switch (CurrentPhase)
	{
	case EUWTensionPhase::Calm:
	{
		CalmTimer += DeltaTime;
		if (CalmTimer >= MinCalmDuration)
		{
			bCalmDurationSatisfied = true;
		}

		if (GlobalTension >= BuildUpThreshold && bCalmDurationSatisfied)
		{
			SetPhase(EUWTensionPhase::BuildUp);
		}
		break;
	}

	case EUWTensionPhase::BuildUp:
	{
		if (GlobalTension >= PeakThreshold)
		{
			SetPhase(EUWTensionPhase::Peak);
		}
		else if (GlobalTension < BuildUpThreshold * 0.5f)
		{
			// Tension dropped significantly — fall back to Calm
			SetPhase(EUWTensionPhase::Calm);
		}
		break;
	}

	case EUWTensionPhase::Peak:
	{
		PeakTimer += DeltaTime;

		if (PeakTimer >= PeakDuration)
		{
			// Forced transition — peak lasted too long
			UE_LOG(LogUWHorror, Verbose, TEXT("TensionManager: Peak duration exceeded (%.1fs), forcing Fade"), PeakTimer);
			SetPhase(EUWTensionPhase::Fade);
		}
		else if (GlobalTension < PeakThreshold && GlobalTension >= BuildUpThreshold)
		{
			// Tension dropped below peak but still elevated — Sustain
			SetPhase(EUWTensionPhase::Sustain);
		}
		break;
	}

	case EUWTensionPhase::Sustain:
	{
		if (GlobalTension >= PeakThreshold)
		{
			// Tension climbed back up
			SetPhase(EUWTensionPhase::Peak);
		}
		else if (GlobalTension < BuildUpThreshold)
		{
			// Tension dropped enough — transition to Fade
			SetPhase(EUWTensionPhase::Fade);
		}
		break;
	}

	case EUWTensionPhase::Fade:
	{
		FadeTimer += DeltaTime;

		if (GlobalTension < BuildUpThreshold && FadeTimer >= FadeDuration)
		{
			SetPhase(EUWTensionPhase::Calm);
		}
		else if (FadeTimer >= FadeDuration * 2.0f)
		{
			// Safety valve: if fade takes too long (tension being externally pumped), force Calm anyway
			UE_LOG(LogUWHorror, Verbose, TEXT("TensionManager: Fade safety timeout (%.1fs), forcing Calm"), FadeTimer);
			SetPhase(EUWTensionPhase::Calm);
		}
		break;
	}
	}
}

void UUWTensionManagerComponent::SetPhase(EUWTensionPhase InNewPhase)
{
	if (InNewPhase == CurrentPhase)
	{
		return;
	}

	const EUWTensionPhase OldPhase = CurrentPhase;
	CurrentPhase = InNewPhase;

	// Reset phase-specific timers on transition
	switch (InNewPhase)
	{
	case EUWTensionPhase::Calm:
		CalmTimer = 0.0f;
		bCalmDurationSatisfied = false;
		break;
	case EUWTensionPhase::BuildUp:
		// No timer reset needed
		break;
	case EUWTensionPhase::Peak:
		PeakTimer = 0.0f;
		break;
	case EUWTensionPhase::Sustain:
		// Inherits PeakTimer — counts toward total high-tension time
		break;
	case EUWTensionPhase::Fade:
		FadeTimer = 0.0f;
		break;
	}

	UE_LOG(LogUWHorror, Log, TEXT("TensionManager: Phase %d → %d (GlobalTension=%.3f)"),
		static_cast<int32>(OldPhase), static_cast<int32>(InNewPhase), GlobalTension);

	OnPhaseChanged.Broadcast(InNewPhase, OldPhase);

	// Fire specific convenience delegates
	if (InNewPhase == EUWTensionPhase::Peak)
	{
		OnTensionPeak.Broadcast();
	}
	else if (InNewPhase == EUWTensionPhase::Fade && (OldPhase == EUWTensionPhase::Peak || OldPhase == EUWTensionPhase::Sustain))
	{
		OnTensionRelease.Broadcast();
	}
}

void UUWTensionManagerComponent::PruneStaleEntries()
{
	TArray<TWeakObjectPtr<APlayerController>> StaleKeys;
	for (const auto& Pair : PlayerTensionMap)
	{
		if (!Pair.Key.IsValid())
		{
			StaleKeys.Add(Pair.Key);
		}
	}
	for (const auto& Key : StaleKeys)
	{
		PlayerTensionMap.Remove(Key);
	}
}
