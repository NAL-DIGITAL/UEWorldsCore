// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/EngineSubsystem.h"
#include "Backend/UWBackendContract.h"
#include "UWVisionBackendClient.generated.h"

DECLARE_DELEGATE_ThreeParams(FUWBackendCallback, const FUWLabelResponse& /*Response*/, bool /*bOk*/, const FString& /*Error*/);

UCLASS()
class UWAUTOLABEL_API UUWVisionBackendClient : public UEngineSubsystem
{
    GENERATED_BODY()

public:
    /** Build full URL: settings.BackendBaseUrl + path. */
    FString ResolveUrl(const FString& EndpointPath) const;

    /** Send a label request to an endpoint. Async; callback fires on game thread. */
    void CallEndpoint(const FString& EndpointPath, const FUWLabelRequest& Request, FUWBackendCallback Callback);

    /** Test-only: set a canned response body to return instead of hitting the network. */
    void SetMockTransportForTests(const FString& Body);
    void ClearMockTransportForTests();

private:
    bool bMockMode = false;
    FString MockBody;

    /** Reject if we're at MaxConcurrentRequests. */
    bool ReserveSlot();
    void ReleaseSlot();
    int32 InFlight = 0;
};
