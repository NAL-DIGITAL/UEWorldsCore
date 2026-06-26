// Copyright NALWorlds Team. All Rights Reserved.

#include "UWPsychPersonalityComponent.h"

#include "UWPersonalityAttributeSet.h"
#include "Core/UWSimulationTags.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/Actor.h"

UUWPsychPersonalityComponent::UUWPsychPersonalityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWPsychPersonalityComponent::BeginPlay()
{
	Super::BeginPlay();
}

UAbilitySystemComponent* UUWPsychPersonalityComponent::GetOwnerASC() const
{
	if (const AActor* Owner = GetOwner())
	{
		return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner);
	}
	return nullptr;
}

UUWPersonalityAttributeSet* UUWPsychPersonalityComponent::GetAttributeSet() const
{
	if (UAbilitySystemComponent* ASC = GetOwnerASC())
	{
		// ASC->GetSet<T>() returns const; const_cast is acceptable here because
		// the AttributeSet is owned by the ASC and we are mutating its data, not
		// its identity.  This matches the pattern used elsewhere in UEWorldsCore.
		return const_cast<UUWPersonalityAttributeSet*>(ASC->GetSet<UUWPersonalityAttributeSet>());
	}
	return nullptr;
}

void UUWPsychPersonalityComponent::GetBigFive(float& O, float& C, float& E, float& A, float& N) const
{
	if (const UUWPersonalityAttributeSet* Set = GetAttributeSet())
	{
		O = Set->GetOpenness();
		C = Set->GetConscientiousness();
		E = Set->GetExtraversion();
		A = Set->GetAgreeableness();
		N = Set->GetNeuroticism();
		return;
	}

	// Default: neutral midpoint of the 0-100 scale when no ASC is present.
	O = C = E = A = N = 50.0f;
}

void UUWPsychPersonalityComponent::SetTrait(FGameplayTag TraitTag, float Value)
{
	UAbilitySystemComponent* ASC = GetOwnerASC();
	UUWPersonalityAttributeSet* Set = GetAttributeSet();
	if (!ASC || !Set)
	{
		return;
	}

	// PreAttributeChange will clamp; we still pre-clamp to keep the API honest.
	const float Clamped = FMath::Clamp(Value, 0.0f, 100.0f);

	if (TraitTag == UWTags::Personality_Openness.GetTag())
	{
		ASC->SetNumericAttributeBase(UUWPersonalityAttributeSet::GetOpennessAttribute(), Clamped);
	}
	else if (TraitTag == UWTags::Personality_Conscientiousness.GetTag())
	{
		ASC->SetNumericAttributeBase(UUWPersonalityAttributeSet::GetConscientiousnessAttribute(), Clamped);
	}
	else if (TraitTag == UWTags::Personality_Extraversion.GetTag())
	{
		ASC->SetNumericAttributeBase(UUWPersonalityAttributeSet::GetExtraversionAttribute(), Clamped);
	}
	else if (TraitTag == UWTags::Personality_Agreeableness.GetTag())
	{
		ASC->SetNumericAttributeBase(UUWPersonalityAttributeSet::GetAgreeablenessAttribute(), Clamped);
	}
	else if (TraitTag == UWTags::Personality_Neuroticism.GetTag())
	{
		ASC->SetNumericAttributeBase(UUWPersonalityAttributeSet::GetNeuroticismAttribute(), Clamped);
	}
}

int32 UUWPsychPersonalityComponent::ComputeCompatibility(const UUWPsychPersonalityComponent* A, const UUWPsychPersonalityComponent* B)
{
	if (!A || !B)
	{
		return 0;
	}

	float OA, CA, EA, AA, NA;
	float OB, CB, EB, AB, NB;
	A->GetBigFive(OA, CA, EA, AA, NA);
	B->GetBigFive(OB, CB, EB, AB, NB);

	// Wildermyth-style: count complementary / clashing high pairs.
	int32 Score = 0;

	const auto BothHigh = [](float X, float Y) { return X >= 50.0f && Y >= 50.0f; };
	const auto BothLow  = [](float X, float Y) { return X < 50.0f && Y < 50.0f; };

	// Two extraverts get along, but extra +1 when paired with high agreeableness.
	if (BothHigh(EA, EB))                                Score += 1;
	if (BothHigh(EA, AB) || BothHigh(EB, AA))            Score += 1;

	// Curious minds: shared openness rewards conversation.
	if (BothHigh(OA, OB))                                Score += 1;

	// Reliable partners: shared conscientiousness rewards co-operation.
	if (BothHigh(CA, CB))                                Score += 1;

	// Mutual kindness amplifies; mutual unkindness clashes.
	if (BothHigh(AA, AB))                                Score += 1;
	if (BothLow(AA, AB))                                 Score -= 1;

	// Two anxious souls amplify each other negatively.
	if (BothHigh(NA, NB))                                Score -= 1;

	// High Extraversion meeting Low Extraversion sometimes annoys.
	if ((EA >= 75.0f && EB < 25.0f) || (EB >= 75.0f && EA < 25.0f))
	{
		Score -= 1;
	}

	return FMath::Clamp(Score, -5, 5);
}

void UUWPsychPersonalityComponent::RollRandomPersonality(int32 Seed)
{
	// No archetype specified — uniform random Wildcard distribution.
	RollRandomPersonalityByArchetype(Seed, NAME_None);
}

void UUWPsychPersonalityComponent::RollRandomPersonalityByArchetype(int32 Seed, FName ArchetypeName)
{
	UAbilitySystemComponent* ASC = GetOwnerASC();
	if (!ASC)
	{
		return;
	}

	FRandomStream Rng(Seed);

	const auto Pick = [&Rng](float Lo, float Hi) -> float
	{
		const float V = Rng.FRand();
		return FMath::Lerp(Lo, Hi, V);
	};

	float O, C, E, A, N;

	const FString ArchStr = ArchetypeName.ToString();
	if (ArchStr.Equals(TEXT("Hero"), ESearchCase::IgnoreCase))
	{
		// Hero: high O, high C, high E, high A, low N.
		O = Pick(60.0f, 95.0f);
		C = Pick(60.0f, 95.0f);
		E = Pick(55.0f, 90.0f);
		A = Pick(60.0f, 95.0f);
		N = Pick(5.0f,  40.0f);
	}
	else if (ArchStr.Equals(TEXT("Villain"), ESearchCase::IgnoreCase))
	{
		// Villain: high O, moderate C, high E, low A, high N.
		O = Pick(50.0f, 90.0f);
		C = Pick(40.0f, 80.0f);
		E = Pick(50.0f, 90.0f);
		A = Pick(5.0f,  35.0f);
		N = Pick(55.0f, 95.0f);
	}
	else if (ArchStr.Equals(TEXT("Civilian"), ESearchCase::IgnoreCase))
	{
		// Civilian: average everything, mildly clustered around 50.
		O = Pick(35.0f, 65.0f);
		C = Pick(40.0f, 70.0f);
		E = Pick(35.0f, 65.0f);
		A = Pick(45.0f, 75.0f);
		N = Pick(30.0f, 65.0f);
	}
	else
	{
		// Wildcard / unknown: uniform random across the full 0-100 range.
		O = Pick(0.0f, 100.0f);
		C = Pick(0.0f, 100.0f);
		E = Pick(0.0f, 100.0f);
		A = Pick(0.0f, 100.0f);
		N = Pick(0.0f, 100.0f);
	}

	ASC->SetNumericAttributeBase(UUWPersonalityAttributeSet::GetOpennessAttribute(),          O);
	ASC->SetNumericAttributeBase(UUWPersonalityAttributeSet::GetConscientiousnessAttribute(), C);
	ASC->SetNumericAttributeBase(UUWPersonalityAttributeSet::GetExtraversionAttribute(),      E);
	ASC->SetNumericAttributeBase(UUWPersonalityAttributeSet::GetAgreeablenessAttribute(),     A);
	ASC->SetNumericAttributeBase(UUWPersonalityAttributeSet::GetNeuroticismAttribute(),       N);
}
