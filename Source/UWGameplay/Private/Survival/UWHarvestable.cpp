// Copyright NALWorlds Team. All Rights Reserved.

#include "Survival/UWHarvestable.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SceneComponent.h"
#include "TimerManager.h"

AUWHarvestable::AUWHarvestable()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	ResourceMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ResourceMesh"));
	ResourceMesh->SetupAttachment(SceneRoot);
	ResourceMesh->SetCollisionProfileName(TEXT("BlockAll"));

	InteractionCollision = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionCollision"));
	InteractionCollision->SetupAttachment(SceneRoot);
	InteractionCollision->SetSphereRadius(200.0f);
	InteractionCollision->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionCollision->SetGenerateOverlapEvents(true);
}

void AUWHarvestable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWHarvestable, CurrentResources);
	DOREPLIFETIME(AUWHarvestable, HarvestState);
}

int32 AUWHarvestable::TryHarvest(AActor* Harvester, FGameplayTag ToolTag)
{
	if (!Harvester)
	{
		return 0;
	}

	if (GetLocalRole() != ROLE_Authority)
	{
		return 0;
	}

	// Check if there are resources to harvest
	if (CurrentResources <= 0 || HarvestState == EUWHarvestState::Depleted || HarvestState == EUWHarvestState::Regrowing)
	{
		return 0;
	}

	// Check tool requirement
	if (RequiredToolTag.IsValid())
	{
		if (!ToolTag.IsValid() || !ToolTag.MatchesTag(RequiredToolTag))
		{
			UE_LOG(LogUWGameplay, Verbose, TEXT("UWHarvestable: %s requires tool tag %s, got %s"),
				*GetName(), *RequiredToolTag.ToString(), *ToolTag.ToString());
			return 0;
		}
	}

	// Check harvest cooldown for this actor
	TWeakObjectPtr<AActor> WeakHarvester(Harvester);
	if (FTimerHandle* CooldownHandle = HarvestCooldowns.Find(WeakHarvester))
	{
		if (GetWorldTimerManager().IsTimerActive(*CooldownHandle))
		{
			return 0;
		}
	}

	// Calculate actual harvest amount
	const int32 ActualHarvest = FMath::Min(HarvestAmount, CurrentResources);
	CurrentResources -= ActualHarvest;

	// Set harvest cooldown
	FTimerHandle& CooldownTimer = HarvestCooldowns.FindOrAdd(WeakHarvester);
	GetWorldTimerManager().SetTimer(CooldownTimer, HarvestTime, false);

	// Update state
	UpdateHarvestState();
	UpdateVisuals();

	// Fire harvested event
	OnHarvested.Broadcast(Harvester, ActualHarvest);

	UE_LOG(LogUWGameplay, Log, TEXT("UWHarvestable: %s harvested %d from %s (Remaining: %d/%d)"),
		*Harvester->GetName(), ActualHarvest, *GetName(), CurrentResources, MaxResources);

	// Check for bonus drop
	if (BonusDropChance > 0.0f && !BonusDropID.IsNone())
	{
		const float Roll = FMath::FRand();
		if (Roll <= BonusDropChance)
		{
			UE_LOG(LogUWGameplay, Log, TEXT("UWHarvestable: Bonus drop %s from %s"),
				*BonusDropID.ToString(), *GetName());
			// Bonus drop is signaled via the OnHarvested event; the game mode or
			// inventory system should listen and grant the BonusDropID item.
			// We broadcast an additional harvest event with 0 amount and the bonus item.
			OnHarvested.Broadcast(Harvester, 0);
		}
	}

	// Check depletion
	if (CurrentResources <= 0)
	{
		CurrentResources = 0;
		HarvestState = EUWHarvestState::Depleted;
		UpdateVisuals();
		OnDepleted.Broadcast();

		UE_LOG(LogUWGameplay, Log, TEXT("UWHarvestable: %s depleted"), *GetName());

		// Start regrowth if enabled
		if (bRegrows)
		{
			StartRegrowth();
		}
	}

	return ActualHarvest;
}

float AUWHarvestable::GetResourcePercent() const
{
	if (MaxResources <= 0)
	{
		return 0.0f;
	}
	return static_cast<float>(CurrentResources) / static_cast<float>(MaxResources);
}

void AUWHarvestable::ForceDeplete()
{
	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	CurrentResources = 0;
	HarvestState = EUWHarvestState::Depleted;
	UpdateVisuals();
	OnDepleted.Broadcast();

	if (bRegrows)
	{
		StartRegrowth();
	}
}

void AUWHarvestable::ForceRegrow()
{
	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	// Cancel any active regrowth timers
	GetWorldTimerManager().ClearTimer(RegrowDelayTimerHandle);
	GetWorldTimerManager().ClearTimer(RegrowTickTimerHandle);

	CurrentResources = MaxResources;
	HarvestState = EUWHarvestState::Full;
	UpdateVisuals();
	OnRegrown.Broadcast();

	UE_LOG(LogUWGameplay, Log, TEXT("UWHarvestable: %s force regrown"), *GetName());
}

void AUWHarvestable::StartRegrowth()
{
	HarvestState = EUWHarvestState::Regrowing;

	// Wait for RegrowTime before starting regrow ticks
	GetWorldTimerManager().SetTimer(
		RegrowDelayTimerHandle,
		this,
		&AUWHarvestable::BeginRegrowTicks,
		RegrowTime,
		false
	);

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWHarvestable: %s will start regrowing in %.1f sec"),
		*GetName(), RegrowTime);
}

void AUWHarvestable::BeginRegrowTicks()
{
	// Start periodic regrowth
	GetWorldTimerManager().SetTimer(
		RegrowTickTimerHandle,
		this,
		&AUWHarvestable::RegrowTick,
		RegrowInterval,
		true // looping
	);
}

void AUWHarvestable::RegrowTick()
{
	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	CurrentResources = FMath::Min(CurrentResources + RegrowAmount, MaxResources);
	UpdateHarvestState();
	UpdateVisuals();

	if (CurrentResources >= MaxResources)
	{
		// Fully regrown — stop the timer
		GetWorldTimerManager().ClearTimer(RegrowTickTimerHandle);
		HarvestState = EUWHarvestState::Full;
		OnRegrown.Broadcast();

		UE_LOG(LogUWGameplay, Log, TEXT("UWHarvestable: %s fully regrown"), *GetName());
	}
}

void AUWHarvestable::UpdateHarvestState()
{
	if (CurrentResources >= MaxResources)
	{
		HarvestState = EUWHarvestState::Full;
	}
	else if (CurrentResources <= 0)
	{
		// State is set to Depleted or Regrowing by the caller
	}
	else if (HarvestState != EUWHarvestState::Regrowing)
	{
		HarvestState = EUWHarvestState::Partial;
	}
}

void AUWHarvestable::UpdateVisuals()
{
	if (!ResourceMesh)
	{
		return;
	}

	switch (HarvestState)
	{
	case EUWHarvestState::Full:
		ResourceMesh->SetVisibility(true);
		ResourceMesh->SetWorldScale3D(FVector(1.0f));
		break;

	case EUWHarvestState::Partial:
	{
		// Scale mesh based on remaining resources
		const float Percent = GetResourcePercent();
		const float MinScale = 0.3f;
		const float Scale = FMath::Lerp(MinScale, 1.0f, Percent);
		ResourceMesh->SetWorldScale3D(FVector(Scale));
		break;
	}

	case EUWHarvestState::Depleted:
		// Hide or make very small when depleted
		ResourceMesh->SetWorldScale3D(FVector(0.1f));
		break;

	case EUWHarvestState::Regrowing:
	{
		// Gradually scale back up
		const float Percent = GetResourcePercent();
		const float MinScale = 0.1f;
		const float Scale = FMath::Lerp(MinScale, 1.0f, Percent);
		ResourceMesh->SetWorldScale3D(FVector(Scale));
		break;
	}
	}
}

void AUWHarvestable::OnRep_CurrentResources()
{
	UpdateVisuals();
}

void AUWHarvestable::OnRep_HarvestState()
{
	UpdateVisuals();
}
