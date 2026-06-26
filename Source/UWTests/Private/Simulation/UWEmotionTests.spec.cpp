// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "UWPsychEmotionComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace UWEmotionTestHelpers
{
	static FGameplayTag GoalSurvive()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Goal.Survive")), /*ErrorIfNotFound=*/false);
	}

	static FGameplayTag GoalWealth()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Goal.Wealth")), /*ErrorIfNotFound=*/false);
	}

	static FGameplayTag EventDamage()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Event.Damage")), /*ErrorIfNotFound=*/false);
	}

	static FGameplayTag EmotionFear()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Emotion.Fear")), /*ErrorIfNotFound=*/false);
	}

	static FGameplayTag EmotionJoy()
	{
		return FGameplayTag::RequestGameplayTag(
			FName(TEXT("UW.Emotion.Joy")), /*ErrorIfNotFound=*/false);
	}

	/** Construct a component with one survive goal at the supplied utility/likelihood. */
	static UUWPsychEmotionComponent* MakeWithSurviveGoal(float Utility = 1.0f, float Likelihood = 0.5f)
	{
		UUWPsychEmotionComponent* Comp = NewObject<UUWPsychEmotionComponent>();
		FUWGoal Goal;
		Goal.GoalTag = GoalSurvive();
		Goal.Utility = Utility;
		Goal.Likelihood = Likelihood;
		Comp->Goals.Add(Goal);
		return Comp;
	}
}

// NOTE: The OCC pipeline writes into the owner's ASC's UUWEmotionAttributeSet
// via ModifyEmotion. Without a real ability-system-equipped Pawn we cannot
// verify the Plutchik attribute values changed. We therefore exercise only the
// goal-likelihood bookkeeping (which is observable directly on the component's
// Goals array) and confirm that AppraiseEvent / InjectEmotion / GetDominantEmotion
// behave safely without an ASC. Full attribute-set coverage requires a PIE-bound
// test actor and is tracked as future work alongside the AttributeSet specs.

BEGIN_DEFINE_SPEC(FUWEmotionSpec, "UEWorlds.Simulation.Emotion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FUWEmotionSpec)

void FUWEmotionSpec::Define()
{
	Describe(TEXT("FUWGoal defaults"), [this]()
	{
		It(TEXT("should have utility=1 and likelihood=0.5 by default"), [this]()
		{
			FUWGoal G;
			TestEqual(TEXT("Utility default"), G.Utility, 1.0f);
			TestEqual(TEXT("Likelihood default"), G.Likelihood, 0.5f);
			TestFalse(TEXT("GoalTag default is invalid"), G.GoalTag.IsValid());
		});
	});

	Describe(TEXT("UUWPsychEmotionComponent goal state"), [this]()
	{
		It(TEXT("should start with no goals"), [this]()
		{
			UUWPsychEmotionComponent* Comp = NewObject<UUWPsychEmotionComponent>();
			TestNotNull(TEXT("Component created"), Comp);
			TestEqual(TEXT("Goals array is empty"), Comp->Goals.Num(), 0);
		});

		It(TEXT("should accept appended goals"), [this]()
		{
			UUWPsychEmotionComponent* Comp =
				UWEmotionTestHelpers::MakeWithSurviveGoal(0.8f, 0.5f);
			TestEqual(TEXT("One goal stored"), Comp->Goals.Num(), 1);
			TestEqual(TEXT("Goal tag preserved"),
				Comp->Goals[0].GoalTag, UWEmotionTestHelpers::GoalSurvive());
			TestEqual(TEXT("Utility preserved"), Comp->Goals[0].Utility, 0.8f);
			TestEqual(TEXT("Likelihood preserved"), Comp->Goals[0].Likelihood, 0.5f);
		});
	});

	Describe(TEXT("UUWPsychEmotionComponent::AppraiseEvent"), [this]()
	{
		It(TEXT("should update Likelihood on the matching goal"), [this]()
		{
			UUWPsychEmotionComponent* Comp =
				UWEmotionTestHelpers::MakeWithSurviveGoal(1.0f, 0.5f);

			Comp->AppraiseEvent(
				UWEmotionTestHelpers::EventDamage(),
				UWEmotionTestHelpers::GoalSurvive(),
				/*NewLikelihood=*/0.9f,
				/*Congruence=*/1.0f);

			TestTrue(TEXT("Likelihood promoted to new value (clamped 0..1)"),
				FMath::IsNearlyEqual(Comp->Goals[0].Likelihood, 0.9f, 0.001f));
		});

		It(TEXT("should clamp NewLikelihood into [0,1]"), [this]()
		{
			UUWPsychEmotionComponent* Comp =
				UWEmotionTestHelpers::MakeWithSurviveGoal(1.0f, 0.5f);

			Comp->AppraiseEvent(
				UWEmotionTestHelpers::EventDamage(),
				UWEmotionTestHelpers::GoalSurvive(),
				/*NewLikelihood=*/1.7f,
				/*Congruence=*/1.0f);

			TestEqual(TEXT("Likelihood clamped to 1.0"), Comp->Goals[0].Likelihood, 1.0f);

			Comp->AppraiseEvent(
				UWEmotionTestHelpers::EventDamage(),
				UWEmotionTestHelpers::GoalSurvive(),
				/*NewLikelihood=*/-2.0f,
				/*Congruence=*/-1.0f);

			TestEqual(TEXT("Likelihood clamped to 0.0"), Comp->Goals[0].Likelihood, 0.0f);
		});

		It(TEXT("should ignore appraisal for non-matching goals"), [this]()
		{
			UUWPsychEmotionComponent* Comp =
				UWEmotionTestHelpers::MakeWithSurviveGoal(1.0f, 0.5f);

			Comp->AppraiseEvent(
				UWEmotionTestHelpers::EventDamage(),
				UWEmotionTestHelpers::GoalWealth(),
				/*NewLikelihood=*/0.9f,
				/*Congruence=*/1.0f);

			TestEqual(TEXT("Survive likelihood unchanged"),
				Comp->Goals[0].Likelihood, 0.5f);
		});

		It(TEXT("should be a no-op for an invalid goal tag"), [this]()
		{
			UUWPsychEmotionComponent* Comp =
				UWEmotionTestHelpers::MakeWithSurviveGoal(1.0f, 0.5f);

			Comp->AppraiseEvent(
				UWEmotionTestHelpers::EventDamage(),
				FGameplayTag(),
				/*NewLikelihood=*/0.1f,
				/*Congruence=*/1.0f);

			TestEqual(TEXT("Survive likelihood unchanged"),
				Comp->Goals[0].Likelihood, 0.5f);
		});
	});

	Describe(TEXT("InjectEmotion / GetDominantEmotion (no-ASC safety)"), [this]()
	{
		It(TEXT("should not crash when called without an ability system"), [this]()
		{
			UUWPsychEmotionComponent* Comp = NewObject<UUWPsychEmotionComponent>();

			// Without an ASC on the owner, ModifyEmotion is a guarded no-op.
			// We confirm the call succeeds and the public API stays consistent.
			Comp->InjectEmotion(UWEmotionTestHelpers::EmotionFear(), 50.0f);
			Comp->InjectEmotion(UWEmotionTestHelpers::EmotionJoy(), 70.0f);

			// GetDominantEmotion falls back to an invalid tag with no ASC.
			const FGameplayTag Dominant = Comp->GetDominantEmotion();
			TestFalse(TEXT("Dominant tag is invalid without ASC"), Dominant.IsValid());
		});

		It(TEXT("should expose a zero-vector via GetEmotionVector without ASC"), [this]()
		{
			UUWPsychEmotionComponent* Comp = NewObject<UUWPsychEmotionComponent>();

			float Joy = -1, Sad = -1, Anger = -1, Fear = -1;
			float Trust = -1, Disgust = -1, Surprise = -1, Anticipation = -1;
			Comp->GetEmotionVector(Joy, Sad, Anger, Fear, Trust, Disgust, Surprise, Anticipation);

			TestEqual(TEXT("Joy zeroed"), Joy, 0.0f);
			TestEqual(TEXT("Sadness zeroed"), Sad, 0.0f);
			TestEqual(TEXT("Anger zeroed"), Anger, 0.0f);
			TestEqual(TEXT("Fear zeroed"), Fear, 0.0f);
			TestEqual(TEXT("Trust zeroed"), Trust, 0.0f);
			TestEqual(TEXT("Disgust zeroed"), Disgust, 0.0f);
			TestEqual(TEXT("Surprise zeroed"), Surprise, 0.0f);
			TestEqual(TEXT("Anticipation zeroed"), Anticipation, 0.0f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
