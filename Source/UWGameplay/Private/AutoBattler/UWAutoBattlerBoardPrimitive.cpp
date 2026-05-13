// Copyright NALWorlds Team. All Rights Reserved.

#include "AutoBattler/UWAutoBattlerBoardPrimitive.h"
#include "AutoBattler/UWAutoBattlerSubsystem.h"
#include "Engine/World.h"

AUWAutoBattlerBoardPrimitive::AUWAutoBattlerBoardPrimitive()
{
    PrimaryActorTick.bCanEverTick = false;
}

void AUWAutoBattlerBoardPrimitive::BeginPlay()
{
    Super::BeginPlay();
    if (UWorld* World = GetWorld())
    {
        CachedAutoBattlerSubsystem = World->GetSubsystem<UUWAutoBattlerSubsystem>();
    }
}

FVector AUWAutoBattlerBoardPrimitive::GridToWorld(FIntPoint GridPos) const
{
    const FVector LocalOffset(
        (static_cast<float>(GridPos.X) + 0.5f) * CellSize,
        (static_cast<float>(GridPos.Y) + 0.5f) * CellSize,
        0.0f);
    return GetActorTransform().TransformPosition(LocalOffset);
}

FIntPoint AUWAutoBattlerBoardPrimitive::WorldToGrid(FVector WorldPos) const
{
    const FVector Local = GetActorTransform().InverseTransformPosition(WorldPos);
    const int32 GX = FMath::FloorToInt(Local.X / CellSize);
    const int32 GY = FMath::FloorToInt(Local.Y / CellSize);
    if (GX < 0 || GX >= GridWidth || GY < 0 || GY >= GridHeight)
    {
        return FIntPoint(-1, -1);
    }
    return FIntPoint(GX, GY);
}

bool AUWAutoBattlerBoardPrimitive::GetOwningPlayerState(FUWAutoBattlerPlayerState& OutState) const
{
    if (UUWAutoBattlerSubsystem* Sub = CachedAutoBattlerSubsystem.Get())
    {
        if (const FUWAutoBattlerPlayerState* State = Sub->GetPlayerState(OwningPlayerSlot))
        {
            OutState = *State;
            return true;
        }
    }
    return false;
}

void AUWAutoBattlerBoardPrimitive::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
    // Defer to base for delegate broadcast + condition gating.
    Super::ReceiveSignal(Sender, SignalName, Payload);

    if (SignalName == FName(TEXT("PhaseChanged")))
    {
        const EUWAutoBattlerPhase NewPhase = static_cast<EUWAutoBattlerPhase>(
            FMath::Clamp(static_cast<int32>(Payload.Value), 0, 3));

        // We don't drive logic from here — the subsystem owns state. But subclasses
        // (Blueprint) can override K2_OnSignalReceived to animate cells per phase.
        (void)NewPhase;
    }
}

void AUWAutoBattlerBoardPrimitive::NotifyUnitPlaced(int32 BoardIdx, AActor* UnitVisual)
{
    FUWSignalPayload Payload;
    Payload.SignalName = FName(TEXT("OnUnitPlaced"));
    Payload.Value = static_cast<float>(BoardIdx);
    Payload.RelatedActor = UnitVisual;
    Payload.Location = GetActorLocation();
    SendSignal(Payload.SignalName, Payload);
}

void AUWAutoBattlerBoardPrimitive::NotifyBattleResult(int32 DamageTaken, bool bWon)
{
    FUWSignalPayload Payload;
    Payload.SignalName = FName(TEXT("OnBattleResult"));
    Payload.Value = static_cast<float>(DamageTaken);
    Payload.bBoolValue = bWon;
    Payload.Location = GetActorLocation();
    SendSignal(Payload.SignalName, Payload);
}
