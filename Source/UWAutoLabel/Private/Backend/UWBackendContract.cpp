// Copyright NALWorlds Team. All Rights Reserved.

#include "Backend/UWBackendContract.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

FString FUWBackendContract::SerializeRequest(const FUWLabelRequest& Req)
{
    TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    Root->SetStringField(TEXT("image_b64"), Req.ImageBase64);

    TArray<TSharedPtr<FJsonValue>> ViewArr;
    for (const FString& V : Req.Views) { ViewArr.Add(MakeShared<FJsonValueString>(V)); }
    Root->SetArrayField(TEXT("views"), ViewArr);

    Root->SetStringField(TEXT("asset_hash"), Req.AssetHash);

    TSharedRef<FJsonObject> Allowed = MakeShared<FJsonObject>();
    for (const TPair<FName, FGameplayTagContainer>& Pair : Req.AllowedTags)
    {
        TArray<TSharedPtr<FJsonValue>> TagArr;
        for (const FGameplayTag& Tag : Pair.Value)
        {
            TagArr.Add(MakeShared<FJsonValueString>(Tag.ToString()));
        }
        Allowed->SetArrayField(Pair.Key.ToString(), TagArr);
    }
    Root->SetObjectField(TEXT("allowed_tags"), Allowed);

    TSharedRef<FJsonObject> Cfg = MakeShared<FJsonObject>();
    Cfg->SetNumberField(TEXT("min_confidence"), Req.MinConfidence);
    Cfg->SetNumberField(TEXT("max_tags_per_axis"), Req.MaxTagsPerAxis);
    Cfg->SetNumberField(TEXT("timeout_ms"), Req.TimeoutMs);
    Root->SetObjectField(TEXT("stage_config"), Cfg);

    FString Out;
    TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
        TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
    FJsonSerializer::Serialize(Root, Writer);
    return Out;
}

bool FUWBackendContract::ParseResponse(const FString& Body, FUWLabelResponse& OutResp, FString& OutError)
{
    TSharedPtr<FJsonObject> Root;
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Body);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        OutError = TEXT("Invalid JSON");
        return false;
    }
    const TSharedPtr<FJsonObject>* AxesObj = nullptr;
    if (!Root->TryGetObjectField(TEXT("axes"), AxesObj) || !AxesObj || !(*AxesObj).IsValid())
    {
        OutError = TEXT("Missing axes");
        return false;
    }
    for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*AxesObj)->Values)
    {
        const TSharedPtr<FJsonObject>* AxisObj = nullptr;
        if (!Pair.Value->TryGetObject(AxisObj)) continue;
        FUWLabelAxisResult Axis;
        const TArray<TSharedPtr<FJsonValue>>* TagArr = nullptr;
        if ((*AxisObj)->TryGetArrayField(TEXT("tags"), TagArr) && TagArr)
        {
            for (const TSharedPtr<FJsonValue>& Val : *TagArr)
            {
                Axis.TagNames.Add(Val->AsString());
            }
        }
        (*AxisObj)->TryGetNumberField(TEXT("confidence"), Axis.Confidence);
        (*AxisObj)->TryGetStringField(TEXT("source"), Axis.Source);
        OutResp.Axes.Add(FName(*Pair.Key), Axis);
    }
    const TSharedPtr<FJsonObject>* ProvObj = nullptr;
    if (Root->TryGetObjectField(TEXT("provenance"), ProvObj) && ProvObj && (*ProvObj).IsValid())
    {
        (*ProvObj)->TryGetStringField(TEXT("model"), OutResp.ModelVersion);
        (*ProvObj)->TryGetNumberField(TEXT("latency_ms"), OutResp.LatencyMs);
    }
    return true;
}

void FUWBackendContract::EnforceSchema(FUWLabelResponse& Resp,
    const TMap<FName, FGameplayTagContainer>& AllowedTags, int32& OutViolations)
{
    OutViolations = 0;
    for (TPair<FName, FUWLabelAxisResult>& AxisPair : Resp.Axes)
    {
        const FGameplayTagContainer* Allowed = AllowedTags.Find(AxisPair.Key);
        if (!Allowed)
        {
            OutViolations += AxisPair.Value.TagNames.Num();
            AxisPair.Value.TagNames.Empty();
            continue;
        }
        TArray<FString> Filtered;
        for (const FString& TagStr : AxisPair.Value.TagNames)
        {
            const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagStr), false);
            if (Tag.IsValid() && Allowed->HasTagExact(Tag))
            {
                Filtered.Add(TagStr);
            }
            else
            {
                ++OutViolations;
            }
        }
        AxisPair.Value.TagNames = MoveTemp(Filtered);
    }
}
