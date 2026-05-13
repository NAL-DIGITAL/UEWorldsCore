// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "AutoBattler/UWAutoBattlerTypes.h"
#include "UWAutoBattlerBoardPrimitive.generated.h"

class UUWAutoBattlerSubsystem;

/**
 * UWAutoBattlerBoardPrimitive — Visual board surface for a single player.
 *
 * Renders an 8x8 grid in world space. Pawn placement is purely visual — the
 * authoritative game state lives in UUWAutoBattlerSubsystem::PlayerStates.
 *
 * Signal IN (received from world / other primitives):
 *   - "PhaseChanged"    payload.bBoolValue = (NewPhase == Combat),
 *                       payload.Value = static_cast<float>(NewPhase)
 *
 * Signal OUT (sent to ConnectedPrimitives):
 *   - "OnUnitPlaced"    payload.Value = BoardIdx, RelatedActor = unit visual
 *   - "OnBattleResult"  payload.Value = damage taken, bBoolValue = won?
 *
 * The board listens to its assigned PlayerID. Each cell is a FVector relative
 * offset multiplied by CellSize from this actor's origin.
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWAutoBattlerBoardPrimitive : public AUWPrimitive
{
    GENERATED_BODY()

public:
    AUWAutoBattlerBoardPrimitive();

    // ========== Identity ==========

    /** Owning player slot index (per autobattler subsystem). Multiple boards, one per player. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Board")
    int32 OwningPlayerSlot = 0;

    /** Cell size in unreal units. 100 (1m) is the default. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Board", meta = (ClampMin = "1.0"))
    float CellSize = 100.0f;

    /** Logical grid width. Autochess standard = 8. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Board", meta = (ClampMin = "1"))
    int32 GridWidth = 8;

    /** Logical grid height. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Board", meta = (ClampMin = "1"))
    int32 GridHeight = 8;

    // ========== Queries ==========

    /** Convert a grid coordinate to a world location centered on the cell. */
    UFUNCTION(BlueprintPure, Category = "AutoBattler|Board")
    FVector GridToWorld(FIntPoint GridPos) const;

    /** Convert a world location to its nearest grid coordinate. (-1,-1) if outside. */
    UFUNCTION(BlueprintPure, Category = "AutoBattler|Board")
    FIntPoint WorldToGrid(FVector WorldPos) const;

    /** Get a copy of the owning player's current state (empty if unregistered). */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Board")
    bool GetOwningPlayerState(FUWAutoBattlerPlayerState& OutState) const;

    // ========== Signal Hook ==========

    /** Override to react to phase changes routed via signals. */
    virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;

    /** Broadcast an "OnUnitPlaced" signal — called by gameplay code after subsystem
     *  reports a successful PlaceUnit. UnitVisual may be null. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Board")
    void NotifyUnitPlaced(int32 BoardIdx, AActor* UnitVisual);

    /** Broadcast an "OnBattleResult" signal after a Combat phase resolves. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Board")
    void NotifyBattleResult(int32 DamageTaken, bool bWon);

protected:
    virtual void BeginPlay() override;

    /** Cached subsystem pointer for fast lookups in queries. */
    UPROPERTY()
    TObjectPtr<UUWAutoBattlerSubsystem> CachedAutoBattlerSubsystem;
};
