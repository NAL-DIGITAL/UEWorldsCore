// Copyright NALWorlds Team. All Rights Reserved.
#include "Components/UWAffordanceSocketsComponent.h"

void UUWAffordanceSocketsComponent::AddSocket(const FUWAffordanceSocket& S)
{
    for (FUWAffordanceSocket& E : Sockets)
    {
        if (E.Name == S.Name) { E = S; return; }
    }
    Sockets.Add(S);
}

bool UUWAffordanceSocketsComponent::RemoveSocket(FName N)
{
    return Sockets.RemoveAll([N](const FUWAffordanceSocket& E) { return E.Name == N; }) > 0;
}

const FUWAffordanceSocket* UUWAffordanceSocketsComponent::FindSocket(FName N) const
{
    return Sockets.FindByPredicate([N](const FUWAffordanceSocket& E) { return E.Name == N; });
}
