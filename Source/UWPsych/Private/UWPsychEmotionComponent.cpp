// Copyright NALWorlds Team. All Rights Reserved.

#include "UWPsychEmotionComponent.h"

#include "UWEmotionAttributeSet.h"
#include "UWEmotionDecaySubsystem.h"
#include "Core/UWSimulationTags.h"
#include "UWSimulationTypes.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameplayMessageSubsystem.h"

UUWPsychEmotionComponent::UUWPsychEmotionComponent()
{
	// Per-frame ticking disabled — decay is driven by UUWEmotionDecaySubsystem at
	// 5 Hz (near a player) or 1 Hz (far). This cuts GAS replication bandwidth from
	// ~48,000 attribute writes/sec (100 NPCs * 60 fps * 8 attrs) to ~4,000/sec.
	PrimaryComponentTick.bCanEverTick = false;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

void UUWPsychEmotionComponent::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();

	// Listen for reactions firing nearby — they auto-appraise against our goals.
	// We use ExactMatch on UW.Event.ReactionFired so the channel routing is cheap.
	if (World)
	{
		if (UGameInstance* GI = World->GetGameInstance())
		{
			if (UGameplayMessageSubsystem* Bus = GI->GetSubsystem<UGameplayMessageSubsystem>())
			{
				ReactionListenerHandle = Bus->RegisterListener<FUWReactionMessage>(
					UWTags::Event_ReactionFired.GetTag(),
					this,
					&UUWPsychEmotionComponent::HandleReactionFired);
			}
		}

		// Register with centralized decay subsystem (5 Hz near, 1 Hz far).
		if (UUWEmotionDecaySubsystem* Sub = World->GetSubsystem<UUWEmotionDecaySubsystem>())
		{
			Sub->RegisterComponent(this);
		}
	}
}

void UUWPsychEmotionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UWorld* World = GetWorld();

	if (ReactionListenerHandle.IsValid())
	{
		if (World)
		{
			if (UGameInstance* GI = World->GetGameInstance())
			{
				if (UGameplayMessageSubsystem* Bus = GI->GetSubsystem<UGameplayMessageSubsystem>())
				{
					Bus->UnregisterListener(ReactionListenerHandle);
				}
			}
		}
		ReactionListenerHandle = FGameplayMessageListenerHandle();
	}

	// Unregister from the central decay subsystem.
	if (World)
	{
		if (UUWEmotionDecaySubsystem* Sub = World->GetSubsystem<UUWEmotionDecaySubsystem>())
		{
			Sub->UnregisterComponent(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

UAbilitySystemComponent* UUWPsychEmotionComponent::GetOwnerASC() const
{
	if (const AActor* Owner = GetOwner())
	{
		return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
	}
	return nullptr;
}

UUWEmotionAttributeSet* UUWPsychEmotionComponent::GetAttributeSet() const
{
	if (UAbilitySystemComponent* ASC = GetOwnerASC())
	{
		// const_cast: GetSet<T>() returns const; modifying attribute values does
		// not change the AttributeSet's identity, so this is the standard idiom.
		return const_cast<UUWEmotionAttributeSet*>(ASC->GetSet<UUWEmotionAttributeSet>());
	}
	return nullptr;
}

void UUWPsychEmotionComponent::DecayStep(float DeltaSeconds)
{
	// Driven by UUWEmotionDecaySubsystem (5 Hz near a player, 1 Hz far). All decay
	// math lives in DecayAllEmotions; this thin wrapper exists so the subsystem has
	// a single, public entry point without touching the private helper.
	DecayAllEmotions(DeltaSeconds);
}

void UUWPsychEmotionComponent::DecayAllEmotions(float DeltaTime)
{
	UAbilitySystemComponent* ASC = GetOwnerASC();
	UUWEmotionAttributeSet* Set = GetAttributeSet();
	if (!ASC || !Set || DecayRatePerSec <= 0.0f || DeltaTime <= 0.0f)
	{
		return;
	}

	// Linear decay: NewValue = OldValue * (1 - rate * dt), floored at 0.
	const float Factor = FMath::Max(0.0f, 1.0f - DecayRatePerSec * DeltaTime);

	const auto Decay = [ASC, Factor](const FGameplayAttribute& Attr, float OldValue)
	{
		const float NewValue = FMath::Max(0.0f, OldValue * Factor);
		// Skip the write if the delta is below epsilon — avoids needless replication churn.
		if (!FMath::IsNearlyEqual(NewValue, OldValue, 1e-3f))
		{
			ASC->SetNumericAttributeBase(Attr, NewValue);
		}
	};

	Decay(UUWEmotionAttributeSet::GetJoyAttribute(),          Set->GetJoy());
	Decay(UUWEmotionAttributeSet::GetSadnessAttribute(),      Set->GetSadness());
	Decay(UUWEmotionAttributeSet::GetAngerAttribute(),        Set->GetAnger());
	Decay(UUWEmotionAttributeSet::GetFearAttribute(),         Set->GetFear());
	Decay(UUWEmotionAttributeSet::GetTrustAttribute(),        Set->GetTrust());
	Decay(UUWEmotionAttributeSet::GetDisgustAttribute(),      Set->GetDisgust());
	Decay(UUWEmotionAttributeSet::GetSurpriseAttribute(),     Set->GetSurprise());
	Decay(UUWEmotionAttributeSet::GetAnticipationAttribute(), Set->GetAnticipation());
}

void UUWPsychEmotionComponent::ModifyEmotion(FGameplayTag EmotionTag, float Delta)
{
	UAbilitySystemComponent* ASC = GetOwnerASC();
	UUWEmotionAttributeSet* Set = GetAttributeSet();
	if (!ASC || !Set || FMath::IsNearlyZero(Delta))
	{
		return;
	}

	FGameplayAttribute Attr;
	float OldValue = 0.0f;

	if (EmotionTag == UWTags::Emotion_Joy.GetTag())               { Attr = UUWEmotionAttributeSet::GetJoyAttribute();          OldValue = Set->GetJoy(); }
	else if (EmotionTag == UWTags::Emotion_Sadness.GetTag())      { Attr = UUWEmotionAttributeSet::GetSadnessAttribute();      OldValue = Set->GetSadness(); }
	else if (EmotionTag == UWTags::Emotion_Anger.GetTag())        { Attr = UUWEmotionAttributeSet::GetAngerAttribute();        OldValue = Set->GetAnger(); }
	else if (EmotionTag == UWTags::Emotion_Fear.GetTag())         { Attr = UUWEmotionAttributeSet::GetFearAttribute();         OldValue = Set->GetFear(); }
	else if (EmotionTag == UWTags::Emotion_Trust.GetTag())        { Attr = UUWEmotionAttributeSet::GetTrustAttribute();        OldValue = Set->GetTrust(); }
	else if (EmotionTag == UWTags::Emotion_Disgust.GetTag())      { Attr = UUWEmotionAttributeSet::GetDisgustAttribute();      OldValue = Set->GetDisgust(); }
	else if (EmotionTag == UWTags::Emotion_Surprise.GetTag())     { Attr = UUWEmotionAttributeSet::GetSurpriseAttribute();     OldValue = Set->GetSurprise(); }
	else if (EmotionTag == UWTags::Emotion_Anticipation.GetTag()) { Attr = UUWEmotionAttributeSet::GetAnticipationAttribute(); OldValue = Set->GetAnticipation(); }
	else
	{
		// Unknown emotion tag — silently ignore so OCC derivation can fire blanks.
		return;
	}

	const float NewValue = FMath::Clamp(OldValue + Delta, 0.0f, 100.0f);
	ASC->SetNumericAttributeBase(Attr, NewValue);
}

void UUWPsychEmotionComponent::InjectEmotion(FGameplayTag EmotionTag, float Intensity)
{
	ModifyEmotion(EmotionTag, Intensity);
}

void UUWPsychEmotionComponent::AppraiseEvent(FGameplayTag EventTag, FGameplayTag GoalTag, float NewLikelihood, float Congruence)
{
	// EventTag is informational for now (a future hook can route per-event reactions).
	(void)EventTag;

	if (!GoalTag.IsValid())
	{
		return;
	}

	// Find the matching goal (by exact tag).  If none matches, the actor doesn't
	// care about this kind of event and we skip appraisal entirely.
	FUWGoal* Goal = Goals.FindByPredicate([&GoalTag](const FUWGoal& G)
	{
		return G.GoalTag == GoalTag;
	});

	if (!Goal)
	{
		return;
	}

	const float OldLikelihood = FMath::Clamp(Goal->Likelihood, 0.0f, 1.0f);
	const float ClampedNew    = FMath::Clamp(NewLikelihood,    0.0f, 1.0f);
	const float ClampedCong   = FMath::Clamp(Congruence,      -1.0f, 1.0f);

	const float DeltaLikelihood = ClampedNew - OldLikelihood;

	// Persist the updated belief so subsequent appraisals see the right baseline.
	Goal->Likelihood = ClampedNew;

	// Scale OCC intensities up to the 0-100 attribute range (×100).  Without this
	// scaling the maximum possible Δ would be 1.0 * 1.0 * 1.0 = 1, which is
	// invisible against the 0-100 emotion meters.
	const float Utility = FMath::Clamp(Goal->Utility, 0.0f, 1.0f);
	ApplyOCC(DeltaLikelihood, Utility, ClampedCong);
}

void UUWPsychEmotionComponent::ApplyOCC(float DeltaLikelihood, float Utility, float Congruence)
{
	// Base intensity, scaled into the 0-100 attribute space.
	constexpr float ScaleTo100 = 100.0f;
	const float I = FMath::Abs(DeltaLikelihood) * Utility * FMath::Abs(Congruence) * ScaleTo100;

	if (FMath::IsNearlyZero(I))
	{
		return;
	}

	// Plutchik primaries we'll be writing into.
	const FGameplayTag JoyTag          = UWTags::Emotion_Joy.GetTag();
	const FGameplayTag SadnessTag      = UWTags::Emotion_Sadness.GetTag();
	const FGameplayTag FearTag         = UWTags::Emotion_Fear.GetTag();
	const FGameplayTag TrustTag        = UWTags::Emotion_Trust.GetTag();
	const FGameplayTag DisgustTag      = UWTags::Emotion_Disgust.GetTag();
	const FGameplayTag AnticipationTag = UWTags::Emotion_Anticipation.GetTag();
	const FGameplayTag SurpriseTag     = UWTags::Emotion_Surprise.GetTag();

	// OCC derivation rules.  Each branch covers one quadrant of (sign(dL), sign(C)).
	// The intermediate OCC names (Joy / Hope / Distress / Relief / Disappointment)
	// are mapped onto Plutchik storage per the table in the brief.
	if (DeltaLikelihood > 0.0f && Congruence > 0.0f)
	{
		// Event helps a desired goal → Joy (primary) + a touch of Hope/Anticipation.
		ModifyEmotion(JoyTag,          I);
		ModifyEmotion(AnticipationTag, I * 0.5f);
	}
	else if (DeltaLikelihood > 0.0f && Congruence < 0.0f)
	{
		// Event makes an undesired outcome more likely → Sadness + Distress + Fear.
		// Distress decomposes to Sadness + Fear*0.3; we also add Fear*0.5 because
		// the outcome is not certain.
		ModifyEmotion(SadnessTag, I + I); // Sadness (direct) + Distress's sadness component
		ModifyEmotion(FearTag,    I * 0.3f + I * 0.5f);
	}
	else if (DeltaLikelihood < 0.0f && Congruence > 0.0f)
	{
		// A hoped-for outcome failed → Disappointment (Sadness*0.7) + Sadness*0.5.
		ModifyEmotion(SadnessTag, I * 0.7f + I * 0.5f);
	}
	else if (DeltaLikelihood < 0.0f && Congruence < 0.0f)
	{
		// A feared outcome was avoided → Relief (Joy*0.5 + Trust*0.3) + Joy*0.3.
		ModifyEmotion(JoyTag,   I * 0.5f + I * 0.3f);
		ModifyEmotion(TrustTag, I * 0.3f);
	}

	// Any meaningful belief revision also produces a Surprise spike proportional
	// to |ΔL|.  Sharp updates feel surprising even when they confirm fears.
	if (FMath::Abs(DeltaLikelihood) > 0.25f)
	{
		ModifyEmotion(SurpriseTag, I * 0.4f);
	}

	// Strongly congruent negative events also leak a little Disgust (moral aversion).
	if (Congruence < -0.5f && DeltaLikelihood > 0.0f)
	{
		ModifyEmotion(DisgustTag, I * 0.2f);
	}
}

void UUWPsychEmotionComponent::HandleReactionFired(FGameplayTag Channel, const FUWReactionMessage& Message)
{
	(void)Channel;

	// Spatial gate: ignore reactions outside our witness radius.
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const FVector OwnerLoc = Owner->GetActorLocation();
	const FVector EventLoc = Message.Location;
	const float DistSq = FVector::DistSquared(OwnerLoc, EventLoc);
	const float RadiusSq = WitnessRadiusCm * WitnessRadiusCm;

	if (DistSq > RadiusSq)
	{
		return;
	}

	// Preferred path (post-Sprint 1): FUWReactionMessage now carries explicit
	// OCC appraisal fields — GoalTag, DeltaLikelihood, Congruence — so all four
	// OCC quadrants (Joy / Distress / Disappointment / Relief) are reachable
	// instead of collapsing to sign(ΔL).
	FGameplayTag AffectedGoal = Message.GoalTag;

	// Backward-compat fallback: legacy broadcasters only filled ContextTags.
	// Scan for the first UW.Goal.* tag; if still empty, adopt the actor's
	// first owned goal.
	if (!AffectedGoal.IsValid())
	{
		const FGameplayTag GoalParent = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Goal")), /*ErrorIfNotFound*/ false);
		if (GoalParent.IsValid())
		{
			for (const FGameplayTag& Ctx : Message.ContextTags)
			{
				if (Ctx.MatchesTag(GoalParent))
				{
					AffectedGoal = Ctx;
					break;
				}
			}
		}
		if (!AffectedGoal.IsValid() && Goals.Num() > 0)
		{
			AffectedGoal = Goals[0].GoalTag;
		}
	}

	if (!AffectedGoal.IsValid())
	{
		// Reaction did not declare a goal context and we have no goals — skip.
		return;
	}

	// Resolve old likelihood for this goal (if we even own it).
	const FUWGoal* Goal = Goals.FindByPredicate([&AffectedGoal](const FUWGoal& G)
	{
		return G.GoalTag == AffectedGoal;
	});

	if (!Goal)
	{
		return;
	}

	// Use explicit fields when set. If both DeltaLikelihood and Congruence are
	// zero, fall back to legacy convention (Magnitude as signed Δ, congruence
	// as its sign) so older data tables keep working.
	float DeltaLikelihood = FMath::Clamp(Message.DeltaLikelihood, -1.0f, 1.0f);
	float Congruence      = FMath::Clamp(Message.Congruence,      -1.0f, 1.0f);

	if (FMath::IsNearlyZero(DeltaLikelihood) && FMath::IsNearlyZero(Congruence))
	{
		const float SignedDelta = FMath::Clamp(Message.Magnitude, -1.0f, 1.0f);
		DeltaLikelihood = SignedDelta;
		Congruence      = SignedDelta > 0.0f ? 1.0f : (SignedDelta < 0.0f ? -1.0f : 0.0f);
	}

	if (FMath::IsNearlyZero(Congruence))
	{
		return;
	}

	const float NewLikelihood = FMath::Clamp(Goal->Likelihood + DeltaLikelihood, 0.0f, 1.0f);

	AppraiseEvent(Message.EventTag, AffectedGoal, NewLikelihood, Congruence);
}

void UUWPsychEmotionComponent::GetEmotionVector(float& JoyOut, float& SadOut, float& AngerOut, float& FearOut,
                                                float& TrustOut, float& DisgustOut, float& SurpriseOut, float& AnticipationOut) const
{
	if (const UUWEmotionAttributeSet* Set = GetAttributeSet())
	{
		JoyOut          = Set->GetJoy();
		SadOut          = Set->GetSadness();
		AngerOut        = Set->GetAnger();
		FearOut         = Set->GetFear();
		TrustOut        = Set->GetTrust();
		DisgustOut      = Set->GetDisgust();
		SurpriseOut     = Set->GetSurprise();
		AnticipationOut = Set->GetAnticipation();
		return;
	}

	JoyOut = SadOut = AngerOut = FearOut = TrustOut = DisgustOut = SurpriseOut = AnticipationOut = 0.0f;
}

FGameplayTag UUWPsychEmotionComponent::GetDominantEmotion() const
{
	const UUWEmotionAttributeSet* Set = GetAttributeSet();
	if (!Set)
	{
		return FGameplayTag();
	}

	struct FPair { FGameplayTag Tag; float Value; };
	const FPair Pairs[] =
	{
		{ UWTags::Emotion_Joy.GetTag(),          Set->GetJoy()          },
		{ UWTags::Emotion_Sadness.GetTag(),      Set->GetSadness()      },
		{ UWTags::Emotion_Anger.GetTag(),        Set->GetAnger()        },
		{ UWTags::Emotion_Fear.GetTag(),         Set->GetFear()         },
		{ UWTags::Emotion_Trust.GetTag(),        Set->GetTrust()        },
		{ UWTags::Emotion_Disgust.GetTag(),      Set->GetDisgust()      },
		{ UWTags::Emotion_Surprise.GetTag(),     Set->GetSurprise()     },
		{ UWTags::Emotion_Anticipation.GetTag(), Set->GetAnticipation() },
	};

	int32 BestIdx = 0;
	for (int32 i = 1; i < UE_ARRAY_COUNT(Pairs); ++i)
	{
		if (Pairs[i].Value > Pairs[BestIdx].Value)
		{
			BestIdx = i;
		}
	}

	// If every emotion is essentially zero, return an invalid tag so callers can
	// treat the actor as emotionally neutral.
	if (Pairs[BestIdx].Value <= KINDA_SMALL_NUMBER)
	{
		return FGameplayTag();
	}

	return Pairs[BestIdx].Tag;
}
