// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWPopComponent — attaches a "population unit" to an actor.
// One actor can represent a town's worker pop, an aristocrat household, etc.
// Auto-registers with UUWMacroEconomySubsystem so its demand affects the global market.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWPopComponent.generated.h"

UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWMACROECONOMY_API UUWPopComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWPopComponent();

	/** Which social strata this pop belongs to (UW.Strata.Worker, etc.). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pop")
	FGameplayTag StrataTag;

	/** Number of people this pop represents (1 = single household, 1000 = small town worker pop). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pop", meta = (ClampMin = "0.0"))
	float PopSize = 1.f;

	/** Liquid wealth (currency units). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pop", meta = (ClampMin = "0.0"))
	float Wealth = 100.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
