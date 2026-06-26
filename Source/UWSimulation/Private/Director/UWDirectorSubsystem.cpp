// Copyright NALWorlds Team. All Rights Reserved.

#include "Director/UWDirectorSubsystem.h"
#include "Director/UWDirectorIncident.h"

#include "UWSimulationTypes.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogUWDirector, Log, All);

namespace UWDirector_Internal
{
	// ── Reflection helpers ─────────────────────────────────────────────
	// UWPsych and UWSocial both depend on UWSimulation, so UWSimulation
	// cannot link against either.  Resolve UClass* lazily via FindObject and
	// read attribute / subsystem state via UProperty reflection.

	/** Find the UWPsychEmotionComponent UClass once and cache it. */
	static UClass* GetEmotionComponentClass()
	{
		static UClass* CachedClass = nullptr;
		static bool bLookedUp = false;
		if (!bLookedUp)
		{
			CachedClass = FindObject<UClass>(nullptr, TEXT("/Script/UWPsych.UWPsychEmotionComponent"));
			bLookedUp = true;
		}
		return CachedClass;
	}

	/** Find the UWEmotionAttributeSet UClass once and cache it. */
	static UClass* GetEmotionAttributeSetClass()
	{
		static UClass* CachedClass = nullptr;
		static bool bLookedUp = false;
		if (!bLookedUp)
		{
			CachedClass = FindObject<UClass>(nullptr, TEXT("/Script/UWPsych.UWEmotionAttributeSet"));
			bLookedUp = true;
		}
		return CachedClass;
	}

	/** Find the AbilitySystemComponent UClass once and cache it. */
	static UClass* GetASCClass()
	{
		static UClass* CachedClass = nullptr;
		static bool bLookedUp = false;
		if (!bLookedUp)
		{
			CachedClass = FindObject<UClass>(nullptr, TEXT("/Script/GameplayAbilities.AbilitySystemComponent"));
			bLookedUp = true;
		}
		return CachedClass;
	}

	/** Find the UWFactionMatrixSubsystem UClass once and cache it. */
	static UClass* GetFactionMatrixClass()
	{
		static UClass* CachedClass = nullptr;
		static bool bLookedUp = false;
		if (!bLookedUp)
		{
			CachedClass = FindObject<UClass>(nullptr, TEXT("/Script/UWSocial.UWFactionMatrixSubsystem"));
			bLookedUp = true;
		}
		return CachedClass;
	}

	/**
	 * Read FGameplayAttributeData.CurrentValue from a named struct UPROPERTY on
	 * the given UAttributeSet-derived object. Returns false if the property or
	 * its nested CurrentValue field are missing.
	 */
	static bool ReadAttributeCurrentValue(UObject* AttribSet, const FName& AttribName, float& OutValue)
	{
		if (!AttribSet) return false;
		FStructProperty* AttribProp = FindFProperty<FStructProperty>(AttribSet->GetClass(), AttribName);
		if (!AttribProp) return false;
		void* AttribData = AttribProp->ContainerPtrToValuePtr<void>(AttribSet);
		if (!AttribData) return false;
		FFloatProperty* CurrentProp = FindFProperty<FFloatProperty>(AttribProp->Struct, FName(TEXT("CurrentValue")));
		if (!CurrentProp) return false;
		OutValue = CurrentProp->GetFloatingPointPropertyValue(
			CurrentProp->ContainerPtrToValuePtr<void>(AttribData));
		return true;
	}

	/**
	 * Walk the ASC's SpawnedAttributes UPROPERTY TArray<UAttributeSet*> and
	 * return the first entry that IsA(EmotionSetClass), or nullptr.
	 */
	static UObject* FindEmotionAttributeSet(UActorComponent* ASC, UClass* EmotionSetClass)
	{
		if (!ASC || !EmotionSetClass) return nullptr;

		FArrayProperty* SpawnedProp = FindFProperty<FArrayProperty>(
			ASC->GetClass(), FName(TEXT("SpawnedAttributes")));
		if (!SpawnedProp) return nullptr;

		FObjectProperty* Inner = CastField<FObjectProperty>(SpawnedProp->Inner);
		if (!Inner) return nullptr;

		FScriptArrayHelper Helper(SpawnedProp, SpawnedProp->ContainerPtrToValuePtr<void>(ASC));
		const int32 N = Helper.Num();
		for (int32 i = 0; i < N; ++i)
		{
			UObject* Set = Inner->GetObjectPropertyValue(Helper.GetRawPtr(i));
			if (Set && Set->IsA(EmotionSetClass))
			{
				return Set;
			}
		}
		return nullptr;
	}

	/**
	 * Read Reputation from every FUWFactionPair entry on the faction matrix
	 * subsystem via reflection and return the minimum, or 0 if the array is
	 * empty / not present.
	 */
	static int32 ReadFactionMatrixMinReputation(UObject* FactionSubsystem)
	{
		if (!FactionSubsystem) return 0;

		FArrayProperty* PairsProp = FindFProperty<FArrayProperty>(
			FactionSubsystem->GetClass(), FName(TEXT("Reputations")));
		if (!PairsProp) return 0;

		FStructProperty* PairInner = CastField<FStructProperty>(PairsProp->Inner);
		if (!PairInner) return 0;

		FIntProperty* RepProp = FindFProperty<FIntProperty>(
			PairInner->Struct, FName(TEXT("Reputation")));
		if (!RepProp) return 0;

		FScriptArrayHelper Helper(PairsProp, PairsProp->ContainerPtrToValuePtr<void>(FactionSubsystem));
		const int32 N = Helper.Num();
		if (N == 0) return 0;

		int32 MinRep = TNumericLimits<int32>::Max();
		for (int32 i = 0; i < N; ++i)
		{
			void* PairPtr = Helper.GetRawPtr(i);
			const int32 Rep = RepProp->GetSignedIntPropertyValue(
				RepProp->ContainerPtrToValuePtr<void>(PairPtr));
			if (Rep < MinRep) MinRep = Rep;
		}
		return (MinRep == TNumericLimits<int32>::Max()) ? 0 : MinRep;
	}
} // namespace UWDirector_Internal

// ─────────────────────────────────────────────────────────────────────
// USubsystem lifecycle
// ─────────────────────────────────────────────────────────────────────

void UUWDirectorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Intensity = 0.0f;
	State = EUWDirectorState::BuildUp;
	AggregateFear = 0.0f;
	FactionTension = 0;
	TimeSinceLastIncident = 0.0f;
	TimeInState = 0.0f;
	CooldownRemaining.Reset();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Server-only: don't tick the FSM on dedicated/listen-server clients.
	if (World->GetNetMode() == NM_Client)
	{
		return;
	}

	const float Period = (TickRateHz > 0.0f) ? (1.0f / TickRateHz) : 1.0f;
	World->GetTimerManager().SetTimer(
		TickTimer,
		FTimerDelegate::CreateUObject(this, &UUWDirectorSubsystem::TickDirector),
		Period,
		/*bLoop=*/ true,
		/*FirstDelay=*/ Period);

	UE_LOG(LogUWDirector, Log,
		TEXT("UUWDirectorSubsystem initialised (tick %.2f Hz, SustainThr=%.2f, FadeThr=%.2f)"),
		TickRateHz, SustainThreshold, FadeThreshold);
}

void UUWDirectorSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TickTimer);
	}
	Incidents.Reset();
	CooldownRemaining.Reset();
	Super::Deinitialize();
}

UUWDirectorSubsystem* UUWDirectorSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject) return nullptr;
	if (UWorld* World = GEngine
		? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull)
		: nullptr)
	{
		return World->GetSubsystem<UUWDirectorSubsystem>();
	}
	return nullptr;
}

// ─────────────────────────────────────────────────────────────────────
// Incident pool
// ─────────────────────────────────────────────────────────────────────

void UUWDirectorSubsystem::RegisterIncident(UUWDirectorIncident* Incident)
{
	if (!Incident) return;
	Incidents.AddUnique(Incident);
}

void UUWDirectorSubsystem::UnregisterIncident(UUWDirectorIncident* Incident)
{
	if (!Incident) return;
	Incidents.Remove(Incident);
}

bool UUWDirectorSubsystem::ForceTriggerIncident(FGameplayTag IncidentTag)
{
	if (!IncidentTag.IsValid()) return false;
	for (UUWDirectorIncident* Inc : Incidents)
	{
		if (Inc && Inc->IncidentTag == IncidentTag)
		{
			TriggerIncident(Inc, /*bForced=*/ true);
			return true;
		}
	}
	return false;
}

// ─────────────────────────────────────────────────────────────────────
// Tick pipeline
// ─────────────────────────────────────────────────────────────────────

void UUWDirectorSubsystem::TickDirector()
{
	UWorld* World = GetWorld();
	if (!World) return;
	if (World->GetNetMode() == NM_Client) return;

	const float Dt = (TickRateHz > 0.0f) ? (1.0f / TickRateHz) : 1.0f;

	SampleWorldState();

	// Blend Intensity toward an external pressure proxy (fear + faction tension).
	// Faction tension is normalised against an assumed [-1000, 0] hostile range.
	const float NormFactionPressure = FMath::Clamp(
		static_cast<float>(-FactionTension) / 1000.0f, 0.0f, 1.0f);
	const float ExternalPressure = FMath::Clamp(
		0.5f * AggregateFear + 0.5f * NormFactionPressure, 0.0f, 1.0f);

	Intensity = FMath::Lerp(Intensity, ExternalPressure,
		FMath::Clamp(ExternalPressureBlend * Dt, 0.0f, 1.0f));

	// State drift.
	switch (State)
	{
	case EUWDirectorState::Fade:
		Intensity -= FadeRatePerSec * Dt;
		break;
	case EUWDirectorState::BuildUp:
		Intensity += BuildUpRatePerSec * Dt;
		break;
	case EUWDirectorState::Sustain:
	default:
		break; // hold
	}
	Intensity = FMath::Clamp(Intensity, 0.0f, 1.0f);

	const EUWDirectorState OldState = State;
	UpdateState();
	TimeInState += Dt;
	if (State != OldState)
	{
		TimeInState = 0.0f;
		OnStateChanged.Broadcast(OldState, State);
		UE_LOG(LogUWDirector, Verbose,
			TEXT("Director state %s → %s (I=%.2f, Fear=%.2f, Faction=%d)"),
			*UEnum::GetValueAsString(OldState),
			*UEnum::GetValueAsString(State),
			Intensity, AggregateFear, FactionTension);
	}

	TimeSinceLastIncident += Dt;

	// Decay per-incident cooldowns.
	for (auto It = CooldownRemaining.CreateIterator(); It; ++It)
	{
		It.Value() -= Dt;
		if (It.Value() <= 0.0f)
		{
			It.RemoveCurrent();
		}
	}

	if (State == EUWDirectorState::BuildUp && TimeSinceLastIncident >= BuildUpGraceSec)
	{
		TrySelectIncident();
	}
}

void UUWDirectorSubsystem::SampleWorldState()
{
	AggregateFear = ComputeAggregateFear();
	FactionTension = ComputeFactionTension();
}

void UUWDirectorSubsystem::UpdateState()
{
	const float Dt = (TickRateHz > 0.0f) ? (1.0f / TickRateHz) : 1.0f;
	// Note: TimeInState below reflects the prior tick — we add Dt after the
	// FSM resolves so duration gates can use the running total without a
	// one-tick race.

	if (State == EUWDirectorState::Sustain)
	{
		// Force-release if we've been stuck in Sustain too long.
		if ((TimeInState + Dt) >= MaxSustainDurationSec)
		{
			State = EUWDirectorState::Fade;
			return;
		}
		// Natural fall-off back to BuildUp if pressure subsides.
		if (Intensity < SustainThreshold)
		{
			State = (Intensity <= FadeThreshold) ? EUWDirectorState::Fade : EUWDirectorState::BuildUp;
		}
		return;
	}

	if (State == EUWDirectorState::Fade)
	{
		if ((TimeInState + Dt) >= MaxFadeDurationSec || Intensity >= FadeThreshold + KINDA_SMALL_NUMBER)
		{
			State = EUWDirectorState::BuildUp;
		}
		return;
	}

	// BuildUp
	if (Intensity >= SustainThreshold)
	{
		State = EUWDirectorState::Sustain;
	}
	else if (Intensity <= FadeThreshold)
	{
		State = EUWDirectorState::Fade;
	}
}

void UUWDirectorSubsystem::TrySelectIncident()
{
	struct FCandidate
	{
		UUWDirectorIncident* Incident = nullptr;
		float Weight = 0.0f;
	};
	TArray<FCandidate> Candidates;
	Candidates.Reserve(Incidents.Num());

	float TotalWeight = 0.0f;
	for (UUWDirectorIncident* Inc : Incidents)
	{
		if (!CheckIncidentGates(Inc)) continue;
		const float W = FMath::Max(Inc->SelectionWeight, 0.0f);
		if (W <= 0.0f) continue;
		Candidates.Add({ Inc, W });
		TotalWeight += W;
	}

	if (Candidates.Num() == 0 || TotalWeight <= 0.0f)
	{
		return;
	}

	float Roll = FMath::FRandRange(0.0f, TotalWeight);
	UUWDirectorIncident* Picked = Candidates.Last().Incident; // safety fallback
	for (const FCandidate& C : Candidates)
	{
		Roll -= C.Weight;
		if (Roll <= 0.0f)
		{
			Picked = C.Incident;
			break;
		}
	}

	if (Picked)
	{
		TriggerIncident(Picked, /*bForced=*/ false);
	}
}

void UUWDirectorSubsystem::TriggerIncident(UUWDirectorIncident* Incident, bool bForced)
{
	if (!Incident) return;

	UWorld* World = GetWorld();
	if (!World) return;

	// Broadcast over GameplayMessageSubsystem. We re-use FUWReactionMessage
	// as the canonical event payload — its EventTag carries the trigger tag.
	if (Incident->TriggerEventTag.IsValid() && UGameplayMessageSubsystem::HasInstance(World))
	{
		FUWReactionMessage Payload;
		Payload.EventTag = Incident->TriggerEventTag;
		Payload.Magnitude = Intensity; // hand the listener the current pressure
		Payload.ContextTags.AddTag(Incident->IncidentTag);

		UGameplayMessageSubsystem& Msg = UGameplayMessageSubsystem::Get(World);
		Msg.BroadcastMessage(Incident->TriggerEventTag, Payload);
	}

	Intensity = FMath::Clamp(Intensity + Incident->IntensityBoost, 0.0f, 1.0f);
	TimeSinceLastIncident = 0.0f;

	if (Incident->IncidentTag.IsValid() && Incident->MinCooldownSec > 0.0f)
	{
		CooldownRemaining.FindOrAdd(Incident->IncidentTag) = Incident->MinCooldownSec;
	}

	OnIncidentTriggered.Broadcast(Incident->IncidentTag);

	UE_LOG(LogUWDirector, Log,
		TEXT("Director %s incident %s (I now %.2f)"),
		bForced ? TEXT("FORCED") : TEXT("selected"),
		*Incident->IncidentTag.ToString(),
		Intensity);
}

// ─────────────────────────────────────────────────────────────────────
// Gate evaluation
// ─────────────────────────────────────────────────────────────────────

bool UUWDirectorSubsystem::CheckIncidentGates(const UUWDirectorIncident* Incident) const
{
	if (!Incident) return false;

	// State gate — only enforced if at least one bRequires* is set.
	const bool bAnyStateRequired =
		Incident->bRequiresBuildUp || Incident->bRequiresFade || Incident->bRequiresSustain;
	if (bAnyStateRequired)
	{
		const bool bStateOk =
			(Incident->bRequiresBuildUp && State == EUWDirectorState::BuildUp) ||
			(Incident->bRequiresFade    && State == EUWDirectorState::Fade) ||
			(Incident->bRequiresSustain && State == EUWDirectorState::Sustain);
		if (!bStateOk) return false;
	}

	if (Intensity < Incident->MinIntensity || Intensity > Incident->MaxIntensity)
		return false;

	if (AggregateFear < Incident->MinAggregateFear || AggregateFear > Incident->MaxAggregateFear)
		return false;

	if (FactionTension < Incident->MinFactionTension || FactionTension > Incident->MaxFactionTension)
		return false;

	// Per-incident cooldown.  Note: TimeSinceLastIncident is intentionally NOT
	// gated against MinCooldownSec here — global pacing is owned by
	// BuildUpGraceSec on the subsystem, and MinCooldownSec is a per-incident
	// "don't repeat THIS one too soon" timer.
	if (Incident->IncidentTag.IsValid())
	{
		if (const float* Remaining = CooldownRemaining.Find(Incident->IncidentTag))
		{
			if (*Remaining > 0.0f) return false;
		}
	}

	return true;
}

// ─────────────────────────────────────────────────────────────────────
// World queries
// ─────────────────────────────────────────────────────────────────────

float UUWDirectorSubsystem::ComputeAggregateFear() const
{
	using namespace UWDirector_Internal;

	UWorld* World = GetWorld();
	if (!World) return 0.0f;

	UClass* EmoCompClass = GetEmotionComponentClass();
	UClass* EmoSetClass = GetEmotionAttributeSetClass();
	UClass* ASCClass = GetASCClass();
	if (!EmoCompClass || !EmoSetClass || !ASCClass)
	{
		// UWPsych not loaded — gracefully report 0 fear.
		return 0.0f;
	}

	const FName FearAttr(TEXT("Fear"));

	double Sum = 0.0;
	int32 Count = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || !Actor->FindComponentByClass(EmoCompClass))
		{
			continue;
		}

		UActorComponent* ASC = Actor->FindComponentByClass(ASCClass);
		if (!ASC) continue;

		UObject* AttribSet = FindEmotionAttributeSet(ASC, EmoSetClass);
		if (!AttribSet) continue;

		float FearValue = 0.0f;
		if (ReadAttributeCurrentValue(AttribSet, FearAttr, FearValue))
		{
			Sum += FMath::Clamp(FearValue / 100.0f, 0.0f, 1.0f);
			++Count;
		}
	}

	return (Count > 0) ? static_cast<float>(Sum / Count) : 0.0f;
}

int32 UUWDirectorSubsystem::ComputeFactionTension() const
{
	using namespace UWDirector_Internal;

	UWorld* World = GetWorld();
	if (!World) return 0;

	UClass* FactionClass = GetFactionMatrixClass();
	if (!FactionClass) return 0;

	// World->GetSubsystemBase(UClass*) returns UWorldSubsystem*, so we can
	// query the matrix without a hard include of UWFactionMatrixSubsystem.h.
	UWorldSubsystem* Sub = World->GetSubsystemBase(FactionClass);
	if (!Sub) return 0;

	return ReadFactionMatrixMinReputation(Sub);
}
