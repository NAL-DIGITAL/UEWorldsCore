// Copyright NALWorlds Team. All Rights Reserved.

#include "UWContagionComponent.h"
#include "UWContagionSubsystem.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

UUWContagionComponent::UUWContagionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWContagionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		if (UUWContagionSubsystem* Sub = World->GetSubsystem<UUWContagionSubsystem>())
		{
			Sub->RegisterComponent(this);
		}
	}
}

void UUWContagionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UUWContagionSubsystem* Sub = World->GetSubsystem<UUWContagionSubsystem>())
		{
			Sub->UnregisterComponent(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void UUWContagionComponent::Infect(FGameplayTag PayloadTag, FGameplayTag ContentTag, float Strength)
{
	if (!PayloadTag.IsValid() || Strength <= 0.f)
	{
		return;
	}

	for (FUWCarriedPayload& P : Payloads)
	{
		if (P.PayloadTag == PayloadTag)
		{
			// Refresh: keep the stronger value, allow content overwrite.
			P.Strength = FMath::Max(P.Strength, Strength);
			if (ContentTag.IsValid())
			{
				P.ContentTag = ContentTag;
			}
			return;
		}
	}

	FUWCarriedPayload Entry;
	Entry.PayloadTag = PayloadTag;
	Entry.ContentTag = ContentTag;
	Entry.Strength = Strength;
	Payloads.Add(Entry);
}

void UUWContagionComponent::Cure(FGameplayTag PayloadTag)
{
	Payloads.RemoveAll([&PayloadTag](const FUWCarriedPayload& P)
	{
		return P.PayloadTag == PayloadTag;
	});
}

bool UUWContagionComponent::IsCarrying(FGameplayTag PayloadTag) const
{
	for (const FUWCarriedPayload& P : Payloads)
	{
		if (P.PayloadTag == PayloadTag)
		{
			return P.Strength > 0.f;
		}
	}
	return false;
}

void UUWContagionComponent::ApplyDecay(float Hours)
{
	if (Hours <= 0.f || Payloads.Num() == 0)
	{
		return;
	}

	UWorld* World = GetWorld();
	UUWContagionSubsystem* Sub = World ? World->GetSubsystem<UUWContagionSubsystem>() : nullptr;

	for (int32 Idx = Payloads.Num() - 1; Idx >= 0; --Idx)
	{
		FUWCarriedPayload& P = Payloads[Idx];

		float DecayRate = 0.05f; // sane fallback per hour
		if (Sub)
		{
			FUWContagionDef Def;
			if (Sub->FindContagion(P.PayloadTag, Def))
			{
				DecayRate = Def.DecayPerHour;
			}
		}

		P.Strength -= DecayRate * Hours;

		if (P.Strength <= 0.f)
		{
			Payloads.RemoveAt(Idx);
		}
	}
}
