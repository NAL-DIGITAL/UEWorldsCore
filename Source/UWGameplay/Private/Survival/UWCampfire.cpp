// Copyright NALWorlds Team. All Rights Reserved.

#include "Survival/UWCampfire.h"
#include "Survival/UWSurvivalStatsComponent.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

AUWCampfire::AUWCampfire()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	FireMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FireMesh"));
	FireMesh->SetupAttachment(SceneRoot);
	FireMesh->SetCollisionProfileName(TEXT("BlockAll"));

	WarmthRadius = CreateDefaultSubobject<USphereComponent>(TEXT("WarmthRadius"));
	WarmthRadius->SetupAttachment(SceneRoot);
	WarmthRadius->SetSphereRadius(500.0f);
	WarmthRadius->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	WarmthRadius->SetGenerateOverlapEvents(true);

	LightComponent = CreateDefaultSubobject<UPointLightComponent>(TEXT("LightComponent"));
	LightComponent->SetupAttachment(SceneRoot);
	LightComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 50.0f));
	LightComponent->SetIntensity(0.0f);
	LightComponent->SetLightColor(FLinearColor(1.0f, 0.6f, 0.2f));
	LightComponent->SetAttenuationRadius(600.0f);

	FireParticle = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("FireParticle"));
	FireParticle->SetupAttachment(SceneRoot);
	FireParticle->SetRelativeLocation(FVector(0.0f, 0.0f, 10.0f));
	FireParticle->bAutoActivate = false;

	CookingCollision = CreateDefaultSubobject<USphereComponent>(TEXT("CookingCollision"));
	CookingCollision->SetupAttachment(SceneRoot);
	CookingCollision->SetSphereRadius(100.0f);
	CookingCollision->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	CookingCollision->SetGenerateOverlapEvents(true);
}

void AUWCampfire::BeginPlay()
{
	Super::BeginPlay();

	// Bind warmth overlap events
	WarmthRadius->OnComponentBeginOverlap.AddDynamic(this, &AUWCampfire::OnWarmthOverlapBegin);
	WarmthRadius->OnComponentEndOverlap.AddDynamic(this, &AUWCampfire::OnWarmthOverlapEnd);

	// Initialize visual state
	UpdateLightIntensity();
	UpdateFireEffects();
}

void AUWCampfire::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	if (FireState == EUWCampfireState::Unlit || FireState == EUWCampfireState::Extinguished)
	{
		return;
	}

	// Consume fuel
	if (CurrentFuel > 0.0f)
	{
		CurrentFuel = FMath::Max(CurrentFuel - DeltaTime, 0.0f);
	}

	// Update state transitions based on fuel
	UpdateFireState();

	// Apply warmth to overlapping pawns
	ApplyWarmthToNearbyPawns();

	// Update visual representation
	UpdateLightIntensity();
}

void AUWCampfire::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWCampfire, FireState);
	DOREPLIFETIME(AUWCampfire, CurrentFuel);
}

bool AUWCampfire::LightFire()
{
	if (GetLocalRole() != ROLE_Authority)
	{
		return false;
	}

	// Can't light if already lit
	if (FireState == EUWCampfireState::Lit || FireState == EUWCampfireState::Dying)
	{
		return false;
	}

	// Can't light if extinguished and not relightable
	if (FireState == EUWCampfireState::Extinguished && !bCanBeRelit)
	{
		return false;
	}

	// Need fuel to light
	if (CurrentFuel <= 0.0f)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWCampfire: %s cannot light without fuel"), *GetName());
		return false;
	}

	SetFireState(EUWCampfireState::Lit);
	SetActorTickEnabled(true);

	OnFireLit.Broadcast();
	UE_LOG(LogUWGameplay, Log, TEXT("UWCampfire: %s lit (Fuel: %.1f)"), *GetName(), CurrentFuel);

	return true;
}

void AUWCampfire::ExtinguishFire()
{
	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	if (FireState == EUWCampfireState::Unlit || FireState == EUWCampfireState::Extinguished)
	{
		return;
	}

	SetFireState(EUWCampfireState::Extinguished);
	SetActorTickEnabled(false);

	// Cancel any cooking in progress
	if (bIsCooking)
	{
		GetWorldTimerManager().ClearTimer(CookingTimerHandle);
		bIsCooking = false;
		CurrentCookingItemID = NAME_None;
	}

	OnFireExtinguished.Broadcast();
	UE_LOG(LogUWGameplay, Log, TEXT("UWCampfire: %s extinguished"), *GetName());
}

void AUWCampfire::AddFuel(float Amount)
{
	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	if (Amount <= 0.0f)
	{
		return;
	}

	const float OldFuel = CurrentFuel;
	CurrentFuel = FMath::Clamp(CurrentFuel + Amount, 0.0f, MaxFuel);

	if (CurrentFuel > OldFuel)
	{
		OnFuelAdded.Broadcast(CurrentFuel - OldFuel);

		// If we were dying and fuel is now above the dying threshold, return to Lit
		if (FireState == EUWCampfireState::Dying)
		{
			const float DyingThreshold = FuelDuration * DyingFuelPercent;
			if (CurrentFuel > DyingThreshold)
			{
				SetFireState(EUWCampfireState::Lit);
			}
		}

		UE_LOG(LogUWGameplay, Verbose, TEXT("UWCampfire: %s fuel added (+%.1f, total: %.1f/%.1f)"),
			*GetName(), Amount, CurrentFuel, MaxFuel);
	}
}

bool AUWCampfire::TryAddFuelItem(AActor* Provider, FGameplayTag ItemTag)
{
	if (!Provider)
	{
		return false;
	}

	// Check if the item tag matches the required fuel type
	if (RequiredFuelTag.IsValid())
	{
		if (!ItemTag.IsValid() || !ItemTag.MatchesTag(RequiredFuelTag))
		{
			UE_LOG(LogUWGameplay, Verbose, TEXT("UWCampfire: Item tag %s does not match required %s"),
				*ItemTag.ToString(), *RequiredFuelTag.ToString());
			return false;
		}
	}

	AddFuel(FuelPerItem);
	return true;
}

void AUWCampfire::StartCooking(FName InputItemID)
{
	if (GetLocalRole() != ROLE_Authority)
	{
		return;
	}

	if (!IsLit())
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWCampfire: Cannot cook — fire is not lit"));
		return;
	}

	if (bIsCooking)
	{
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWCampfire: Already cooking %s"), *CurrentCookingItemID.ToString());
		return;
	}

	if (InputItemID.IsNone())
	{
		return;
	}

	CurrentCookingItemID = InputItemID;
	bIsCooking = true;

	GetWorldTimerManager().SetTimer(
		CookingTimerHandle,
		this,
		&AUWCampfire::OnCookingFinished,
		CookingTime,
		false
	);

	UE_LOG(LogUWGameplay, Log, TEXT("UWCampfire: Started cooking %s (%.1f sec)"),
		*InputItemID.ToString(), CookingTime);
}

float AUWCampfire::GetFuelPercent() const
{
	if (MaxFuel <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(CurrentFuel / MaxFuel, 0.0f, 1.0f);
}

bool AUWCampfire::IsLit() const
{
	return FireState == EUWCampfireState::Lit || FireState == EUWCampfireState::Dying;
}

void AUWCampfire::UpdateFireState()
{
	if (FireState != EUWCampfireState::Lit && FireState != EUWCampfireState::Dying)
	{
		return;
	}

	if (CurrentFuel <= 0.0f)
	{
		// Fire has run out of fuel
		SetFireState(EUWCampfireState::Extinguished);
		SetActorTickEnabled(false);

		// Cancel cooking
		if (bIsCooking)
		{
			GetWorldTimerManager().ClearTimer(CookingTimerHandle);
			bIsCooking = false;
			CurrentCookingItemID = NAME_None;
		}

		OnFireExtinguished.Broadcast();
		UE_LOG(LogUWGameplay, Log, TEXT("UWCampfire: %s ran out of fuel"), *GetName());
	}
	else if (FireState == EUWCampfireState::Lit)
	{
		// Check if fuel is low enough to enter dying state
		const float DyingThreshold = FuelDuration * DyingFuelPercent;
		if (CurrentFuel <= DyingThreshold)
		{
			SetFireState(EUWCampfireState::Dying);
			UE_LOG(LogUWGameplay, Verbose, TEXT("UWCampfire: %s is dying (Fuel: %.1f)"), *GetName(), CurrentFuel);
		}
	}
}

void AUWCampfire::ApplyWarmthToNearbyPawns()
{
	// Clean up stale references
	TArray<TWeakObjectPtr<APawn>> StaleEntries;
	for (const TWeakObjectPtr<APawn>& WeakPawn : WarmthOverlappingPawns)
	{
		if (!WeakPawn.IsValid())
		{
			StaleEntries.Add(WeakPawn);
			continue;
		}

		APawn* Pawn = WeakPawn.Get();
		if (UUWSurvivalStatsComponent* SurvivalStats = Pawn->FindComponentByClass<UUWSurvivalStatsComponent>())
		{
			// Calculate warmth based on distance (linear falloff)
			const float Distance = FVector::Dist(GetActorLocation(), Pawn->GetActorLocation());
			const float Radius = WarmthRadius->GetScaledSphereRadius();
			const float DistanceFactor = FMath::Clamp(1.0f - (Distance / Radius), 0.0f, 1.0f);

			// Warmth effect scales with distance and fire state
			float EffectiveWarmth = WarmthAmount * DistanceFactor;
			if (FireState == EUWCampfireState::Dying)
			{
				EffectiveWarmth *= 0.5f; // Dying fire gives half warmth
			}

			// Apply warmth as a temperature offset toward the comfort zone
			const float CurrentTemp = SurvivalStats->GetTemperature();
			const float TargetTemp = CurrentTemp + EffectiveWarmth;
			// Only warm up, don't overheat from campfire
			if (TargetTemp > CurrentTemp && CurrentTemp < SurvivalStats->ComfortTempMax)
			{
				const float ClampedTarget = FMath::Min(TargetTemp, SurvivalStats->ComfortTempMax);
				SurvivalStats->SetTemperature(ClampedTarget);
			}
		}
	}

	for (const TWeakObjectPtr<APawn>& Stale : StaleEntries)
	{
		WarmthOverlappingPawns.Remove(Stale);
	}
}

void AUWCampfire::UpdateLightIntensity()
{
	if (!LightComponent)
	{
		return;
	}

	float TargetIntensity = 0.0f;

	switch (FireState)
	{
	case EUWCampfireState::Lit:
		TargetIntensity = LightIntensity;
		break;

	case EUWCampfireState::Dying:
	{
		// Flicker effect: modulate intensity based on remaining fuel
		const float DyingThreshold = FuelDuration * DyingFuelPercent;
		const float DyingPercent = (DyingThreshold > 0.0f) ? (CurrentFuel / DyingThreshold) : 0.0f;
		// Add a slight random flicker
		const float Flicker = FMath::FRandRange(0.7f, 1.0f);
		TargetIntensity = LightIntensity * DyingPercent * 0.5f * Flicker;
		break;
	}

	case EUWCampfireState::Unlit:
	case EUWCampfireState::Extinguished:
		TargetIntensity = 0.0f;
		break;
	}

	LightComponent->SetIntensity(TargetIntensity);
}

void AUWCampfire::UpdateFireEffects()
{
	if (!FireParticle)
	{
		return;
	}

	switch (FireState)
	{
	case EUWCampfireState::Lit:
		if (!FireParticle->IsActive())
		{
			FireParticle->Activate(true);
		}
		break;

	case EUWCampfireState::Dying:
		// Keep particles active but potentially at reduced rate
		if (!FireParticle->IsActive())
		{
			FireParticle->Activate(true);
		}
		break;

	case EUWCampfireState::Unlit:
	case EUWCampfireState::Extinguished:
		if (FireParticle->IsActive())
		{
			FireParticle->Deactivate();
		}
		break;
	}
}

void AUWCampfire::OnCookingFinished()
{
	if (!bIsCooking)
	{
		return;
	}

	FName CompletedItemID = CurrentCookingItemID;
	bIsCooking = false;
	CurrentCookingItemID = NAME_None;

	OnCookingComplete.Broadcast(CompletedItemID);
	UE_LOG(LogUWGameplay, Log, TEXT("UWCampfire: Finished cooking %s"), *CompletedItemID.ToString());
}

void AUWCampfire::OnWarmthOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	bool bFromSweep, const FHitResult& SweepResult)
{
	if (APawn* Pawn = Cast<APawn>(OtherActor))
	{
		WarmthOverlappingPawns.Add(TWeakObjectPtr<APawn>(Pawn));
	}
}

void AUWCampfire::OnWarmthOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (APawn* Pawn = Cast<APawn>(OtherActor))
	{
		WarmthOverlappingPawns.Remove(TWeakObjectPtr<APawn>(Pawn));
	}
}

void AUWCampfire::SetFireState(EUWCampfireState NewState)
{
	if (FireState == NewState)
	{
		return;
	}

	FireState = NewState;
	UpdateFireEffects();
	UpdateLightIntensity();
}

void AUWCampfire::OnRep_FireState()
{
	UpdateFireEffects();
	UpdateLightIntensity();
}

void AUWCampfire::OnRep_CurrentFuel()
{
	// Client-side visual updates based on replicated fuel level
	UpdateLightIntensity();
}
