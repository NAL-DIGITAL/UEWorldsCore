// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Puzzles/MatchThree/UWMatchThreeTypes.h"
#include "UWMatchThreeBoardPrimitive.generated.h"

class UUWMatchThreeBoardComponent;
class USceneComponent;

/**
 * Signal-wired wrapper around UUWMatchThreeBoardComponent so a match-3 board
 * can be placed into a level and driven by the standard UW signal system.
 *
 *   Signal IN:
 *     "Swap"        with CustomFloats X1 / Y1 / X2 / Y2  → SwapCells({X1,Y1},{X2,Y2})
 *     "Reset"                                           → ResetBoard(InitialSeed)
 *     "Cascade"                                         → DetectCascades (debug / forced)
 *
 *   Signal OUT (to all ConnectedPrimitives):
 *     "OnSwap"      with CustomFloats X1 / Y1 / X2 / Y2
 *     "OnMatch"     with Value = match size, CustomFloats GemType / X / Y for first cell
 *     "OnCascade"   with Value = chain length
 *     "OnGameOver"
 */
UCLASS(Blueprintable, ClassGroup = (UWPuzzle))
class UWGAMEPLAY_API AUWMatchThreeBoardPrimitive : public AUWPrimitive
{
    GENERATED_BODY()

public:
    AUWMatchThreeBoardPrimitive();

    // ========== Components ==========

    /** The owning gameplay component holding the grid + scoring state. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UUWMatchThreeBoardComponent> Board;

    // ========== Settings ==========

    /** Seed used the first time the board is initialised (and on Reset signal). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree|Settings")
    int32 InitialSeed = 1337;

    /** Initialise the board automatically in BeginPlay. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW MatchThree|Settings")
    bool bAutoInitializeOnBeginPlay = true;

    // ========== Primitive Overrides ==========
    virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
    virtual void Reset() override;

protected:
    virtual void BeginPlay() override;

    // Forward component callbacks → primitive signals
    UFUNCTION()
    void HandleMatchFound(const FUWMatchThreeMatch& Match);

    UFUNCTION()
    void HandleCascadeComplete(int32 CascadeChainLength);

    UFUNCTION()
    void HandleGameOver();

    UFUNCTION()
    void HandleCellSwapped(FIntPoint CellA, FIntPoint CellB);

private:
    /** Bind / unbind board delegates. */
    void BindBoardDelegates();
};
