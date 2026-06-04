// Copyright NALWorlds Team. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Probes/UWAffordanceSocket.h"
#include "UWAffordanceSocketsComponent.generated.h"

UCLASS(ClassGroup=(AutoLabel), meta=(BlueprintSpawnableComponent))
class UWAUTOLABEL_API UUWAffordanceSocketsComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    /** Add a socket. If one with the same Name exists, overwrite it. */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    void AddSocket(const FUWAffordanceSocket& Socket);

    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    int32 GetSocketCount() const { return Sockets.Num(); }

    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    bool RemoveSocket(FName SocketName);

    /** Returns nullptr if not found. Native helper; not exposed to BP for return-by-ptr safety. */
    const FUWAffordanceSocket* FindSocket(FName SocketName) const;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AutoLabel")
    TArray<FUWAffordanceSocket> Sockets;
};
