// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWFishingComponent.h"
#include "Objects/UWFishingSpot.h"
#include "UWObjects.h"

UUWFishingComponent::UUWFishingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // Only tick when actively fishing
}

void UUWFishingComponent::BeginPlay()
{
	Super::BeginPlay();

	// Initialize RNG
	if (RandomSeed != 0)
	{
		FishingRNG.Initialize(RandomSeed);
	}
	else
	{
		FishingRNG.GenerateNewSeed();
	}
}

void UUWFishingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	switch (FishingState)
	{
	case EUWFishingState::Casting:
		TickCasting(DeltaTime);
		break;

	case EUWFishingState::Waiting:
		TickWaiting(DeltaTime);
		break;

	case EUWFishingState::Hooked:
		TickHooked(DeltaTime);
		break;

	case EUWFishingState::Reeling:
		TickReeling(DeltaTime);
		break;

	default:
		// Idle, Caught, Failed — no tick needed, disable
		SetComponentTickEnabled(false);
		break;
	}
}

// ========== Actions ==========

bool UUWFishingComponent::StartCasting(AUWFishingSpot* Spot)
{
	if (!Spot)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("FishingComponent: StartCasting called with null spot"));
		return false;
	}

	if (FishingState != EUWFishingState::Idle)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Cannot cast — already in state %d"),
			static_cast<int32>(FishingState));
		return false;
	}

	if (!Spot->CanStartFishing(GetOwner()))
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Spot %s rejected fishing"), *Spot->GetName());
		return false;
	}

	if (!Spot->RegisterFisher(GetOwner()))
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Failed to register at spot %s"), *Spot->GetName());
		return false;
	}

	CurrentSpot = Spot;
	CastTimer = 0.0f;
	WaitTimer = 0.0f;
	bMinWaitElapsed = false;
	ReelProgress = 0.0f;
	ReelTension = 0.0f;
	bIsReeling = false;
	HookedFish = FUWFishEntry();
	CaughtFishSize = 0.0f;

	// Pre-calculate guaranteed bite time
	GuaranteedBiteTime = FishingRNG.FRandRange(Spot->MinWaitTime, Spot->MaxWaitTime);

	SetFishingState(EUWFishingState::Casting);
	SetComponentTickEnabled(true);

	K2_OnCastStarted();

	UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Cast started at %s (bite guaranteed by %.1fs)"),
		*Spot->GetName(), GuaranteedBiteTime);

	return true;
}

void UUWFishingComponent::SetReeling(bool bReel)
{
	bIsReeling = bReel;
}

bool UUWFishingComponent::HookFish()
{
	if (FishingState != EUWFishingState::Hooked)
	{
		return false;
	}

	// Successful hook — transition to reeling
	ReelProgress = 0.05f; // Small starting progress reward for timing the hook
	ReelTension = 0.0f;
	ReelTimer = 0.0f;
	bIsReeling = false;

	// Calculate fish resistance from difficulty (0-1 → scales all difficulty parameters)
	FishResistance = HookedFish.Difficulty;

	SetFishingState(EUWFishingState::Reeling);

	UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Hooked! Fish '%s' (difficulty: %.2f)"),
		*HookedFish.FishID.ToString(), HookedFish.Difficulty);

	return true;
}

void UUWFishingComponent::CancelFishing()
{
	if (FishingState == EUWFishingState::Idle)
	{
		return;
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Fishing cancelled from state %d"),
		static_cast<int32>(FishingState));

	CleanupFishingState();
	SetFishingState(EUWFishingState::Idle);
}

float UUWFishingComponent::GetFishResistance() const
{
	return FishResistance;
}

// ========== Tick Phases ==========

void UUWFishingComponent::TickCasting(float DeltaTime)
{
	CastTimer += DeltaTime;

	if (CastTimer >= CastDuration)
	{
		OnCastComplete();
	}
}

void UUWFishingComponent::TickWaiting(float DeltaTime)
{
	if (!CurrentSpot)
	{
		CancelFishing();
		return;
	}

	WaitTimer += DeltaTime;

	// Check minimum wait time
	if (!bMinWaitElapsed && WaitTimer >= CurrentSpot->MinWaitTime)
	{
		bMinWaitElapsed = true;
	}

	// Guaranteed bite at max wait time
	if (WaitTimer >= GuaranteedBiteTime)
	{
		OnBite();
		return;
	}

	// Random bite chance (only after minimum wait)
	if (bMinWaitElapsed)
	{
		const float BiteRoll = FishingRNG.FRandRange(0.0f, 1.0f);
		if (BiteRoll < CurrentSpot->BiteChancePerSecond * DeltaTime)
		{
			OnBite();
		}
	}
}

void UUWFishingComponent::TickHooked(float DeltaTime)
{
	HookTimer += DeltaTime;

	if (HookTimer >= HookReactionWindow)
	{
		// Player missed the hook window — fish escapes
		UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Hook window expired (%.1fs)"), HookReactionWindow);
		FishEscaped();
	}
}

void UUWFishingComponent::TickReeling(float DeltaTime)
{
	/*
	 * REEL MINIGAME DESIGN
	 * ====================
	 * The core tension: reel in to gain progress, but tension builds.
	 * Release to let tension drop, but the fish fights back reducing progress.
	 * The balance point between reeling and releasing creates the gameplay.
	 *
	 * Difficulty scaling (from fish Difficulty 0-1):
	 *  - Higher difficulty → tension builds faster while reeling
	 *  - Higher difficulty → fish fights back harder when released
	 *  - Higher difficulty → reel speed is slightly reduced
	 *  - Higher difficulty → fish has random "surge" events that spike tension
	 *
	 * Tension has natural wobble via sine to feel organic (fish is alive, pulling).
	 */

	const float Difficulty = FMath::Clamp(FishResistance, 0.0f, 1.0f);

	// Difficulty-scaled parameters
	const float EffectiveReelSpeed = BaseReelSpeed * FMath::Lerp(1.0f, 0.6f, Difficulty);
	const float EffectiveTensionBuild = BaseTensionBuildRate * FMath::Lerp(0.7f, 1.8f, Difficulty);
	const float EffectiveFightBack = BaseFishFightBackRate * FMath::Lerp(0.5f, 2.0f, Difficulty);

	// Natural fish resistance oscillation — simulates the fish pulling and relaxing
	const float Time = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	const float FishPull = FMath::Sin(Time * (2.0f + Difficulty * 3.0f)) * 0.5f + 0.5f; // 0-1 wave
	const float SurgeChance = Difficulty * 0.15f; // Higher difficulty = more surges

	if (bIsReeling)
	{
		// ---- REELING IN ----
		// Progress increases
		ReelProgress += EffectiveReelSpeed * DeltaTime;

		// Tension builds (faster when fish is pulling hard)
		const float TensionBuild = EffectiveTensionBuild * (1.0f + FishPull * Difficulty * 0.5f);
		ReelTension += TensionBuild * DeltaTime;

		// Random tension surge (fish panic)
		const float SurgeRoll = FishingRNG.FRandRange(0.0f, 1.0f);
		if (SurgeRoll < SurgeChance * DeltaTime)
		{
			const float SurgeAmount = FishingRNG.FRandRange(0.05f, 0.15f) * (1.0f + Difficulty);
			ReelTension += SurgeAmount;

			UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Fish surge! Tension +%.2f"), SurgeAmount);
		}
	}
	else
	{
		// ---- RELEASING / NOT REELING ----
		// Tension decays
		ReelTension -= TensionDecayRate * DeltaTime;

		// Fish fights back — pulls progress down
		const float FightBack = EffectiveFightBack * (0.5f + FishPull * 0.5f);
		ReelProgress -= FightBack * DeltaTime;
	}

	// Clamp values
	ReelProgress = FMath::Clamp(ReelProgress, 0.0f, 1.0f);
	ReelTension = FMath::Clamp(ReelTension, 0.0f, 1.0f);

	// Broadcast progress for UI
	OnReelProgressChanged.Broadcast(this, ReelProgress, ReelTension);
	K2_OnReelProgressChanged(ReelProgress, ReelTension);

	// ---- Check win/lose conditions ----

	// Line break — tension too high
	if (ReelTension >= 1.0f)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Line snapped! (tension reached 1.0)"));
		FishEscaped();
		return;
	}

	// Fish caught — progress complete
	if (ReelProgress >= 1.0f)
	{
		CompleteCatch();
		return;
	}

	// Track time in reel phase for grace period
	ReelTimer += DeltaTime;

	// Fish escapes — progress depleted while reeling (only if we had some progress)
	// Give a small grace period: only fail if we've been reeling for at least a moment
	if (ReelProgress <= 0.0f && ReelTimer > 1.0f)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Fish pulled free! (progress depleted)"));
		FishEscaped();
		return;
	}
}

// ========== State Transitions ==========

void UUWFishingComponent::SetFishingState(EUWFishingState NewState)
{
	if (FishingState == NewState)
	{
		return;
	}

	const EUWFishingState OldState = FishingState;
	FishingState = NewState;

	OnFishingStateChanged.Broadcast(this, NewState);
	K2_OnFishingStateChanged(NewState);

	UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: State %d → %d"),
		static_cast<int32>(OldState), static_cast<int32>(NewState));
}

void UUWFishingComponent::OnCastComplete()
{
	SetFishingState(EUWFishingState::Waiting);

	UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Cast complete, now waiting for bite..."));
}

void UUWFishingComponent::OnBite()
{
	if (!CurrentSpot)
	{
		CancelFishing();
		return;
	}

	// Select a fish from the spot
	FUWFishEntry SelectedFish;
	if (!CurrentSpot->SelectFish(FishingRNG, SelectedFish))
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: No fish available at spot"));
		CancelFishing();
		return;
	}

	HookedFish = SelectedFish;

	// Roll the size
	CaughtFishSize = FishingRNG.FRandRange(HookedFish.MinSize, HookedFish.MaxSize);

	// Reset hook timer
	HookTimer = 0.0f;

	SetFishingState(EUWFishingState::Hooked);

	// Notify UI — this is the "!" moment
	OnFishBite.Broadcast(this);
	K2_OnFishBite();

	UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: BITE! Fish '%s' (%.1f cm, difficulty %.2f)"),
		*HookedFish.FishID.ToString(), CaughtFishSize, HookedFish.Difficulty);
}

void UUWFishingComponent::CompleteCatch()
{
	SetFishingState(EUWFishingState::Caught);
	SetComponentTickEnabled(false);

	TotalCaught++;

	// Notify the fishing spot
	if (CurrentSpot)
	{
		CurrentSpot->NotifyFishCaught(GetOwner(), HookedFish);
	}

	// Broadcast catch event
	OnFishCaught.Broadcast(this, HookedFish, CaughtFishSize);
	K2_OnFishCaught(HookedFish, CaughtFishSize);

	UE_LOG(LogUWObjects, Log, TEXT("FishingComponent: CAUGHT '%s' (%.1f cm, %d XP, %d value) — total caught: %d"),
		*HookedFish.DisplayName.ToString(), CaughtFishSize,
		HookedFish.BaseXP, HookedFish.BaseValue, TotalCaught);

	// Unregister from spot but keep CurrentSpot valid for UI to read
	if (CurrentSpot)
	{
		CurrentSpot->UnregisterFisher(GetOwner());
	}

	// Auto-return to idle after a brief delay for the catch celebration
	// (UI can listen to OnFishCaught and call CancelFishing when ready,
	//  or it transitions automatically)
	// For now, immediately transition to Idle for simplicity
	CurrentSpot = nullptr;
	bIsReeling = false;
	SetFishingState(EUWFishingState::Idle);
}

void UUWFishingComponent::FishEscaped()
{
	SetFishingState(EUWFishingState::Failed);
	SetComponentTickEnabled(false);

	// Broadcast escape event
	OnFishEscaped.Broadcast(this, HookedFish);
	K2_OnFishEscaped(HookedFish);

	UE_LOG(LogUWObjects, Verbose, TEXT("FishingComponent: Fish '%s' escaped!"),
		*HookedFish.FishID.ToString());

	CleanupFishingState();
	SetFishingState(EUWFishingState::Idle);
}

void UUWFishingComponent::CleanupFishingState()
{
	if (CurrentSpot)
	{
		CurrentSpot->UnregisterFisher(GetOwner());
		CurrentSpot = nullptr;
	}

	HookedFish = FUWFishEntry();
	ReelProgress = 0.0f;
	ReelTension = 0.0f;
	CastTimer = 0.0f;
	WaitTimer = 0.0f;
	HookTimer = 0.0f;
	ReelTimer = 0.0f;
	FishResistance = 0.5f;
	bIsReeling = false;
	bMinWaitElapsed = false;

	SetComponentTickEnabled(false);
}
