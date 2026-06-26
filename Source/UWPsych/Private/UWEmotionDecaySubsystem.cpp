// Copyright NALWorlds Team. All Rights Reserved.

#include "UWEmotionDecaySubsystem.h"

#include "UWPsychEmotionComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

void UUWEmotionDecaySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FTimerManager& TM = World->GetTimerManager();

	const float NearInterval = (NearTickRateHz > 0.0f) ? (1.0f / NearTickRateHz) : 0.2f;
	const float FarInterval  = (FarTickRateHz  > 0.0f) ? (1.0f / FarTickRateHz)  : 1.0f;

	TM.SetTimer(NearTimer, FTimerDelegate::CreateUObject(this, &UUWEmotionDecaySubsystem::TickNear),
		NearInterval, /*bLoop*/ true);
	TM.SetTimer(FarTimer,  FTimerDelegate::CreateUObject(this, &UUWEmotionDecaySubsystem::TickFar),
		FarInterval,  /*bLoop*/ true);
}

void UUWEmotionDecaySubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		FTimerManager& TM = World->GetTimerManager();
		TM.ClearTimer(NearTimer);
		TM.ClearTimer(FarTimer);
	}
	Registered.Reset();

	Super::Deinitialize();
}

bool UUWEmotionDecaySubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	// Only run in actual gameplay worlds (PIE, Game). Editor/EditorPreview do not need decay.
	return WorldType == EWorldType::Game
		|| WorldType == EWorldType::PIE
		|| WorldType == EWorldType::GamePreview;
}

void UUWEmotionDecaySubsystem::RegisterComponent(UUWPsychEmotionComponent* Component)
{
	if (!Component)
	{
		return;
	}

	// Avoid duplicate registrations (BeginPlay can fire under odd seamless-travel paths).
	const TWeakObjectPtr<UUWPsychEmotionComponent> Weak(Component);
	if (Registered.Contains(Weak))
	{
		return;
	}
	Registered.Add(Weak);
}

void UUWEmotionDecaySubsystem::UnregisterComponent(UUWPsychEmotionComponent* Component)
{
	if (!Component)
	{
		return;
	}
	const TWeakObjectPtr<UUWPsychEmotionComponent> Weak(Component);
	Registered.RemoveSingleSwap(Weak, EAllowShrinking::No);
}

float UUWEmotionDecaySubsystem::MinDistanceSqToAnyPlayer(const AActor* Actor) const
{
	if (!Actor)
	{
		return TNumericLimits<float>::Max();
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return TNumericLimits<float>::Max();
	}

	const FVector ActorLoc = Actor->GetActorLocation();
	float BestSq = TNumericLimits<float>::Max();

	// Iterate all PlayerControllers (covers split-screen, listen-server clients, dedicated-server hosted PCs).
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		// Prefer the controlled pawn; fall back to the PC's POV (camera) location for spectators.
		FVector PlayerLoc = FVector::ZeroVector;
		if (const APawn* Pawn = PC->GetPawn())
		{
			PlayerLoc = Pawn->GetActorLocation();
		}
		else
		{
			FVector CamLoc;
			FRotator CamRot;
			PC->GetPlayerViewPoint(CamLoc, CamRot);
			PlayerLoc = CamLoc;
		}

		const float DistSq = FVector::DistSquared(ActorLoc, PlayerLoc);
		if (DistSq < BestSq)
		{
			BestSq = DistSq;
		}
	}

	return BestSq;
}

void UUWEmotionDecaySubsystem::TickNear()
{
	if (NearTickRateHz <= 0.0f)
	{
		return;
	}

	const float Delta  = 1.0f / NearTickRateHz;
	const float NearSq = NearDistanceCm * NearDistanceCm;

	for (int32 i = Registered.Num() - 1; i >= 0; --i)
	{
		UUWPsychEmotionComponent* C = Registered[i].Get();
		if (!C)
		{
			Registered.RemoveAtSwap(i, 1, EAllowShrinking::No);
			continue;
		}

		const AActor* Owner = C->GetOwner();
		if (!Owner)
		{
			continue;
		}

		const float DistSq = MinDistanceSqToAnyPlayer(Owner);
		if (DistSq <= NearSq)
		{
			C->DecayStep(Delta);
		}
	}
}

void UUWEmotionDecaySubsystem::TickFar()
{
	if (FarTickRateHz <= 0.0f)
	{
		return;
	}

	const float Delta  = 1.0f / FarTickRateHz;
	const float NearSq = NearDistanceCm * NearDistanceCm;

	for (int32 i = Registered.Num() - 1; i >= 0; --i)
	{
		UUWPsychEmotionComponent* C = Registered[i].Get();
		if (!C)
		{
			Registered.RemoveAtSwap(i, 1, EAllowShrinking::No);
			continue;
		}

		const AActor* Owner = C->GetOwner();
		if (!Owner)
		{
			continue;
		}

		const float DistSq = MinDistanceSqToAnyPlayer(Owner);
		// Strictly greater so a component is processed by exactly one timer per period.
		if (DistSq > NearSq)
		{
			C->DecayStep(Delta);
		}
	}
}
