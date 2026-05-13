// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Puzzles/Stacking/UWStackingTypes.h"
#include "UWStackingGridPrimitive.generated.h"

class UUWStackingGridComponent;

/**
 * Signal-wired wrapper around UUWStackingGridComponent.
 *
 *   Signal IN:
 *     "MoveLeft"   → MovePiece(-1, 0)
 *     "MoveRight"  → MovePiece(+1, 0)
 *     "MoveDown"   → MovePiece( 0,+1)
 *     "Rotate"     → RotatePiece(true) — clockwise. CustomFloats["CCW"] == 1.0 inverts.
 *     "Drop"       → DropPiece (hard drop)
 *     "Hold"       → HoldPiece
 *     "Reset"      → ResetGrid(InitialSeed)
 *
 *   Signal OUT:
 *     "OnPieceSpawned" (CustomFloats Shape)
 *     "OnPieceLocked"
 *     "OnLineCleared"  (Value = count)
 *     "OnGameOver"
 */
UCLASS(Blueprintable, ClassGroup = (UWPuzzle))
class UWGAMEPLAY_API AUWStackingGridPrimitive : public AUWPrimitive
{
    GENERATED_BODY()

public:
    AUWStackingGridPrimitive();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UUWStackingGridComponent> Grid;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking|Settings")
    int32 InitialSeed = 1337;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking|Settings")
    bool bAutoInitializeOnBeginPlay = true;

    /** If true, primitive ticks the grid's auto-fall timer using actor tick. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Stacking|Settings")
    bool bAutoTickFall = true;

    virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
    virtual void Reset() override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;

    UFUNCTION()
    void HandlePieceSpawned(EUWStackingPieceShape Shape);

    UFUNCTION()
    void HandlePieceLocked();

    UFUNCTION()
    void HandleLinesCleared(int32 Count);

    UFUNCTION()
    void HandleGameOver();

private:
    void BindGridDelegates();
};
