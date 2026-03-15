// Copyright NALWorlds Team. All Rights Reserved.

#include "Progression/UWLevelingComponent.h"
#include "Curves/CurveFloat.h"
#include "Net/UnrealNetwork.h"
#include "UWProgression.h"

UUWLevelingComponent::UUWLevelingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWLevelingComponent::BeginPlay()
{
	Super::BeginPlay();

	CurrentLevel = FMath::Max(StartingLevel, 1);
	TotalXP = GetXPForLevel(CurrentLevel);
}

void UUWLevelingComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWLevelingComponent, CurrentLevel);
	DOREPLIFETIME(UUWLevelingComponent, TotalXP);
}

int32 UUWLevelingComponent::GetXPForNextLevel() const
{
	if (IsMaxLevel())
	{
		return GetXPForLevel(CurrentLevel);
	}
	return GetXPForLevel(CurrentLevel + 1);
}

int32 UUWLevelingComponent::GetXPForLevel(int32 Level) const
{
	if (Level <= 1)
	{
		return 0;
	}

	if (XPCurve)
	{
		return FMath::RoundToInt32(XPCurve->GetFloatValue(static_cast<float>(Level)));
	}

	return DefaultXPForLevel(Level);
}

int32 UUWLevelingComponent::GetXPProgress() const
{
	return TotalXP - GetXPForLevel(CurrentLevel);
}

float UUWLevelingComponent::GetLevelProgress() const
{
	if (IsMaxLevel())
	{
		return 1.0f;
	}

	const int32 CurrentLevelXP = GetXPForLevel(CurrentLevel);
	const int32 NextLevelXP = GetXPForLevel(CurrentLevel + 1);
	const int32 Range = NextLevelXP - CurrentLevelXP;

	if (Range <= 0)
	{
		return 1.0f;
	}

	return FMath::Clamp(static_cast<float>(TotalXP - CurrentLevelXP) / static_cast<float>(Range), 0.0f, 1.0f);
}

bool UUWLevelingComponent::IsMaxLevel() const
{
	return MaxLevel > 0 && CurrentLevel >= MaxLevel;
}

void UUWLevelingComponent::AddXP(int32 Amount, FGameplayTag Source)
{
	if (Amount <= 0 || IsMaxLevel())
	{
		return;
	}

	TotalXP += Amount;

	OnXPGained.Broadcast(Amount, TotalXP, Source);

	UE_LOG(LogUWProgression, Log, TEXT("UWLevelingComponent [%s]: +%d XP (Total: %d, Source: %s)"),
		*GetOwner()->GetName(), Amount, TotalXP, *Source.ToString());

	RecalculateLevel();
}

void UUWLevelingComponent::SetLevel(int32 NewLevel)
{
	NewLevel = FMath::Clamp(NewLevel, 1, MaxLevel > 0 ? MaxLevel : NewLevel);
	CurrentLevel = NewLevel;
	TotalXP = GetXPForLevel(NewLevel);
}

void UUWLevelingComponent::SetTotalXP(int32 NewXP)
{
	TotalXP = FMath::Max(0, NewXP);
	RecalculateLevel();
}

void UUWLevelingComponent::OnRep_Level()
{
	// Client received updated level
}

void UUWLevelingComponent::OnRep_TotalXP()
{
	// Client received updated XP — recalculate level locally
	RecalculateLevel();
}

void UUWLevelingComponent::RecalculateLevel()
{
	const int32 OldLevel = CurrentLevel;
	int32 NewLevel = CurrentLevel;

	// Walk up levels while we have enough XP
	const int32 Cap = MaxLevel > 0 ? MaxLevel : 999;
	while (NewLevel < Cap)
	{
		const int32 XPNeeded = GetXPForLevel(NewLevel + 1);
		if (TotalXP >= XPNeeded)
		{
			NewLevel++;
		}
		else
		{
			break;
		}
	}

	if (NewLevel != OldLevel)
	{
		CurrentLevel = NewLevel;

		// Fire level-up events for each level gained
		for (int32 Level = OldLevel + 1; Level <= NewLevel; ++Level)
		{
			OnLevelUp.Broadcast(Level, Level - 1, TotalXP);
			K2_OnLevelUp(Level, Level - 1);

			UE_LOG(LogUWProgression, Log, TEXT("UWLevelingComponent [%s]: Level up! %d → %d"),
				*GetOwner()->GetName(), Level - 1, Level);
		}
	}
}

int32 UUWLevelingComponent::DefaultXPForLevel(int32 Level) const
{
	// Default formula: Level^2 * 100
	// Level 2 = 400, Level 5 = 2500, Level 10 = 10000, Level 50 = 250000
	return Level * Level * 100;
}
