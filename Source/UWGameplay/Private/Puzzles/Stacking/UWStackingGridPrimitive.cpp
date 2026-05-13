// Copyright NALWorlds Team. All Rights Reserved.

#include "Puzzles/Stacking/UWStackingGridPrimitive.h"
#include "Puzzles/Stacking/UWStackingGridComponent.h"

#include "Components/SceneComponent.h"
#include "UWGameplay.h"

AUWStackingGridPrimitive::AUWStackingGridPrimitive()
{
    PrimaryActorTick.bCanEverTick = true; // tick auto-fall
    bReplicates = true;

    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent = Root;

    Grid = CreateDefaultSubobject<UUWStackingGridComponent>(TEXT("StackingGrid"));
}

void AUWStackingGridPrimitive::BeginPlay()
{
    Super::BeginPlay();
    BindGridDelegates();
    if (bAutoInitializeOnBeginPlay && Grid)
    {
        Grid->InitializeGrid(InitialSeed);
    }
}

void AUWStackingGridPrimitive::BindGridDelegates()
{
    if (!Grid)
    {
        return;
    }

    Grid->OnPieceSpawned.RemoveDynamic(this, &AUWStackingGridPrimitive::HandlePieceSpawned);
    Grid->OnPieceLocked.RemoveDynamic(this,  &AUWStackingGridPrimitive::HandlePieceLocked);
    Grid->OnLinesCleared.RemoveDynamic(this, &AUWStackingGridPrimitive::HandleLinesCleared);
    Grid->OnGameOver.RemoveDynamic(this,     &AUWStackingGridPrimitive::HandleGameOver);

    Grid->OnPieceSpawned.AddDynamic(this, &AUWStackingGridPrimitive::HandlePieceSpawned);
    Grid->OnPieceLocked.AddDynamic(this,  &AUWStackingGridPrimitive::HandlePieceLocked);
    Grid->OnLinesCleared.AddDynamic(this, &AUWStackingGridPrimitive::HandleLinesCleared);
    Grid->OnGameOver.AddDynamic(this,     &AUWStackingGridPrimitive::HandleGameOver);
}

void AUWStackingGridPrimitive::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bAutoTickFall && Grid)
    {
        Grid->TickFallTime(DeltaSeconds);
    }
}

void AUWStackingGridPrimitive::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
    Super::ReceiveSignal(Sender, SignalName, Payload);

    if (!Grid)
    {
        return;
    }

    if (SignalName == TEXT("MoveLeft"))
    {
        Grid->MovePiece(-1, 0);
    }
    else if (SignalName == TEXT("MoveRight"))
    {
        Grid->MovePiece(1, 0);
    }
    else if (SignalName == TEXT("MoveDown"))
    {
        Grid->MovePiece(0, 1);
    }
    else if (SignalName == TEXT("Rotate"))
    {
        const float* CCW = Payload.CustomFloats.Find(TEXT("CCW"));
        const bool bClockwise = !(CCW && *CCW > 0.5f);
        Grid->RotatePiece(bClockwise);
    }
    else if (SignalName == TEXT("Drop"))
    {
        Grid->DropPiece();
    }
    else if (SignalName == TEXT("Hold"))
    {
        Grid->HoldPiece();
    }
    else if (SignalName == TEXT("Reset"))
    {
        Grid->ResetGrid(InitialSeed);
    }
}

void AUWStackingGridPrimitive::Reset()
{
    Super::Reset();
    if (Grid)
    {
        Grid->ResetGrid(InitialSeed);
    }
}

void AUWStackingGridPrimitive::HandlePieceSpawned(EUWStackingPieceShape Shape)
{
    FUWSignalPayload Payload;
    Payload.SignalName = TEXT("OnPieceSpawned");
    Payload.RelatedActor = this;
    Payload.CustomFloats.Add(TEXT("Shape"), static_cast<float>(Shape));
    SendSignal(TEXT("OnPieceSpawned"), Payload);
}

void AUWStackingGridPrimitive::HandlePieceLocked()
{
    FUWSignalPayload Payload;
    Payload.SignalName = TEXT("OnPieceLocked");
    Payload.RelatedActor = this;
    SendSignal(TEXT("OnPieceLocked"), Payload);
}

void AUWStackingGridPrimitive::HandleLinesCleared(int32 Count)
{
    FUWSignalPayload Payload;
    Payload.SignalName = TEXT("OnLineCleared");
    Payload.RelatedActor = this;
    Payload.Value = static_cast<float>(Count);
    SendSignal(TEXT("OnLineCleared"), Payload);
}

void AUWStackingGridPrimitive::HandleGameOver()
{
    FUWSignalPayload Payload;
    Payload.SignalName = TEXT("OnGameOver");
    Payload.RelatedActor = this;
    SendSignal(TEXT("OnGameOver"), Payload);
}
