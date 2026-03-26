// Copyright NALWorlds Team. All Rights Reserved.

#include "Feedback/UWFeedbackSubsystem.h"
#include "Feedback/UWJuiceProfile.h"
#include "Core/UWCoreDelegates.h"
#include "UWGameplay.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraShakeBase.h"
#include "Engine/Scene.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Modules/ModuleManager.h"
#include "UObject/FieldIterator.h"

// ============================================================================
// Internal: runtime-resolved camera shake class
// ============================================================================

namespace UWFeedbackInternal
{
	/**
	 * Lazily finds a concrete camera shake class from the EngineCameras plugin.
	 * Returns nullptr if not available (extremely unlikely in any real UE project).
	 */
	static TSubclassOf<UCameraShakeBase> GetDefaultShakeClass()
	{
		static TWeakObjectPtr<UClass> CachedClass;

		if (CachedClass.IsValid())
		{
			return CachedClass.Get();
		}

		// Try DefaultCameraShakeBase first (uses Perlin noise pattern internally)
		UClass* Found = FindObject<UClass>(nullptr, TEXT("/Script/EngineCameras.DefaultCameraShakeBase"));
		if (!Found)
		{
			// Fallback — try to load it
			Found = StaticLoadClass(UCameraShakeBase::StaticClass(), nullptr,
				TEXT("/Script/EngineCameras.DefaultCameraShakeBase"), nullptr, LOAD_Quiet);
		}

		if (Found)
		{
			CachedClass = Found;
		}
		else
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("FeedbackSubsystem: Could not find DefaultCameraShakeBase. Screen shake unavailable."));
		}

		return Found;
	}

	/**
	 * Lazily finds the NiagaraFunctionLibrary class for runtime particle spawning.
	 * Avoids compile-time dependency on the Niagara module.
	 */
	static UClass* GetNiagaraFunctionLibraryClass()
	{
		static TWeakObjectPtr<UClass> CachedClass;

		if (CachedClass.IsValid())
		{
			return CachedClass.Get();
		}

		UClass* Found = FindObject<UClass>(nullptr, TEXT("/Script/Niagara.NiagaraFunctionLibrary"));
		if (Found)
		{
			CachedClass = Found;
		}
		return Found;
	}
}

// ============================================================================
// Lifecycle
// ============================================================================

void UUWFeedbackSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	GlobalIntensityMultiplier = 1.0f;
	bFeedbackEnabled = true;
	bTimeDilationActive = false;
	BaseTimeDilation = 1.0f;

	// Subscribe to cross-module damage feedback delegate (publisher: AUWCharacter in UWCharacter module)
	FUWCoreDelegates::OnGameFeedbackRequested.AddUObject(this, &UUWFeedbackSubsystem::HandleGameFeedbackRequested);

	UE_LOG(LogUWGameplay, Log, TEXT("UWFeedbackSubsystem initialized."));
}

void UUWFeedbackSubsystem::Deinitialize()
{
	// Restore time dilation if we modified it
	if (bTimeDilationActive)
	{
		RestoreTimeDilation();
	}

	ActiveTimeDilations.Empty();
	ActiveCameraKicks.Empty();
	ActiveChromaticAberrations.Empty();
	ActiveFOVPunches.Empty();
	LastTriggerTimes.Empty();
	ActiveProfile = nullptr;

	FUWCoreDelegates::OnGameFeedbackRequested.RemoveAll(this);

	UE_LOG(LogUWGameplay, Log, TEXT("UWFeedbackSubsystem deinitialized."));
	Super::Deinitialize();
}

TStatId UUWFeedbackSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWFeedbackSubsystem, STATGROUP_Tickables);
}

// ============================================================================
// Tick
// ============================================================================

void UUWFeedbackSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bFeedbackEnabled)
	{
		return;
	}

	// Use unscaled (real) delta time for time-dilation management so
	// hit-stops and slow-motion durations are measured in wall-clock time.
	const float RealDelta = FApp::GetDeltaTime();

	TickTimeDilation(RealDelta);
	TickCameraKicks(DeltaTime);
	TickChromaticAberration(RealDelta);
	TickFOVPunches(RealDelta);
}

// ============================================================================
// Static Accessor
// ============================================================================

UUWFeedbackSubsystem* UUWFeedbackSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	return World->GetSubsystem<UUWFeedbackSubsystem>();
}

// ============================================================================
// Profile Management
// ============================================================================

void UUWFeedbackSubsystem::SetProfile(UUWJuiceProfile* NewProfile)
{
	ActiveProfile = NewProfile;

	if (NewProfile)
	{
		UE_LOG(LogUWGameplay, Log, TEXT("FeedbackSubsystem: Profile set to '%s' (%d rules)."),
		       *NewProfile->ProfileName.ToString(), NewProfile->Rules.Num());
	}
	else
	{
		UE_LOG(LogUWGameplay, Log, TEXT("FeedbackSubsystem: Profile cleared."));
	}
}

UUWJuiceProfile* UUWFeedbackSubsystem::GetProfile() const
{
	return ActiveProfile;
}

// ============================================================================
// Trigger Feedback
// ============================================================================

void UUWFeedbackSubsystem::TriggerFeedback(FGameplayTag EventTag, AActor* Instigator,
                                            AActor* Target, FVector Location)
{
	if (!bFeedbackEnabled || !ActiveProfile || !EventTag.IsValid())
	{
		return;
	}

	TArray<FUWFeedbackRule> MatchingRules = ActiveProfile->GetRulesForTag(EventTag);
	if (MatchingRules.Num() == 0)
	{
		return;
	}

	for (const FUWFeedbackRule& Rule : MatchingRules)
	{
		// Check cooldown
		if (IsRuleOnCooldown(Rule))
		{
			continue;
		}

		RecordRuleTrigger(Rule);

		// Gather target player controllers
		TArray<APlayerController*> TargetPCs = GatherTargetControllers(Rule, Instigator, Target);

		// Apply each effect to each target
		for (const FUWFeedbackEffect& Effect : Rule.Effects)
		{
			for (APlayerController* PC : TargetPCs)
			{
				if (PC)
				{
					ApplyEffectToPlayer(PC, Effect, Location);
				}
			}

			// Global effects (hit-stop, slow-motion) are applied once regardless of target count
			if (Effect.EffectType == EUWFeedbackType::HitStop)
			{
				ApplyHitStop(Effect.HitStop);
			}
			else if (Effect.EffectType == EUWFeedbackType::SlowMotion)
			{
				ApplySlowMotion(Effect.SlowMotion);
			}

			OnFeedbackTriggered.Broadcast(EventTag, Effect.EffectType);
		}
	}
}

// ============================================================================
// Individual Effect Execution
// ============================================================================

void UUWFeedbackSubsystem::ApplyScreenShake(APlayerController* PC,
                                             const FUWScreenShakeConfig& Config,
                                             FVector SourceLocation)
{
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}

	float EffectiveIntensity = Config.Intensity * GetEffectiveIntensity();
	if (EffectiveIntensity <= 0.0f)
	{
		return;
	}

	// Distance attenuation
	if (Config.bScaleWithDistance && Config.MaxDistance > 0.0f)
	{
		const APawn* Pawn = PC->GetPawn();
		if (Pawn)
		{
			const float Distance = FVector::Dist(Pawn->GetActorLocation(), SourceLocation);
			if (Distance >= Config.MaxDistance)
			{
				return; // Too far away
			}
			const float DistanceFactor = 1.0f - FMath::Clamp(Distance / Config.MaxDistance, 0.0f, 1.0f);
			EffectiveIntensity *= DistanceFactor;
		}
	}

	// Use runtime-resolved camera shake class from EngineCameras plugin.
	// This avoids a compile-time dependency while still providing proper shake.
	TSubclassOf<UCameraShakeBase> ShakeClass = UWFeedbackInternal::GetDefaultShakeClass();
	if (ShakeClass)
	{
		PC->PlayerCameraManager->StartCameraShake(ShakeClass, EffectiveIntensity);
	}
	else
	{
		UE_LOG(LogUWGameplay, Verbose,
		       TEXT("FeedbackSubsystem: Screen shake skipped — no camera shake class available."));
	}
}

void UUWFeedbackSubsystem::ApplyHitStop(const FUWHitStopConfig& Config)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Capture base dilation if not already overriding
	if (!bTimeDilationActive)
	{
		BaseTimeDilation = World->GetWorldSettings()->TimeDilation;
	}

	FActiveTimeDilation Entry;
	Entry.TargetDilation = FMath::Max(Config.TimeDilation, 0.001f); // Avoid true zero
	Entry.RemainingTime = Config.Duration;
	Entry.Phase = FActiveTimeDilation::EPhase::Sustain;
	Entry.bIsSlowMotion = false;
	ActiveTimeDilations.Add(Entry);

	bTimeDilationActive = true;

	// Apply immediately — lowest dilation wins
	float LowestDilation = BaseTimeDilation;
	for (const FActiveTimeDilation& TD : ActiveTimeDilations)
	{
		LowestDilation = FMath::Min(LowestDilation, TD.TargetDilation);
	}
	World->GetWorldSettings()->SetTimeDilation(LowestDilation);
}

void UUWFeedbackSubsystem::ApplyCameraKick(APlayerController* PC, const FUWCameraKickConfig& Config)
{
	if (!PC)
	{
		return;
	}

	const float Intensity = GetEffectiveIntensity();
	FVector ScaledDirection = Config.Direction * Intensity;

	// Apply the immediate kick as a control rotation offset
	// Direction.X = roll, Direction.Y = pitch, Direction.Z = yaw
	PC->AddPitchInput(ScaledDirection.Y);
	PC->AddYawInput(ScaledDirection.Z);

	// Track for smooth recovery
	FActiveCameraKick Kick;
	Kick.PC = PC;
	Kick.Direction = ScaledDirection;
	Kick.RecoverySpeed = Config.RecoverySpeed;
	ActiveCameraKicks.Add(Kick);
}

void UUWFeedbackSubsystem::ApplySlowMotion(const FUWSlowMotionConfig& Config)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Capture base dilation if not already overriding
	if (!bTimeDilationActive)
	{
		BaseTimeDilation = World->GetWorldSettings()->TimeDilation;
	}

	FActiveTimeDilation Entry;
	Entry.TargetDilation = FMath::Max(Config.TimeDilation, 0.001f);
	Entry.bIsSlowMotion = true;
	Entry.Phase = (Config.RampInTime > 0.0f)
		? FActiveTimeDilation::EPhase::RampIn
		: FActiveTimeDilation::EPhase::Sustain;
	Entry.RampInTime = Config.RampInTime;
	Entry.RampOutTime = Config.RampOutTime;
	Entry.TotalSustainTime = Config.Duration - Config.RampInTime - Config.RampOutTime;
	Entry.RemainingTime = Config.Duration;
	Entry.PhaseElapsed = 0.0f;

	// Ensure sustain time is non-negative
	if (Entry.TotalSustainTime < 0.0f)
	{
		Entry.TotalSustainTime = 0.0f;
	}

	ActiveTimeDilations.Add(Entry);
	bTimeDilationActive = true;
}

void UUWFeedbackSubsystem::SpawnParticleBurst(UObject* System, FVector Location, FRotator Rotation)
{
	UWorld* World = GetWorld();
	if (!World || !System)
	{
		return;
	}

	// Validate that System is actually a UNiagaraSystem (runtime type check without compile-time include).
	{
		static const FName NiagaraSystemClassName(TEXT("NiagaraSystem"));
		bool bIsNiagaraSystem = false;
		for (const UClass* Class = System->GetClass(); Class; Class = Class->GetSuperClass())
		{
			if (Class->GetFName() == NiagaraSystemClassName)
			{
				bIsNiagaraSystem = true;
				break;
			}
		}
		if (!bIsNiagaraSystem)
		{
			UE_LOG(LogUWGameplay, Warning,
			       TEXT("FeedbackSubsystem: SpawnParticleBurst requires a UNiagaraSystem, got '%s'."),
			       *System->GetClass()->GetName());
			return;
		}
	}

	// Spawn via UNiagaraFunctionLibrary::SpawnSystemAtLocation using runtime reflection.
	// This avoids a compile-time dependency on the Niagara module while still working
	// when Niagara is loaded (which it always is, since UWCombat depends on it).
	UClass* NiagaraLibClass = UWFeedbackInternal::GetNiagaraFunctionLibraryClass();
	if (!NiagaraLibClass)
	{
		UE_LOG(LogUWGameplay, Verbose,
		       TEXT("FeedbackSubsystem: Particle burst skipped — Niagara module not loaded."));
		return;
	}

	UFunction* SpawnFunc = NiagaraLibClass->FindFunctionByName(TEXT("SpawnSystemAtLocation"));
	if (!SpawnFunc)
	{
		UE_LOG(LogUWGameplay, Warning,
		       TEXT("FeedbackSubsystem: SpawnSystemAtLocation not found on NiagaraFunctionLibrary."));
		return;
	}

	// Invoke via UFunction reflection using property-driven parameter setup.
	// This is safe across engine versions — avoids manual struct layout assumptions.
	uint8* ParamBuffer = static_cast<uint8*>(FMemory_Alloca_Aligned(SpawnFunc->ParmsSize, SpawnFunc->GetMinAlignment()));
	FMemory::Memzero(ParamBuffer, SpawnFunc->ParmsSize);

	// Initialize all properties to their defaults
	for (TFieldIterator<FProperty> It(SpawnFunc); It && (It->PropertyFlags & CPF_Parm); ++It)
	{
		It->InitializeValue_InContainer(ParamBuffer);
	}

	// Set parameters by name
	for (TFieldIterator<FProperty> It(SpawnFunc); It && (It->PropertyFlags & CPF_Parm); ++It)
	{
		FProperty* Prop = *It;
		const FName PropName = Prop->GetFName();

		if (PropName == TEXT("WorldContextObject"))
		{
			*Prop->ContainerPtrToValuePtr<const UObject*>(ParamBuffer) = World;
		}
		else if (PropName == TEXT("SystemTemplate"))
		{
			*Prop->ContainerPtrToValuePtr<UObject*>(ParamBuffer) = System;
		}
		else if (PropName == TEXT("Location"))
		{
			*Prop->ContainerPtrToValuePtr<FVector>(ParamBuffer) = Location;
		}
		else if (PropName == TEXT("Rotation"))
		{
			*Prop->ContainerPtrToValuePtr<FRotator>(ParamBuffer) = Rotation;
		}
		else if (PropName == TEXT("Scale"))
		{
			*Prop->ContainerPtrToValuePtr<FVector>(ParamBuffer) = FVector(1.0f);
		}
		else if (PropName == TEXT("bAutoDestroy"))
		{
			*Prop->ContainerPtrToValuePtr<bool>(ParamBuffer) = true;
		}
		else if (PropName == TEXT("bAutoActivate"))
		{
			*Prop->ContainerPtrToValuePtr<bool>(ParamBuffer) = true;
		}
	}

	NiagaraLibClass->GetDefaultObject()->ProcessEvent(SpawnFunc, ParamBuffer);

	// Destroy property values
	for (TFieldIterator<FProperty> It(SpawnFunc); It && (It->PropertyFlags & CPF_Parm); ++It)
	{
		It->DestroyValue_InContainer(ParamBuffer);
	}
}

void UUWFeedbackSubsystem::PlayFeedbackSound(USoundBase* Sound, FVector Location)
{
	UWorld* World = GetWorld();
	if (!World || !Sound)
	{
		return;
	}

	UGameplayStatics::PlaySoundAtLocation(World, Sound, Location);
}

void UUWFeedbackSubsystem::ApplyChromaticAberration(APlayerController* PC, float Intensity, float Duration)
{
	if (!PC || Intensity <= 0.0f || Duration <= 0.0f)
	{
		return;
	}

	const float ScaledIntensity = Intensity * GetEffectiveIntensity();

	FActiveChromaticAberration CA;
	CA.PC = PC;
	CA.Intensity = ScaledIntensity;
	CA.RemainingTime = Duration;
	CA.TotalDuration = Duration;
	ActiveChromaticAberrations.Add(CA);

	// Immediate application via camera manager's post-process settings
	if (PC->PlayerCameraManager)
	{
		FPostProcessSettings PPSettings;
		PPSettings.bOverride_SceneFringeIntensity = true;
		PPSettings.SceneFringeIntensity = ScaledIntensity;
		PC->PlayerCameraManager->AddCachedPPBlend(PPSettings, 1.0f);
	}
}

void UUWFeedbackSubsystem::ApplyFOVPunch(APlayerController* PC, float Amount, float Duration)
{
	if (!PC || !PC->PlayerCameraManager || Duration <= 0.0f)
	{
		return;
	}

	const float ScaledAmount = Amount * GetEffectiveIntensity();

	FActiveFOVPunch Punch;
	Punch.PC = PC;
	Punch.Amount = ScaledAmount;
	Punch.RemainingTime = Duration;
	Punch.TotalDuration = Duration;
	Punch.CurrentOffset = ScaledAmount;
	ActiveFOVPunches.Add(Punch);

	// Apply initial FOV offset
	PC->PlayerCameraManager->SetFOV(PC->PlayerCameraManager->GetFOVAngle() + ScaledAmount);
}

void UUWFeedbackSubsystem::ApplyRumble(APlayerController* PC, float Intensity, float Duration)
{
	if (!PC || Intensity <= 0.0f || Duration <= 0.0f)
	{
		return;
	}

	const float ScaledIntensity = FMath::Clamp(Intensity * GetEffectiveIntensity(), 0.0f, 1.0f);

	// Use the non-latent overload of PlayDynamicForceFeedback.
	// Plays rumble on all four haptic channels at the requested intensity.
	PC->PlayDynamicForceFeedback(
		ScaledIntensity,
		Duration,
		true,    // bAffectsLeftLarge
		true,    // bAffectsLeftSmall
		true,    // bAffectsRightLarge
		true,    // bAffectsRightSmall
		EDynamicForceFeedbackAction::Start
	);
}

// ============================================================================
// Global Settings
// ============================================================================

void UUWFeedbackSubsystem::SetGlobalIntensity(float NewMultiplier)
{
	GlobalIntensityMultiplier = FMath::Max(NewMultiplier, 0.0f);
	UE_LOG(LogUWGameplay, Verbose, TEXT("FeedbackSubsystem: Global intensity set to %.2f"), GlobalIntensityMultiplier);
}

void UUWFeedbackSubsystem::EnableFeedback(bool bEnable)
{
	bFeedbackEnabled = bEnable;

	if (!bEnable && bTimeDilationActive)
	{
		// Immediately restore time dilation when disabling
		RestoreTimeDilation();
		ActiveTimeDilations.Empty();
		bTimeDilationActive = false;
	}

	UE_LOG(LogUWGameplay, Log, TEXT("FeedbackSubsystem: Feedback %s."),
	       bEnable ? TEXT("enabled") : TEXT("disabled"));
}

// ============================================================================
// Time Dilation Tick
// ============================================================================

void UUWFeedbackSubsystem::TickTimeDilation(float RealDeltaTime)
{
	if (ActiveTimeDilations.Num() == 0)
	{
		if (bTimeDilationActive)
		{
			RestoreTimeDilation();
			bTimeDilationActive = false;
		}
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Process each active dilation effect
	for (int32 i = ActiveTimeDilations.Num() - 1; i >= 0; --i)
	{
		FActiveTimeDilation& TD = ActiveTimeDilations[i];
		TD.RemainingTime -= RealDeltaTime;

		if (TD.bIsSlowMotion)
		{
			TD.PhaseElapsed += RealDeltaTime;

			switch (TD.Phase)
			{
			case FActiveTimeDilation::EPhase::RampIn:
				if (TD.PhaseElapsed >= TD.RampInTime)
				{
					TD.Phase = FActiveTimeDilation::EPhase::Sustain;
					TD.PhaseElapsed = 0.0f;
				}
				break;

			case FActiveTimeDilation::EPhase::Sustain:
				if (TD.PhaseElapsed >= TD.TotalSustainTime)
				{
					TD.Phase = (TD.RampOutTime > 0.0f)
						? FActiveTimeDilation::EPhase::RampOut
						: FActiveTimeDilation::EPhase::Done;
					TD.PhaseElapsed = 0.0f;
				}
				break;

			case FActiveTimeDilation::EPhase::RampOut:
				if (TD.PhaseElapsed >= TD.RampOutTime)
				{
					TD.Phase = FActiveTimeDilation::EPhase::Done;
				}
				break;

			case FActiveTimeDilation::EPhase::Done:
				break;
			}
		}

		if (TD.RemainingTime <= 0.0f || TD.Phase == FActiveTimeDilation::EPhase::Done)
		{
			ActiveTimeDilations.RemoveAt(i);
		}
	}

	// Calculate the effective time dilation from all active effects
	if (ActiveTimeDilations.Num() == 0)
	{
		RestoreTimeDilation();
		bTimeDilationActive = false;
		return;
	}

	float EffectiveDilation = BaseTimeDilation;

	for (const FActiveTimeDilation& TD : ActiveTimeDilations)
	{
		float CurrentDilation = TD.TargetDilation;

		if (TD.bIsSlowMotion)
		{
			switch (TD.Phase)
			{
			case FActiveTimeDilation::EPhase::RampIn:
			{
				const float Alpha = (TD.RampInTime > 0.0f)
					? FMath::Clamp(TD.PhaseElapsed / TD.RampInTime, 0.0f, 1.0f)
					: 1.0f;
				CurrentDilation = FMath::Lerp(BaseTimeDilation, TD.TargetDilation, Alpha);
				break;
			}

			case FActiveTimeDilation::EPhase::Sustain:
				CurrentDilation = TD.TargetDilation;
				break;

			case FActiveTimeDilation::EPhase::RampOut:
			{
				const float Alpha = (TD.RampOutTime > 0.0f)
					? FMath::Clamp(TD.PhaseElapsed / TD.RampOutTime, 0.0f, 1.0f)
					: 1.0f;
				CurrentDilation = FMath::Lerp(TD.TargetDilation, BaseTimeDilation, Alpha);
				break;
			}

			case FActiveTimeDilation::EPhase::Done:
				CurrentDilation = BaseTimeDilation;
				break;
			}
		}

		// Lowest dilation wins (strongest slow-down takes priority)
		EffectiveDilation = FMath::Min(EffectiveDilation, CurrentDilation);
	}

	World->GetWorldSettings()->SetTimeDilation(FMath::Max(EffectiveDilation, 0.001f));
}

// ============================================================================
// Camera Kick Tick
// ============================================================================

void UUWFeedbackSubsystem::TickCameraKicks(float DeltaTime)
{
	for (int32 i = ActiveCameraKicks.Num() - 1; i >= 0; --i)
	{
		FActiveCameraKick& Kick = ActiveCameraKicks[i];

		if (!Kick.PC.IsValid())
		{
			ActiveCameraKicks.RemoveAt(i);
			continue;
		}

		// Recover toward zero using exponential decay
		const float DecayFactor = FMath::Exp(-Kick.RecoverySpeed * DeltaTime);
		FVector PreviousDirection = Kick.Direction;
		Kick.Direction *= DecayFactor;

		// Apply the recovery delta as a counter-rotation
		FVector RecoveryDelta = PreviousDirection - Kick.Direction;
		Kick.PC->AddPitchInput(-RecoveryDelta.Y);
		Kick.PC->AddYawInput(-RecoveryDelta.Z);

		// Remove when the kick is negligibly small
		if (Kick.Direction.SizeSquared() < 0.001f)
		{
			ActiveCameraKicks.RemoveAt(i);
		}
	}
}

// ============================================================================
// Chromatic Aberration Tick
// ============================================================================

void UUWFeedbackSubsystem::TickChromaticAberration(float DeltaTime)
{
	for (int32 i = ActiveChromaticAberrations.Num() - 1; i >= 0; --i)
	{
		FActiveChromaticAberration& CA = ActiveChromaticAberrations[i];

		if (!CA.PC.IsValid() || !CA.PC->PlayerCameraManager)
		{
			ActiveChromaticAberrations.RemoveAt(i);
			continue;
		}

		CA.RemainingTime -= DeltaTime;

		if (CA.RemainingTime <= 0.0f)
		{
			// Restore: clear the chromatic aberration override
			FPostProcessSettings PPSettings;
			PPSettings.bOverride_SceneFringeIntensity = true;
			PPSettings.SceneFringeIntensity = 0.0f;
			CA.PC->PlayerCameraManager->AddCachedPPBlend(PPSettings, 1.0f);

			ActiveChromaticAberrations.RemoveAt(i);
			continue;
		}

		// Fade out linearly
		const float Alpha = FMath::Clamp(CA.RemainingTime / CA.TotalDuration, 0.0f, 1.0f);
		const float FadedIntensity = CA.Intensity * Alpha;

		FPostProcessSettings PPSettings;
		PPSettings.bOverride_SceneFringeIntensity = true;
		PPSettings.SceneFringeIntensity = FadedIntensity;
		CA.PC->PlayerCameraManager->AddCachedPPBlend(PPSettings, 1.0f);
	}
}

// ============================================================================
// FOV Punch Tick
// ============================================================================

void UUWFeedbackSubsystem::TickFOVPunches(float DeltaTime)
{
	for (int32 i = ActiveFOVPunches.Num() - 1; i >= 0; --i)
	{
		FActiveFOVPunch& Punch = ActiveFOVPunches[i];

		if (!Punch.PC.IsValid() || !Punch.PC->PlayerCameraManager)
		{
			ActiveFOVPunches.RemoveAt(i);
			continue;
		}

		Punch.RemainingTime -= DeltaTime;

		if (Punch.RemainingTime <= 0.0f)
		{
			// Remove any remaining FOV offset
			if (FMath::Abs(Punch.CurrentOffset) > KINDA_SMALL_NUMBER)
			{
				Punch.PC->PlayerCameraManager->SetFOV(
					Punch.PC->PlayerCameraManager->GetFOVAngle() - Punch.CurrentOffset
				);
			}
			ActiveFOVPunches.RemoveAt(i);
			continue;
		}

		// Smoothly ramp the offset back to zero
		const float Alpha = FMath::Clamp(Punch.RemainingTime / Punch.TotalDuration, 0.0f, 1.0f);
		const float NewOffset = Punch.Amount * Alpha;
		const float OffsetDelta = NewOffset - Punch.CurrentOffset;

		Punch.PC->PlayerCameraManager->SetFOV(
			Punch.PC->PlayerCameraManager->GetFOVAngle() + OffsetDelta
		);
		Punch.CurrentOffset = NewOffset;
	}
}

// ============================================================================
// Cooldown
// ============================================================================

bool UUWFeedbackSubsystem::IsRuleOnCooldown(const FUWFeedbackRule& Rule) const
{
	if (Rule.Cooldown <= 0.0f)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const double* LastTime = LastTriggerTimes.Find(Rule.TriggerTag);
	if (!LastTime)
	{
		return false;
	}

	return (World->GetTimeSeconds() - *LastTime) < Rule.Cooldown;
}

void UUWFeedbackSubsystem::RecordRuleTrigger(const FUWFeedbackRule& Rule)
{
	if (Rule.Cooldown > 0.0f)
	{
		const UWorld* World = GetWorld();
		if (World)
		{
			LastTriggerTimes.FindOrAdd(Rule.TriggerTag) = World->GetTimeSeconds();
		}
	}
}

// ============================================================================
// Helpers
// ============================================================================

float UUWFeedbackSubsystem::GetEffectiveIntensity() const
{
	float ProfileMultiplier = 1.0f;
	if (ActiveProfile)
	{
		ProfileMultiplier = ActiveProfile->GlobalIntensityMultiplier;
	}
	return GlobalIntensityMultiplier * ProfileMultiplier;
}

void UUWFeedbackSubsystem::ApplyEffectToPlayer(APlayerController* PC,
                                                const FUWFeedbackEffect& Effect,
                                                FVector Location)
{
	switch (Effect.EffectType)
	{
	case EUWFeedbackType::ScreenShake:
		ApplyScreenShake(PC, Effect.ScreenShake, Location);
		break;

	case EUWFeedbackType::CameraKick:
		ApplyCameraKick(PC, Effect.CameraKick);
		break;

	case EUWFeedbackType::ParticleBurst:
	{
		// Load the soft-referenced Niagara system via FSoftObjectPath::TryLoad().
		// Avoids needing UNiagaraSystem's full definition (TSoftObjectPtr<T>::LoadSynchronous
		// uses Cast<T> which requires a complete type).
		UObject* LoadedSystem = Effect.ParticleSystem.ToSoftObjectPath().TryLoad();
		if (LoadedSystem)
		{
			SpawnParticleBurst(LoadedSystem, Location, FRotator::ZeroRotator);
		}
		break;
	}

	case EUWFeedbackType::SoundCue:
	{
		USoundBase* Sound = Effect.SoundCue.LoadSynchronous();
		if (Sound)
		{
			PlayFeedbackSound(Sound, Location);
		}
		break;
	}

	case EUWFeedbackType::ChromaticAberration:
		ApplyChromaticAberration(PC, Effect.ChromaticAberrationIntensity,
		                         Effect.ChromaticAberrationDuration);
		break;

	case EUWFeedbackType::FOVPunch:
		ApplyFOVPunch(PC, Effect.FOVPunchAmount, Effect.FOVPunchDuration);
		break;

	case EUWFeedbackType::Rumble:
		ApplyRumble(PC, Effect.RumbleIntensity, Effect.RumbleDuration);
		break;

	case EUWFeedbackType::HitStop:
		// Handled globally in TriggerFeedback (not per-player)
		break;

	case EUWFeedbackType::SlowMotion:
		// Handled globally in TriggerFeedback (not per-player)
		break;
	}
}

TArray<APlayerController*> UUWFeedbackSubsystem::GatherTargetControllers(
	const FUWFeedbackRule& Rule, AActor* Instigator, AActor* Target) const
{
	TArray<APlayerController*> Result;
	const UWorld* World = GetWorld();
	if (!World)
	{
		return Result;
	}

	if (Rule.bAffectAll)
	{
		// All player controllers in the world
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (PC)
			{
				Result.AddUnique(PC);
			}
		}
		return Result;
	}

	if (Rule.bAffectInstigator && Instigator)
	{
		if (APawn* Pawn = Cast<APawn>(Instigator))
		{
			if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
			{
				Result.AddUnique(PC);
			}
		}
		else if (APlayerController* PC = Cast<APlayerController>(Instigator))
		{
			Result.AddUnique(PC);
		}
	}

	if (Rule.bAffectTarget && Target)
	{
		if (APawn* Pawn = Cast<APawn>(Target))
		{
			if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
			{
				Result.AddUnique(PC);
			}
		}
		else if (APlayerController* PC = Cast<APlayerController>(Target))
		{
			Result.AddUnique(PC);
		}
	}

	// If no specific targets were found, fall back to the first local player
	if (Result.Num() == 0)
	{
		APlayerController* PC = World->GetFirstPlayerController();
		if (PC)
		{
			Result.Add(PC);
		}
	}

	return Result;
}

void UUWFeedbackSubsystem::RestoreTimeDilation()
{
	UWorld* World = GetWorld();
	if (World && World->GetWorldSettings())
	{
		World->GetWorldSettings()->SetTimeDilation(BaseTimeDilation);
	}
}

// ============================================================================
// Cross-module delegate handler
// ============================================================================

void UUWFeedbackSubsystem::HandleGameFeedbackRequested(FGameplayTag EventTag, AActor* Instigator, AActor* Target, FVector Location)
{
	TriggerFeedback(EventTag, Instigator, Target, Location);
}
