// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWStrategicComponent.h"
#include "AI/UWPersonalityComponent.h"
#include "AI/UWEmotionComponent.h"
#include "AI/UWOpinionComponent.h"
#include "AI/UWRpaiStateAdapter.h"
#include "AI/UWAITags.h"
#include "UWAI.h"

UUWStrategicComponent::UUWStrategicComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 1.0f; // Check timer at 1 Hz
}

void UUWStrategicComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!CurrentGoal.IsValid())
	{
		CurrentGoal = DefaultGoal;
	}
}

void UUWStrategicComponent::SetGoal(FGameplayTag GoalTag)
{
	if (GoalTag != CurrentGoal)
	{
		const FGameplayTag OldGoal = CurrentGoal;
		CurrentGoal = GoalTag;
		OnGoalChanged.Broadcast(OldGoal, CurrentGoal);

		UE_LOG(LogUWAI, Log, TEXT("StrategicComponent [%s]: Goal changed %s → %s"),
			*GetOwner()->GetName(), *OldGoal.ToString(), *CurrentGoal.ToString());
	}
}

void UUWStrategicComponent::EvaluateGoals()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	FGameplayTag BestGoal = DefaultGoal;

	// Read context from sibling components
	const UUWPersonalityComponent* Personality = Owner->FindComponentByClass<UUWPersonalityComponent>();
	const UUWEmotionComponent* Emotion = Owner->FindComponentByClass<UUWEmotionComponent>();
	const UUWOpinionComponent* Opinion = Owner->FindComponentByClass<UUWOpinionComponent>();
	const UUWRpaiStateAdapter* Adapter = Owner->FindComponentByClass<UUWRpaiStateAdapter>();

	// Survival: low health + high fear → survival goal
	if (Emotion && Emotion->HasEmotion(UWTags::AI_Emotion_Fear, 0.5f))
	{
		FGameplayTag SurvivalGoal = FGameplayTag::RequestGameplayTag(TEXT("UW.AI.Goal.Survival"), false);
		if (SurvivalGoal.IsValid())
		{
			BestGoal = SurvivalGoal;
		}
	}

	// Competition: high rivalry opinion + assertive personality → competitive
	if (Personality && Opinion && Personality->Profile.Assertiveness > 0.7f)
	{
		AActor* Rival = nullptr;
		float HighestRivalry = 0.5f;
		for (AActor* Known : Opinion->GetKnownActors())
		{
			const FUWOpinion Op = Opinion->GetOpinion(Known);
			if (Op.Rivalry > HighestRivalry)
			{
				HighestRivalry = Op.Rivalry;
				Rival = Known;
			}
		}
		if (Rival)
		{
			FGameplayTag CompeteGoal = FGameplayTag::RequestGameplayTag(TEXT("UW.AI.Goal.Compete"), false);
			if (CompeteGoal.IsValid())
			{
				BestGoal = CompeteGoal;
			}
		}
	}

	// Social: warm personality + no immediate threat → social goal
	if (Personality && Personality->Profile.Warmth > 0.7f)
	{
		bool bInDanger = Emotion && Emotion->HasEmotion(UWTags::AI_Emotion_Fear, 0.3f);
		if (!bInDanger)
		{
			FGameplayTag SocialGoal = FGameplayTag::RequestGameplayTag(TEXT("UW.AI.Goal.Socialize"), false);
			if (SocialGoal.IsValid())
			{
				BestGoal = SocialGoal;
			}
		}
	}

	if (BestGoal != CurrentGoal)
	{
		SetGoal(BestGoal);
	}
}

void UUWStrategicComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	EvalTimer += DeltaTime;
	if (EvalTimer >= EvalInterval)
	{
		EvalTimer = 0.0f;
		EvaluateGoals();
	}
}
