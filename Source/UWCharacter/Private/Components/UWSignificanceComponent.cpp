// Copyright NALWorlds Team. All Rights Reserved.

#include "Components/UWSignificanceComponent.h"
#include "SignificanceManager.h"
#include "GameFramework/Actor.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UEWorldsGameplay.h"

// ========== Constructor ==========

UUWSignificanceComponent::UUWSignificanceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bAutoActivate = true;
}

// ========== Lifecycle ==========

void UUWSignificanceComponent::BeginPlay()
{
	Super::BeginPlay();

	InitializeDefaultTierConfigs();
	RegisterOwner();
}

void UUWSignificanceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnregisterOwner();
	Super::EndPlay(EndPlayReason);
}

// ========== Registration ==========

void UUWSignificanceComponent::RegisterOwner()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	USignificanceManager* Manager = USignificanceManager::Get(World);
	if (!Manager)
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWSignificance: SignificanceManager not available"));
		return;
	}

	if (bIsRegistered)
	{
		return;
	}

	const FName TagName = SignificanceTag.IsValid()
		? FName(*SignificanceTag.ToString())
		: FName(TEXT("UW.Default"));

	Manager->RegisterObject(
		Owner,
		TagName,
		[this](USignificanceManager::FManagedObjectInfo* ObjectInfo, const FTransform& Viewpoint) -> float
		{
			return EvaluateSignificance(ObjectInfo, Viewpoint);
		},
		USignificanceManager::EPostSignificanceType::Sequential,
		[this](USignificanceManager::FManagedObjectInfo* ObjectInfo, float OldSignificance, float NewSignificance, bool bFinal)
		{
			PostSignificanceUpdate(ObjectInfo, OldSignificance, NewSignificance, bFinal);
		}
	);

	bIsRegistered = true;
}

void UUWSignificanceComponent::UnregisterOwner()
{
	if (!bIsRegistered)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		bIsRegistered = false;
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		bIsRegistered = false;
		return;
	}

	USignificanceManager* Manager = USignificanceManager::Get(World);
	if (Manager)
	{
		Manager->UnregisterObject(Owner);
	}

	bIsRegistered = false;
}

// ========== Significance Evaluation ==========

float UUWSignificanceComponent::EvaluateSignificance(
	USignificanceManager::FManagedObjectInfo* ObjectInfo,
	const FTransform& Viewpoint) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return 0.0f;
	}

	const float Distance = FVector::Dist(Owner->GetActorLocation(), Viewpoint.GetLocation());
	if (Distance >= MaxDistance)
	{
		return 0.0f;
	}

	// Linear falloff: full BaseSignificance at distance 0, zero at MaxDistance
	const float Alpha = 1.0f - FMath::Clamp(Distance / MaxDistance, 0.0f, 1.0f);
	return BaseSignificance * Alpha;
}

void UUWSignificanceComponent::PostSignificanceUpdate(
	USignificanceManager::FManagedObjectInfo* ObjectInfo,
	float OldSignificance,
	float NewSignificance,
	bool bFinal)
{
	if (bFinal)
	{
		// Object is being unregistered — reset to default state
		CurrentSignificance = 0.0f;
		CurrentTier = EUWSignificanceTier::Dormant;
		return;
	}

	const float PrevSignificance = CurrentSignificance;
	const EUWSignificanceTier PrevTier = CurrentTier;

	CurrentSignificance = NewSignificance;
	CurrentTier = CalculateTier(NewSignificance);

	if (bAutoManageTick)
	{
		ApplyTickInterval(CurrentTier);
	}

	if (!FMath::IsNearlyEqual(PrevSignificance, CurrentSignificance, KINDA_SMALL_NUMBER) || static_cast<uint8>(PrevTier) != static_cast<uint8>(CurrentTier))
	{
		OnSignificanceChanged.Broadcast(PrevSignificance, CurrentSignificance, CurrentTier);
	}
}

// ========== Tier Calculation ==========

EUWSignificanceTier UUWSignificanceComponent::CalculateTier(float Significance) const
{
	// Normalize significance to [0..1] range relative to BaseSignificance
	const float Normalized = (BaseSignificance > 0.0f)
		? FMath::Clamp(Significance / BaseSignificance, 0.0f, 1.0f)
		: 0.0f;

	// Walk tiers from highest to lowest, return first match
	// Order: Critical > High > Medium > Low > Dormant
	static const EUWSignificanceTier TierOrder[] = {
		EUWSignificanceTier::Critical,
		EUWSignificanceTier::High,
		EUWSignificanceTier::Medium,
		EUWSignificanceTier::Low,
		EUWSignificanceTier::Dormant
	};

	for (EUWSignificanceTier Tier : TierOrder)
	{
		if (const FUWSignificanceTierConfig* Config = TierConfigs.Find(Tier))
		{
			if (Normalized >= Config->Threshold)
			{
				return Tier;
			}
		}
	}

	return EUWSignificanceTier::Dormant;
}

void UUWSignificanceComponent::ApplyTickInterval(EUWSignificanceTier Tier)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	if (Tier == EUWSignificanceTier::Dormant)
	{
		// Disable ticking entirely for dormant actors
		Owner->SetActorTickEnabled(false);
		return;
	}

	// Ensure tick is enabled when not dormant
	Owner->SetActorTickEnabled(true);

	if (const FUWSignificanceTierConfig* Config = TierConfigs.Find(Tier))
	{
		// TickIntervalMultiplier of 1.0 means default (0 interval).
		// Higher multipliers slow down ticking.
		const float Interval = FMath::Max(0.0f, (Config->TickIntervalMultiplier - 1.0f) * 0.033f);
		Owner->SetActorTickInterval(Interval);
	}
	else
	{
		Owner->SetActorTickInterval(0.0f);
	}
}

// ========== Default Tier Setup ==========

void UUWSignificanceComponent::InitializeDefaultTierConfigs()
{
	if (TierConfigs.Num() > 0)
	{
		return;
	}

	// Critical: normalized >= 0.9, tick at full rate
	TierConfigs.Add(EUWSignificanceTier::Critical, { 0.9f, 1.0f });
	// High: normalized >= 0.6, slight reduction
	TierConfigs.Add(EUWSignificanceTier::High, { 0.6f, 2.0f });
	// Medium: normalized >= 0.3, moderate reduction
	TierConfigs.Add(EUWSignificanceTier::Medium, { 0.3f, 4.0f });
	// Low: normalized >= 0.05, aggressive reduction
	TierConfigs.Add(EUWSignificanceTier::Low, { 0.05f, 8.0f });
	// Dormant: below 0.05, actor stops ticking
	TierConfigs.Add(EUWSignificanceTier::Dormant, { 0.0f, 0.0f });
}

// ========== Static Helpers ==========

void UUWSignificanceComponent::RegisterWithTag(AActor* Actor, FGameplayTag Tag)
{
	if (!Actor)
	{
		return;
	}

	UUWSignificanceComponent* Comp = Actor->FindComponentByClass<UUWSignificanceComponent>();
	if (!Comp)
	{
		Comp = NewObject<UUWSignificanceComponent>(Actor, NAME_None, RF_Transient);
		Comp->RegisterComponent();
	}

	Comp->SignificanceTag = Tag;

	// Re-register if already registered to pick up the new tag
	if (Comp->bIsRegistered)
	{
		Comp->UnregisterOwner();
	}
	Comp->RegisterOwner();
}

void UUWSignificanceComponent::UnregisterAll(AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	UUWSignificanceComponent* Comp = Actor->FindComponentByClass<UUWSignificanceComponent>();
	if (Comp)
	{
		Comp->UnregisterOwner();
	}
}
