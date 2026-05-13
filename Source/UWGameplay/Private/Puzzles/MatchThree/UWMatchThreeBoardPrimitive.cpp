// Copyright NALWorlds Team. All Rights Reserved.

#include "Puzzles/MatchThree/UWMatchThreeBoardPrimitive.h"
#include "Puzzles/MatchThree/UWMatchThreeBoardComponent.h"

#include "Components/SceneComponent.h"
#include "UWGameplay.h"

AUWMatchThreeBoardPrimitive::AUWMatchThreeBoardPrimitive()
{
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;

    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;

    Board = CreateDefaultSubobject<UUWMatchThreeBoardComponent>(TEXT("MatchThreeBoard"));
}

void AUWMatchThreeBoardPrimitive::BeginPlay()
{
    Super::BeginPlay();

    BindBoardDelegates();

    if (bAutoInitializeOnBeginPlay && Board)
    {
        Board->InitializeBoard(InitialSeed);
    }
}

void AUWMatchThreeBoardPrimitive::BindBoardDelegates()
{
    if (!Board)
    {
        return;
    }
    // Bind once — re-binding the same UFUNCTION is a no-op for dynamic delegates
    // but we still guard to avoid double broadcasts after Reset.
    Board->OnCellSwapped.RemoveDynamic(this,      &AUWMatchThreeBoardPrimitive::HandleCellSwapped);
    Board->OnMatchFound.RemoveDynamic(this,       &AUWMatchThreeBoardPrimitive::HandleMatchFound);
    Board->OnCascadeComplete.RemoveDynamic(this,  &AUWMatchThreeBoardPrimitive::HandleCascadeComplete);
    Board->OnGameOver.RemoveDynamic(this,         &AUWMatchThreeBoardPrimitive::HandleGameOver);

    Board->OnCellSwapped.AddDynamic(this,     &AUWMatchThreeBoardPrimitive::HandleCellSwapped);
    Board->OnMatchFound.AddDynamic(this,      &AUWMatchThreeBoardPrimitive::HandleMatchFound);
    Board->OnCascadeComplete.AddDynamic(this, &AUWMatchThreeBoardPrimitive::HandleCascadeComplete);
    Board->OnGameOver.AddDynamic(this,        &AUWMatchThreeBoardPrimitive::HandleGameOver);
}

void AUWMatchThreeBoardPrimitive::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
    Super::ReceiveSignal(Sender, SignalName, Payload);

    if (!Board)
    {
        return;
    }

    if (SignalName == TEXT("Swap"))
    {
        const float* X1 = Payload.CustomFloats.Find(TEXT("X1"));
        const float* Y1 = Payload.CustomFloats.Find(TEXT("Y1"));
        const float* X2 = Payload.CustomFloats.Find(TEXT("X2"));
        const float* Y2 = Payload.CustomFloats.Find(TEXT("Y2"));
        if (!X1 || !Y1 || !X2 || !Y2)
        {
            UE_LOG(LogUWGameplay, Warning,
                TEXT("UWMatchThreeBoardPrimitive: Swap signal missing CustomFloats X1/Y1/X2/Y2"));
            return;
        }
        const FIntPoint A(FMath::RoundToInt(*X1), FMath::RoundToInt(*Y1));
        const FIntPoint B(FMath::RoundToInt(*X2), FMath::RoundToInt(*Y2));
        Board->SwapCells(A, B);
    }
    else if (SignalName == TEXT("Reset"))
    {
        Board->ResetBoard(InitialSeed);
    }
    else if (SignalName == TEXT("Cascade"))
    {
        Board->DetectCascades();
    }
}

void AUWMatchThreeBoardPrimitive::Reset()
{
    Super::Reset();
    if (Board)
    {
        Board->ResetBoard(InitialSeed);
    }
}

void AUWMatchThreeBoardPrimitive::HandleCellSwapped(FIntPoint CellA, FIntPoint CellB)
{
    FUWSignalPayload Payload;
    Payload.SignalName = TEXT("OnSwap");
    Payload.RelatedActor = this;
    Payload.CustomFloats.Add(TEXT("X1"), static_cast<float>(CellA.X));
    Payload.CustomFloats.Add(TEXT("Y1"), static_cast<float>(CellA.Y));
    Payload.CustomFloats.Add(TEXT("X2"), static_cast<float>(CellB.X));
    Payload.CustomFloats.Add(TEXT("Y2"), static_cast<float>(CellB.Y));
    SendSignal(TEXT("OnSwap"), Payload);
}

void AUWMatchThreeBoardPrimitive::HandleMatchFound(const FUWMatchThreeMatch& Match)
{
    FUWSignalPayload Payload;
    Payload.SignalName = TEXT("OnMatch");
    Payload.RelatedActor = this;
    Payload.Value = static_cast<float>(Match.Cells.Num());
    Payload.CustomFloats.Add(TEXT("GemType"), static_cast<float>(Match.GemType));
    if (Match.Cells.Num() > 0)
    {
        Payload.CustomFloats.Add(TEXT("X"), static_cast<float>(Match.Cells[0].X));
        Payload.CustomFloats.Add(TEXT("Y"), static_cast<float>(Match.Cells[0].Y));
    }
    SendSignal(TEXT("OnMatch"), Payload);
}

void AUWMatchThreeBoardPrimitive::HandleCascadeComplete(int32 CascadeChainLength)
{
    FUWSignalPayload Payload;
    Payload.SignalName = TEXT("OnCascade");
    Payload.RelatedActor = this;
    Payload.Value = static_cast<float>(CascadeChainLength);
    SendSignal(TEXT("OnCascade"), Payload);
}

void AUWMatchThreeBoardPrimitive::HandleGameOver()
{
    FUWSignalPayload Payload;
    Payload.SignalName = TEXT("OnGameOver");
    Payload.RelatedActor = this;
    SendSignal(TEXT("OnGameOver"), Payload);
}
