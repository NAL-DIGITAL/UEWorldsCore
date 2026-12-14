// Copyright NALWorlds Team. All Rights Reserved.
//
// Per-actor faction membership. Attach to any AActor that should participate
// in the UUWFactionMatrixSubsystem reputation web.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWFactionComponent.generated.h"

/**
 * UUWFactionComponent — Tags an actor with a faction identity.
 *
 * FactionTag is replicated so client-side AI / UI can react to faction queries
 * locally. Mutations to the reputation matrix itself must go through the
 * UUWFactionMatrixSubsystem on the server.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWSOCIAL_API UUWFactionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UUWFactionComponent();

    /** This actor's faction (UWTags::Faction_*). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Faction", Replicated)
    FGameplayTag FactionTag;

    /** Get this actor's faction. */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Faction")
    FGameplayTag GetFaction() const { return FactionTag; }

    /** Returns the faction tag of an actor, or an empty tag if missing. */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Faction")
    static FGameplayTag GetActorFaction(const AActor* Actor);

    /** Check if two actors' factions are hostile (rep <= HostileThreshold). */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Faction")
    static bool AreActorsHostile(const AActor* A, const AActor* B);

    /** Check reputation toward another actor's faction. */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Faction")
    static int32 GetReputationToward(const AActor* From, const AActor* Toward);

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
