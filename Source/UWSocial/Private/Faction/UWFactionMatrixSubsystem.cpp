// Copyright NALWorlds Team. All Rights Reserved.

#include "Faction/UWFactionMatrixSubsystem.h"

#include "Core/UWGameplayMessageSubsystem.h"
#include "Core/UWSimulationTags.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

UUWFactionMatrixSubsystem* UUWFactionMatrixSubsystem::Get(const UObject* WorldContextObject)
{
    if (!WorldContextObject)
    {
        return nullptr;
    }
    if (UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr)
    {
        return World->GetSubsystem<UUWFactionMatrixSubsystem>();
    }
    return nullptr;
}

void UUWFactionMatrixSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Reputations.Reset();
    ReputationCache.Reset();
    bCacheDirty = true;
}

void UUWFactionMatrixSubsystem::Deinitialize()
{
    Reputations.Reset();
    ReputationCache.Reset();
    bCacheDirty = true;
    Super::Deinitialize();
}

// ============================================================================
// Symmetric key
// ============================================================================

uint64 UUWFactionMatrixSubsystem::MakeKey(FGameplayTag A, FGameplayTag B)
{
    uint32 HA = GetTypeHash(A);
    uint32 HB = GetTypeHash(B);
    if (HA > HB)
    {
        Swap(HA, HB);
    }
    return (static_cast<uint64>(HA) << 32) | static_cast<uint64>(HB);
}

void UUWFactionMatrixSubsystem::RebuildCacheIfDirty() const
{
    if (!bCacheDirty)
    {
        return;
    }
    ReputationCache.Reset();
    ReputationCache.Reserve(Reputations.Num());
    for (const FUWFactionPair& Pair : Reputations)
    {
        ReputationCache.Add(MakeKey(Pair.FactionA, Pair.FactionB), Pair.Reputation);
    }
    bCacheDirty = false;
}

int32 UUWFactionMatrixSubsystem::FindEntryIndex(FGameplayTag A, FGameplayTag B) const
{
    const uint64 Key = MakeKey(A, B);
    for (int32 Index = 0; Index < Reputations.Num(); ++Index)
    {
        const FUWFactionPair& Pair = Reputations[Index];
        if (MakeKey(Pair.FactionA, Pair.FactionB) == Key)
        {
            return Index;
        }
    }
    return INDEX_NONE;
}

// ============================================================================
// Read API
// ============================================================================

int32 UUWFactionMatrixSubsystem::GetReputation(FGameplayTag FactionA, FGameplayTag FactionB) const
{
    if (!FactionA.IsValid() || !FactionB.IsValid())
    {
        return 0;
    }
    // Same faction with itself: maximum affinity. Useful for "is this NPC one of us"
    // checks without populating self-pairs in the matrix.
    if (FactionA == FactionB)
    {
        return MaxReputation;
    }

    RebuildCacheIfDirty();
    const int32* Found = ReputationCache.Find(MakeKey(FactionA, FactionB));
    return Found ? *Found : 0;
}

bool UUWFactionMatrixSubsystem::IsHostile(FGameplayTag A, FGameplayTag B) const
{
    return GetReputation(A, B) <= HostileThreshold;
}

bool UUWFactionMatrixSubsystem::IsFriendly(FGameplayTag A, FGameplayTag B) const
{
    return GetReputation(A, B) >= FriendlyThreshold;
}

void UUWFactionMatrixSubsystem::GetAllReputations(TArray<FUWFactionPair>& OutPairs) const
{
    OutPairs = Reputations;
}

// ============================================================================
// Write API
// ============================================================================

int32 UUWFactionMatrixSubsystem::SetReputationInternal(FGameplayTag A, FGameplayTag B, int32 Value)
{
    const int32 Clamped = FMath::Clamp(Value, MinReputation, MaxReputation);
    const int32 Index = FindEntryIndex(A, B);
    if (Index != INDEX_NONE)
    {
        Reputations[Index].Reputation = Clamped;
    }
    else
    {
        Reputations.Emplace(A, B, Clamped);
    }
    InvalidateCache();
    return Clamped;
}

void UUWFactionMatrixSubsystem::SetReputation(FGameplayTag FactionA, FGameplayTag FactionB, int32 Value)
{
    if (!FactionA.IsValid() || !FactionB.IsValid() || FactionA == FactionB)
    {
        return;
    }
    const int32 OldValue = GetReputation(FactionA, FactionB);
    const int32 NewValue = SetReputationInternal(FactionA, FactionB, Value);
    if (NewValue != OldValue)
    {
        OnReputationChanged.Broadcast(FactionA, FactionB, NewValue);
        BroadcastReputationEvent(FactionA, FactionB, NewValue - OldValue, NewValue);
    }
}

void UUWFactionMatrixSubsystem::ModifyReputation(FGameplayTag FactionA, FGameplayTag FactionB, int32 Delta)
{
    if (!FactionA.IsValid() || !FactionB.IsValid() || FactionA == FactionB || Delta == 0)
    {
        return;
    }
    const int32 OldValue = GetReputation(FactionA, FactionB);
    const int32 NewValue = SetReputationInternal(FactionA, FactionB, OldValue + Delta);
    if (NewValue != OldValue)
    {
        OnReputationChanged.Broadcast(FactionA, FactionB, NewValue);
        BroadcastReputationEvent(FactionA, FactionB, NewValue - OldValue, NewValue);
    }
}

void UUWFactionMatrixSubsystem::SetFactionBaseline(FGameplayTag A, FGameplayTag B, int32 BaselineReputation)
{
    if (!A.IsValid() || !B.IsValid() || A == B)
    {
        return;
    }
    // Baseline only if no relationship is recorded yet — never overwrite
    // a runtime-evolved relationship with a static baseline.
    if (FindEntryIndex(A, B) != INDEX_NONE)
    {
        return;
    }
    const int32 NewValue = SetReputationInternal(A, B, BaselineReputation);
    OnReputationChanged.Broadcast(A, B, NewValue);
}

void UUWFactionMatrixSubsystem::RecordActionAgainstFaction(FGameplayTag ActorFaction, FGameplayTag TargetFaction, int32 Delta)
{
    if (!ActorFaction.IsValid() || !TargetFaction.IsValid() || ActorFaction == TargetFaction || Delta == 0)
    {
        return;
    }

    // 1. Direct effect: actor faction's rep with target faction changes by Delta.
    ModifyReputation(ActorFaction, TargetFaction, Delta);

    // 2. Cascade: any other known faction X with a notable opinion of TargetFaction
    //    re-evaluates ActorFaction.
    //
    //    Sign rules (with Delta < 0, "you hurt the target"):
    //      X likes Target  (XtoTarget > 0) → X likes you LESS    (CascadeDelta < 0)
    //      X hates Target  (XtoTarget < 0) → X likes you MORE    (CascadeDelta > 0)
    //    Inverted for Delta > 0 ("you helped the target").
    //
    //    Snapshot the existing pairs first; ModifyReputation may insert new
    //    entries during iteration which would invalidate a live iterator.
    TSet<FGameplayTag> SeenFactions;
    SeenFactions.Reserve(Reputations.Num() * 2);
    for (const FUWFactionPair& Pair : Reputations)
    {
        SeenFactions.Add(Pair.FactionA);
        SeenFactions.Add(Pair.FactionB);
    }

    for (const FGameplayTag& X : SeenFactions)
    {
        if (!X.IsValid() || X == ActorFaction || X == TargetFaction)
        {
            continue;
        }
        const int32 XtoTarget = GetReputation(X, TargetFaction);
        if (FMath::Abs(XtoTarget) <= NoticeableRelationship)
        {
            continue;
        }

        // CascadeDelta has same sign as (-Delta * XtoTarget).
        // |CascadeDelta| = |Delta| * (|XtoTarget|/1000) * CascadeStrength.
        const float Scale = static_cast<float>(XtoTarget) / 1000.f;
        const float CascadeFloat = -static_cast<float>(Delta) * Scale * CascadeStrength;
        const int32 CascadeDelta = FMath::RoundToInt(CascadeFloat);
        if (CascadeDelta != 0)
        {
            ModifyReputation(ActorFaction, X, CascadeDelta);
        }
    }
}

// ============================================================================
// Messaging
// ============================================================================

void UUWFactionMatrixSubsystem::BroadcastReputationEvent(FGameplayTag A, FGameplayTag B, int32 Delta, int32 NewValue) const
{
    if (!GetWorld())
    {
        return;
    }
    UUWGameplayMessageSubsystem* MessageBus = UUWGameplayMessageSubsystem::Get(GetWorld());
    if (!MessageBus)
    {
        return;
    }

    // Pick the most descriptive UW.Event.* channel for the change.
    FGameplayTag Channel;
    if (NewValue <= HostileThreshold && Delta < 0)
    {
        Channel = UWTags::Event_CrimeCommitted.GetTag();
    }
    else if (Delta > 0)
    {
        Channel = UWTags::Event_KindActPerformed.GetTag();
    }
    else
    {
        Channel = UWTags::Event_RuleBroken.GetTag();
    }
    if (!Channel.IsValid())
    {
        return;
    }

    FUWGameplayMessage Message;
    Message.Channel = Channel;
    Message.IntValue = NewValue;
    Message.Value = static_cast<float>(Delta);
    Message.ContextTags.AddTag(A);
    Message.ContextTags.AddTag(B);
    MessageBus->BroadcastMessage(Channel, Message);
}
