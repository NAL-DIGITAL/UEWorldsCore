// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Containers/Ticker.h"
#include "GameplayTagContainer.h"
#include "AI/UWInfluenceMapTypes.h"
#include "UWInfluenceMapSubsystem.generated.h"

/**
 * UUWInfluenceMapSubsystem — Analytical (grid-free) influence map system.
 *
 * Based on Game AI Pro 2 Ch29 "Infinite-Resolution Influence Mapping".
 * Instead of storing a grid, influence is computed analytically from source
 * positions using radial falloff functions. A K-D tree per layer accelerates
 * spatial range queries so only nearby sources are evaluated.
 *
 * Typical layers: Threat, Cover, Ally, Objective, Danger.
 *
 * Usage:
 *   uint32 H = AddSource(ThreatTag, EnemyPos, 2000.f, 1.f, EUWInfluenceFalloff::Quadratic);
 *   float Threat = QueryInfluence(ThreatTag, MyPosition);
 *   FVector SafeSpot = FindMinimum(ThreatTag, MyPosition, 3000.f);
 */
UCLASS()
class UWAI_API UUWInfluenceMapSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/**
	 * Add an influence source to a layer.
	 * @return Handle for later removal / movement
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Influence")
	uint32 AddSource(FGameplayTag LayerTag, FVector Position, float Radius,
		float Scale = 1.f, EUWInfluenceFalloff Falloff = EUWInfluenceFalloff::Linear);

	/** Remove a source by handle */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Influence")
	void RemoveSource(FGameplayTag LayerTag, uint32 Handle);

	/** Move an existing source to a new position */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Influence")
	void MoveSource(FGameplayTag LayerTag, uint32 Handle, FVector NewPosition);

	/** Query single layer at position — returns summed influence */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Influence")
	float QueryInfluence(FGameplayTag LayerTag, FVector Position) const;

	/** Query combined: multiple layers with weights (positive = bad, negative = good) */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Influence")
	float QueryCombined(const TMap<FGameplayTag, float>& LayerWeights,
		FVector Position) const;

	/** Find position of minimum influence via gradient descent */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Influence")
	FVector FindMinimum(FGameplayTag LayerTag, FVector Origin,
		float SearchRadius) const;

	/** Clear all sources from a layer */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Influence")
	void ClearLayer(FGameplayTag LayerTag);

protected:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Tick callback: rebuild K-D trees for dirty layers */
	bool TickSubsystem(float DeltaTime);

	FUWInfluenceLayer& GetOrCreateLayer(FGameplayTag LayerTag);
	const FUWInfluenceLayer* FindLayer(FGameplayTag LayerTag) const;

	TMap<FGameplayTag, FUWInfluenceLayer> Layers;
	FTSTicker::FDelegateHandle TickHandle;
};
