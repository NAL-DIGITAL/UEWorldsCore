// Copyright NALWorlds Team. All Rights Reserved.

#include "Backend/UWVisionBackendClient.h"
#include "UWAutoLabelSettings.h"
#include "UWAutoLabel.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"

FString UUWVisionBackendClient::ResolveUrl(const FString& EndpointPath) const
{
    const UUWAutoLabelSettings* Settings = GetDefault<UUWAutoLabelSettings>();
    FString Base = Settings ? Settings->BackendBaseUrl : FString(TEXT("http://localhost:8150"));
    if (Base.EndsWith(TEXT("/")))
    {
        Base.RemoveAt(Base.Len() - 1);
    }
    return Base + EndpointPath;
}

bool UUWVisionBackendClient::ReserveSlot()
{
    const UUWAutoLabelSettings* Settings = GetDefault<UUWAutoLabelSettings>();
    const int32 Max = Settings ? Settings->MaxConcurrentRequests : 4;
    if (InFlight >= Max) return false;
    ++InFlight;
    return true;
}

void UUWVisionBackendClient::ReleaseSlot()
{
    if (InFlight > 0) --InFlight;
}

void UUWVisionBackendClient::SetMockTransportForTests(const FString& Body)
{
    bMockMode = true;
    MockBody = Body;
}

void UUWVisionBackendClient::ClearMockTransportForTests()
{
    bMockMode = false;
    MockBody.Reset();
    MockInspector.Unbind();
}

void UUWVisionBackendClient::SetMockRequestInspectorForTests(FUWBackendRequestInspector Inspector)
{
    MockInspector = Inspector;
}

void UUWVisionBackendClient::CallEndpoint(const FString& EndpointPath,
    const FUWLabelRequest& Request, FUWBackendCallback Callback)
{
    if (bMockMode)
    {
        MockInspector.ExecuteIfBound(Request);
        FUWLabelResponse Resp;
        FString Error;
        const bool bOk = FUWBackendContract::ParseResponse(MockBody, Resp, Error);
        if (bOk)
        {
            int32 Violations = 0;
            FUWBackendContract::EnforceSchema(Resp, Request.AllowedTags, Violations);
        }
        Callback.ExecuteIfBound(Resp, bOk, Error);
        return;
    }

    if (!ReserveSlot())
    {
        FUWLabelResponse Empty;
        Callback.ExecuteIfBound(Empty, false, TEXT("Backend client at max concurrency"));
        return;
    }

    const FString Url = ResolveUrl(EndpointPath);
    const FString Body = FUWBackendContract::SerializeRequest(Request);

    const UUWAutoLabelSettings* Settings = GetDefault<UUWAutoLabelSettings>();
    TSharedRef<IHttpRequest> HttpReq = FHttpModule::Get().CreateRequest();
    HttpReq->SetURL(Url);
    HttpReq->SetVerb(TEXT("POST"));
    HttpReq->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
    if (Settings && !Settings->ApiKey.IsEmpty())
    {
        HttpReq->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *Settings->ApiKey));
    }
    if (Settings)
    {
        HttpReq->SetTimeout(Settings->RequestTimeoutSeconds);
    }
    HttpReq->SetContentAsString(Body);

    TWeakObjectPtr<UUWVisionBackendClient> WeakThis(this);
    HttpReq->OnProcessRequestComplete().BindLambda(
        [WeakThis, Callback, Allowed = Request.AllowedTags](FHttpRequestPtr, FHttpResponsePtr Resp, bool bConnected)
        {
            // An engine subsystem normally outlives its requests, but a reply that
            // arrives during shutdown must not resurrect a dead concurrency counter.
            if (UUWVisionBackendClient* Self = WeakThis.Get())
            {
                Self->ReleaseSlot();
            }
            FUWLabelResponse Out;
            if (!bConnected || !Resp.IsValid())
            {
                Callback.ExecuteIfBound(Out, false, TEXT("HTTP transport error"));
                return;
            }
            FString Error;
            const bool bOk = FUWBackendContract::ParseResponse(Resp->GetContentAsString(), Out, Error);
            if (bOk)
            {
                int32 Violations = 0;
                FUWBackendContract::EnforceSchema(Out, Allowed, Violations);
                if (Violations > 0)
                {
                    UE_LOG(LogUWAutoLabel, Warning, TEXT("Backend returned %d out-of-schema tags"), Violations);
                }
            }
            Callback.ExecuteIfBound(Out, bOk, Error);
        });
    HttpReq->ProcessRequest();
}
