// Copyright NALWorlds Team. All Rights Reserved.

#include "Horror/UWSanityComponent.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UUWSanityComponent::UUWSanityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWSanityComponent::BeginPlay()
{
	Super::BeginPlay();

	PreviousSanity = CurrentSanity;
	bWasPanicking = bIsPanicking;
	bHasFiredDepleted = false;

	// Start the periodic sanity update timer (server-only for authoritative changes)
	if (GetOwnerRole() == ROLE_Authority)
	{
		GetWorld()->GetTimerManager().SetTimer(
			SanityTimerHandle,
			this,
			&UUWSanityComponent::UpdateSanity,
			DecayTimerInterval,
			true // looping
		);
	}
}

void UUWSanityComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SanityTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void UUWSanityComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWSanityComponent, CurrentSanity);
	DOREPLIFETIME(UUWSanityComponent, bIsPanicking);
}

void UUWSanityComponent::ModifySanity(float Amount)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	SetSanity(CurrentSanity + Amount);
}

void UUWSanityComponent::SetInDarkness(bool bInDarkness)
{
	bIsInDarkness = bInDarkness;
}

void UUWSanityComponent::SetInSafeZone(bool bInSafeZone)
{
	bIsInSafeZone = bInSafeZone;
}

float UUWSanityComponent::GetSanityPercent() const
{
	if (MaxSanity <= 0.0f)
	{
		return 0.0f;
	}
	return CurrentSanity / MaxSanity;
}

bool UUWSanityComponent::IsPanicking() const
{
	return bIsPanicking;
}

void UUWSanityComponent::ResetSanity()
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	bHasFiredDepleted = false;
	SetSanity(MaxSanity);
}

EUWSanityState UUWSanityComponent::GetSanityState() const
{
	return CurrentSanityState;
}

void UUWSanityComponent::UpdateSanity()
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	float Delta = 0.0f;

	if (bIsInSafeZone)
	{
		// Safe zone: recover sanity
		Delta = SanityRecoveryRate * DecayTimerInterval;
	}
	else if (bIsInDarkness)
	{
		// Darkness: full decay
		Delta = -SanityDecayRate * DecayTimerInterval;
	}
	else
	{
		// Neither: slow ambient decay (25% of darkness rate)
		Delta = -SanityDecayRate * 0.25f * DecayTimerInterval;
	}

	if (!FMath::IsNearlyZero(Delta))
	{
		SetSanity(CurrentSanity + Delta);
	}
}

void UUWSanityComponent::SetSanity(float NewSanity)
{
	const float OldSanity = CurrentSanity;
	CurrentSanity = FMath::Clamp(NewSanity, 0.0f, MaxSanity);

	// Check if value actually changed (with small tolerance for float precision)
	if (FMath::IsNearlyEqual(OldSanity, CurrentSanity, 0.01f))
	{
		return;
	}

	// Fire change event
	OnSanityChanged.Broadcast(CurrentSanity, OldSanity);

	// Update qualitative sanity state tier
	UpdateSanityState();

	// Check panic threshold transitions
	const bool bShouldPanic = CurrentSanity <= PanicThreshold;
	if (bShouldPanic && !bIsPanicking)
	{
		bIsPanicking = true;
		OnPanicStarted.Broadcast();
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWSanityComponent: %s entered panic state (Sanity: %.1f)"),
			*GetOwner()->GetName(), CurrentSanity);
	}
	else if (!bShouldPanic && bIsPanicking)
	{
		bIsPanicking = false;
		OnPanicEnded.Broadcast();
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWSanityComponent: %s exited panic state (Sanity: %.1f)"),
			*GetOwner()->GetName(), CurrentSanity);
	}

	// Check depletion
	if (CurrentSanity <= 0.0f && !bHasFiredDepleted)
	{
		bHasFiredDepleted = true;
		OnSanityDepleted.Broadcast();
		UE_LOG(LogUWGameplay, Log, TEXT("UWSanityComponent: %s sanity depleted"),
			*GetOwner()->GetName());
	}
	else if (CurrentSanity > 0.0f && bHasFiredDepleted)
	{
		// Sanity recovered from zero — allow depletion event to fire again
		bHasFiredDepleted = false;
	}
}

void UUWSanityComponent::OnRep_CurrentSanity()
{
	// On clients, fire events based on replicated state changes
	if (!FMath::IsNearlyEqual(PreviousSanity, CurrentSanity, 0.01f))
	{
		OnSanityChanged.Broadcast(CurrentSanity, PreviousSanity);

		if (CurrentSanity <= 0.0f && PreviousSanity > 0.0f)
		{
			OnSanityDepleted.Broadcast();
		}

		// Update sanity state tier on clients too
		UpdateSanityState();
	}
	PreviousSanity = CurrentSanity;
}

void UUWSanityComponent::OnRep_bIsPanicking()
{
	if (bIsPanicking && !bWasPanicking)
	{
		OnPanicStarted.Broadcast();
	}
	else if (!bIsPanicking && bWasPanicking)
	{
		OnPanicEnded.Broadcast();
	}
	bWasPanicking = bIsPanicking;
}

void UUWSanityComponent::UpdateSanityState()
{
	const float Percent = GetSanityPercent() * 100.0f;

	EUWSanityState NewState;
	if (Percent >= UneasyThreshold)
	{
		NewState = EUWSanityState::Stable;
	}
	else if (Percent >= DisturbedThreshold)
	{
		NewState = EUWSanityState::Uneasy;
	}
	else if (Percent >= PanickingThreshold)
	{
		NewState = EUWSanityState::Disturbed;
	}
	else if (Percent >= BrokenThreshold)
	{
		NewState = EUWSanityState::Panicking;
	}
	else
	{
		NewState = EUWSanityState::Broken;
	}

	if (NewState != CurrentSanityState)
	{
		const EUWSanityState OldState = CurrentSanityState;
		CurrentSanityState = NewState;
		OnSanityStateChanged.Broadcast(NewState, OldState);

		UE_LOG(LogUWGameplay, Log, TEXT("UWSanityComponent: %s sanity state %d → %d (%.1f%%)"),
			*GetOwner()->GetName(),
			static_cast<int32>(OldState),
			static_cast<int32>(NewState),
			Percent);
	}
}
