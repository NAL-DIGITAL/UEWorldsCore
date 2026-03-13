// Copyright NALWorlds Team. All Rights Reserved.

#include "Metaverse/UWLevelService.h"
#include "VaRestSubsystem.h"
#include "VaRestRequestJSON.h"
#include "VaRestJsonObject.h"
#include "VaRestJsonValue.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "UEWorldsGameplay.h"

struct FUWActiveDownload
{
	FString WorldID;
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> HttpRequest;
	FUWLevelDownloadProgressDelegate OnProgress;
	FUWLevelDownloadCompleteDelegate OnComplete;
	FUWLevelDownloadProgress Progress;
	FString TempFilePath;

	FUWActiveDownload()
	{
	}
};

void UUWLevelService::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Set up cache directory
	CacheDirectory = FPaths::ProjectSavedDir() / TEXT("LevelCache");
	IFileManager::Get().MakeDirectory(*CacheDirectory, true);

	LoadCacheManifest();

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelService initialized. Cache: %s"), *CacheDirectory);
}

void UUWLevelService::Deinitialize()
{
	// Cancel all active downloads
	for (auto& Pair : ActiveDownloads)
	{
		if (Pair.Value && Pair.Value->HttpRequest.IsValid())
		{
			Pair.Value->HttpRequest->CancelRequest();
		}
	}
	ActiveDownloads.Empty();

	SaveCacheManifest();

	Super::Deinitialize();
}

void UUWLevelService::SetAPIBaseURL(const FString& URL)
{
	APIBaseURL = URL;
	if (APIBaseURL.EndsWith(TEXT("/")))
	{
		APIBaseURL.RemoveFromEnd(TEXT("/"));
	}
}

void UUWLevelService::SetAuthToken(const FString& Token)
{
	AuthToken = Token;
}

UVaRestRequestJSON* UUWLevelService::CreateRequest() const
{
	UVaRestSubsystem* VaRest = GEngine->GetEngineSubsystem<UVaRestSubsystem>();
	if (!VaRest)
	{
		return nullptr;
	}

	UVaRestRequestJSON* Request = VaRest->ConstructVaRestRequestExt(EVaRestRequestVerb::GET, EVaRestRequestContentType::json);
	if (Request && !AuthToken.IsEmpty())
	{
		Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *AuthToken));
	}
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));

	return Request;
}

void UUWLevelService::SearchLevels(const FUWLevelSearchParams& Params, const FUWLevelSearchDelegate& Callback)
{
	UVaRestRequestJSON* Request = CreateRequest();
	if (!Request)
	{
		FUWLevelSearchResult EmptyResult;
		Callback.ExecuteIfBound(false, EmptyResult);
		return;
	}

	// Build query string
	FString URL = FString::Printf(TEXT("%s/levels?page=%d&limit=%d"), *APIBaseURL, Params.Page, Params.PageSize);

	if (!Params.Query.IsEmpty())
	{
		URL += FString::Printf(TEXT("&q=%s"), *FGenericPlatformHttp::UrlEncode(Params.Query));
	}

	if (!Params.CreatorID.IsEmpty())
	{
		URL += FString::Printf(TEXT("&creator=%s"), *Params.CreatorID);
	}

	if (Params.bFeaturedOnly)
	{
		URL += TEXT("&featured=true");
	}

	if (Params.Tags.Num() > 0)
	{
		URL += FString::Printf(TEXT("&tags=%s"), *FString::Join(Params.Tags, TEXT(",")));
	}

	// Sort
	FString SortField;
	switch (Params.SortBy)
	{
	case EUWLevelSearchSort::Recent: SortField = TEXT("created_at"); break;
	case EUWLevelSearchSort::Popular: SortField = TEXT("downloads"); break;
	case EUWLevelSearchSort::Rating: SortField = TEXT("rating"); break;
	case EUWLevelSearchSort::PlayerCount: SortField = TEXT("player_count"); break;
	case EUWLevelSearchSort::Name: SortField = TEXT("name"); break;
	}
	URL += FString::Printf(TEXT("&sort=%s&order=%s"), *SortField, Params.bDescending ? TEXT("desc") : TEXT("asc"));

	// Bind callback
	FUWLevelSearchDelegate CallbackCopy = Callback;
	Request->OnStaticRequestComplete.AddLambda([this, CallbackCopy](UVaRestRequestJSON* Req)
	{
		OnSearchResponse(Req, CallbackCopy);
	});

	Request->OnStaticRequestFail.AddLambda([CallbackCopy](UVaRestRequestJSON* Req)
	{
		FUWLevelSearchResult EmptyResult;
		CallbackCopy.ExecuteIfBound(false, EmptyResult);
	});

	Request->ProcessURL(URL);

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("UWLevelService: Searching levels: %s"), *URL);
}

void UUWLevelService::GetFeaturedLevels(int32 Count, const FUWLevelSearchDelegate& Callback)
{
	FUWLevelSearchParams Params;
	Params.bFeaturedOnly = true;
	Params.PageSize = FMath::Clamp(Count, 1, 100);
	Params.SortBy = EUWLevelSearchSort::Popular;
	SearchLevels(Params, Callback);
}

void UUWLevelService::GetLevelInfo(const FString& WorldID, const FUWLevelInfoDelegate& Callback)
{
	UVaRestRequestJSON* Request = CreateRequest();
	if (!Request)
	{
		FUWWorldInfo EmptyInfo;
		Callback.ExecuteIfBound(false, EmptyInfo);
		return;
	}

	FString URL = FString::Printf(TEXT("%s/levels/%s"), *APIBaseURL, *WorldID);

	FUWLevelInfoDelegate CallbackCopy = Callback;
	Request->OnStaticRequestComplete.AddLambda([this, CallbackCopy](UVaRestRequestJSON* Req)
	{
		OnLevelInfoResponse(Req, CallbackCopy);
	});

	Request->OnStaticRequestFail.AddLambda([CallbackCopy](UVaRestRequestJSON* Req)
	{
		FUWWorldInfo EmptyInfo;
		CallbackCopy.ExecuteIfBound(false, EmptyInfo);
	});

	Request->ProcessURL(URL);
}

void UUWLevelService::GetLevelsByCreator(const FString& CreatorID, int32 Page, const FUWLevelSearchDelegate& Callback)
{
	FUWLevelSearchParams Params;
	Params.CreatorID = CreatorID;
	Params.Page = Page;
	Params.SortBy = EUWLevelSearchSort::Recent;
	SearchLevels(Params, Callback);
}

void UUWLevelService::UploadLevel(const FUWLevelUploadParams& Params, const FUWLevelUploadDelegate& Callback)
{
	UVaRestRequestJSON* Request = CreateRequest();
	if (!Request)
	{
		Callback.ExecuteIfBound(false, TEXT(""));
		return;
	}

	Request->SetVerb(Params.bIsUpdate ? EVaRestRequestVerb::PUT : EVaRestRequestVerb::POST);

	// Build request body
	UVaRestSubsystem* VaRest = GEngine->GetEngineSubsystem<UVaRestSubsystem>();
	UVaRestJsonObject* Body = VaRest->ConstructVaRestJsonObject();

	Body->SetStringField(TEXT("name"), Params.WorldInfo.WorldName.ToString());
	Body->SetStringField(TEXT("description"), Params.WorldInfo.Description.ToString());
	Body->SetStringField(TEXT("version"), Params.WorldInfo.Version);
	Body->SetNumberField(TEXT("max_players"), Params.WorldInfo.MaxPlayers);
	Body->SetNumberField(TEXT("required_level"), Params.WorldInfo.RequiredLevel);
	Body->SetBoolField(TEXT("featured"), Params.WorldInfo.bFeatured);

	// Tags as array - use VaRest JSON values
	TArray<UVaRestJsonValue*> TagsArray;
	for (const FString& Tag : Params.WorldInfo.Tags)
	{
		UVaRestJsonValue* TagValue = NewObject<UVaRestJsonValue>();
		TagValue->SetStringValue(Tag);
		TagsArray.Add(TagValue);
	}
	Body->SetArrayField(TEXT("tags"), TagsArray);

	Request->SetRequestObject(Body);

	FString URL;
	if (Params.bIsUpdate)
	{
		URL = FString::Printf(TEXT("%s/levels/%s"), *APIBaseURL, *Params.WorldInfo.WorldID);
	}
	else
	{
		URL = FString::Printf(TEXT("%s/levels"), *APIBaseURL);
	}

	FUWLevelUploadDelegate CallbackCopy = Callback;
	Request->OnStaticRequestComplete.AddLambda([this, CallbackCopy](UVaRestRequestJSON* Req)
	{
		OnUploadResponse(Req, CallbackCopy);
	});

	Request->OnStaticRequestFail.AddLambda([CallbackCopy](UVaRestRequestJSON* Req)
	{
		CallbackCopy.ExecuteIfBound(false, TEXT(""));
	});

	Request->ProcessURL(URL);

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelService: Uploading level %s"), *Params.WorldInfo.WorldName.ToString());
}

void UUWLevelService::DeleteLevel(const FString& WorldID, const FUWLevelUploadDelegate& Callback)
{
	UVaRestRequestJSON* Request = CreateRequest();
	if (!Request)
	{
		Callback.ExecuteIfBound(false, TEXT(""));
		return;
	}

	Request->SetVerb(EVaRestRequestVerb::DEL);

	FString URL = FString::Printf(TEXT("%s/levels/%s"), *APIBaseURL, *WorldID);

	FUWLevelUploadDelegate CallbackCopy = Callback;
	Request->OnStaticRequestComplete.AddLambda([CallbackCopy, WorldID](UVaRestRequestJSON* Req)
	{
		const bool bSuccess = Req->GetResponseCode() >= 200 && Req->GetResponseCode() < 300;
		CallbackCopy.ExecuteIfBound(bSuccess, WorldID);
	});

	Request->OnStaticRequestFail.AddLambda([CallbackCopy](UVaRestRequestJSON* Req)
	{
		CallbackCopy.ExecuteIfBound(false, TEXT(""));
	});

	Request->ProcessURL(URL);
}

void UUWLevelService::UpdateLevelInfo(const FString& WorldID, const FUWWorldInfo& NewInfo, const FUWLevelInfoDelegate& Callback)
{
	UVaRestRequestJSON* Request = CreateRequest();
	if (!Request)
	{
		FUWWorldInfo EmptyInfo;
		Callback.ExecuteIfBound(false, EmptyInfo);
		return;
	}

	Request->SetVerb(EVaRestRequestVerb::PUT);

	// Build request body
	UVaRestSubsystem* VaRest = GEngine->GetEngineSubsystem<UVaRestSubsystem>();
	UVaRestJsonObject* Body = VaRest->ConstructVaRestJsonObject();

	Body->SetStringField(TEXT("name"), NewInfo.WorldName.ToString());
	Body->SetStringField(TEXT("description"), NewInfo.Description.ToString());
	Body->SetStringField(TEXT("version"), NewInfo.Version);
	Body->SetNumberField(TEXT("max_players"), NewInfo.MaxPlayers);
	Body->SetNumberField(TEXT("required_level"), NewInfo.RequiredLevel);
	Body->SetBoolField(TEXT("featured"), NewInfo.bFeatured);

	// Tags as array
	TArray<UVaRestJsonValue*> TagsArray;
	for (const FString& Tag : NewInfo.Tags)
	{
		UVaRestJsonValue* TagValue = NewObject<UVaRestJsonValue>();
		TagValue->SetStringValue(Tag);
		TagsArray.Add(TagValue);
	}
	Body->SetArrayField(TEXT("tags"), TagsArray);

	Request->SetRequestObject(Body);

	FString URL = FString::Printf(TEXT("%s/levels/%s"), *APIBaseURL, *WorldID);

	FUWLevelInfoDelegate CallbackCopy = Callback;
	Request->OnStaticRequestComplete.AddLambda([this, CallbackCopy](UVaRestRequestJSON* Req)
	{
		OnLevelInfoResponse(Req, CallbackCopy);
	});

	Request->OnStaticRequestFail.AddLambda([CallbackCopy](UVaRestRequestJSON* Req)
	{
		FUWWorldInfo EmptyInfo;
		CallbackCopy.ExecuteIfBound(false, EmptyInfo);
	});

	Request->ProcessURL(URL);

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelService: Updating level info for %s"), *WorldID);
}

void UUWLevelService::DownloadLevel(const FString& WorldID, const FUWLevelDownloadProgressDelegate& OnProgress,
	const FUWLevelDownloadCompleteDelegate& OnComplete)
{
	// Check if already downloading
	if (ActiveDownloads.Contains(WorldID))
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWLevelService: Already downloading %s"), *WorldID);
		return;
	}

	// Check cache first
	if (IsLevelCached(WorldID))
	{
		FUWLevelDownloadProgress Progress;
		Progress.WorldID = WorldID;
		Progress.Progress = 1.0f;
		Progress.bIsComplete = true;
		OnProgress.ExecuteIfBound(Progress);
		OnComplete.ExecuteIfBound(true, GetCachedLevelPath(WorldID));
		return;
	}

	// Create download entry
	TSharedPtr<FUWActiveDownload> Download = MakeShared<FUWActiveDownload>();
	Download->WorldID = WorldID;
	Download->OnProgress = OnProgress;
	Download->OnComplete = OnComplete;
	Download->Progress.WorldID = WorldID;
	Download->TempFilePath = GetCachePath(WorldID) + TEXT(".tmp");

	ActiveDownloads.Add(WorldID, Download);

	// Fetch level info first using VaRest (which supports lambda callbacks)
	UVaRestRequestJSON* Request = CreateRequest();
	if (!Request)
	{
		OnDownloadComplete(WorldID, false, TEXT(""), TEXT("Failed to create request"));
		return;
	}

	FString URL = FString::Printf(TEXT("%s/levels/%s"), *APIBaseURL, *WorldID);

	Request->OnStaticRequestComplete.AddLambda([this, WorldID](UVaRestRequestJSON* Req)
	{
		// Parse info to validate level exists
		if (Req->GetResponseCode() < 200 || Req->GetResponseCode() >= 300)
		{
			OnDownloadComplete(WorldID, false, TEXT(""), TEXT("Failed to get level info"));
			return;
		}

		// Start the actual file download
		StartDownloadAfterInfoFetch(true, ParseWorldInfo(Req->GetResponseObject()), WorldID);
	});

	Request->OnStaticRequestFail.AddLambda([this, WorldID](UVaRestRequestJSON* Req)
	{
		OnDownloadComplete(WorldID, false, TEXT(""), TEXT("Failed to get level info"));
	});

	Request->ProcessURL(URL);

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelService: Starting download of %s"), *WorldID);
}

void UUWLevelService::StartDownloadAfterInfoFetch(bool bSuccess, const FUWWorldInfo& Info, const FString& WorldID)
{
	TSharedPtr<FUWActiveDownload>* DownloadPtr = ActiveDownloads.Find(WorldID);
	if (!DownloadPtr || !DownloadPtr->IsValid())
	{
		return;
	}

	if (!bSuccess)
	{
		OnDownloadComplete(WorldID, false, TEXT(""), TEXT("Failed to get level info"));
		return;
	}

	// Start actual download
	FString DownloadURL = FString::Printf(TEXT("%s/levels/%s/download"), *APIBaseURL, *WorldID);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
	HttpRequest->SetVerb(TEXT("GET"));
	HttpRequest->SetURL(DownloadURL);
	if (!AuthToken.IsEmpty())
	{
		HttpRequest->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *AuthToken));
	}

	(*DownloadPtr)->HttpRequest = HttpRequest;

	HttpRequest->OnRequestProgress().BindLambda([this, WorldID](FHttpRequestPtr Request, int32 BytesSent, int32 BytesReceived)
	{
		int64 TotalSize = 0;
		if (Request->GetResponse().IsValid())
		{
			TotalSize = Request->GetResponse()->GetContentLength();
		}
		HandleDownloadProgress(WorldID, BytesReceived, TotalSize);
	});

	HttpRequest->OnProcessRequestComplete().BindLambda([this, WorldID](FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
	{
		TSharedPtr<FUWActiveDownload>* DownloadPtr = ActiveDownloads.Find(WorldID);
		if (!DownloadPtr || !DownloadPtr->IsValid())
		{
			return;
		}

		if (bWasSuccessful && Response.IsValid() && Response->GetResponseCode() == 200)
		{
			// Save to file
			FString FinalPath = GetCachePath(WorldID);
			if (FFileHelper::SaveArrayToFile(Response->GetContent(), *FinalPath))
			{
				CachedLevelPaths.Add(WorldID, FinalPath);
				SaveCacheManifest();
				OnDownloadComplete(WorldID, true, FinalPath, TEXT(""));
			}
			else
			{
				OnDownloadComplete(WorldID, false, TEXT(""), TEXT("Failed to save file"));
			}
		}
		else
		{
			FString Error = Response.IsValid() ?
				FString::Printf(TEXT("HTTP %d"), Response->GetResponseCode()) :
				TEXT("Request failed");
			OnDownloadComplete(WorldID, false, TEXT(""), Error);
		}
	});

	HttpRequest->ProcessRequest();
}

void UUWLevelService::CancelDownload(const FString& WorldID)
{
	TSharedPtr<FUWActiveDownload>* Download = ActiveDownloads.Find(WorldID);
	if (Download && Download->IsValid())
	{
		if ((*Download)->HttpRequest.IsValid())
		{
			(*Download)->HttpRequest->CancelRequest();
		}

		// Clean up temp file
		IFileManager::Get().Delete(*(*Download)->TempFilePath);

		ActiveDownloads.Remove(WorldID);

		UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelService: Cancelled download of %s"), *WorldID);
	}
}

bool UUWLevelService::IsLevelCached(const FString& WorldID) const
{
	const FString* Path = CachedLevelPaths.Find(WorldID);
	return Path && IFileManager::Get().FileExists(**Path);
}

FString UUWLevelService::GetCachedLevelPath(const FString& WorldID) const
{
	const FString* Path = CachedLevelPaths.Find(WorldID);
	return Path ? *Path : FString();
}

void UUWLevelService::ClearCachedLevel(const FString& WorldID)
{
	const FString* Path = CachedLevelPaths.Find(WorldID);
	if (Path)
	{
		IFileManager::Get().Delete(**Path);
		CachedLevelPaths.Remove(WorldID);
		SaveCacheManifest();

		UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelService: Cleared cache for %s"), *WorldID);
	}
}

FUWLevelDownloadProgress UUWLevelService::GetDownloadProgress(const FString& WorldID) const
{
	const TSharedPtr<FUWActiveDownload>* Download = ActiveDownloads.Find(WorldID);
	if (Download && Download->IsValid())
	{
		return (*Download)->Progress;
	}

	FUWLevelDownloadProgress Progress;
	Progress.WorldID = WorldID;
	if (IsLevelCached(WorldID))
	{
		Progress.bIsComplete = true;
		Progress.Progress = 1.0f;
	}
	return Progress;
}

FUWWorldInfo UUWLevelService::ParseWorldInfo(UVaRestJsonObject* JsonObj) const
{
	FUWWorldInfo Info;
	if (!JsonObj)
	{
		return Info;
	}

	Info.WorldID = JsonObj->GetStringField(TEXT("id"));
	Info.WorldName = FText::FromString(JsonObj->GetStringField(TEXT("name")));
	Info.Description = FText::FromString(JsonObj->GetStringField(TEXT("description")));
	Info.OwnerID = JsonObj->GetStringField(TEXT("creator_id"));
	Info.PlayerCount = static_cast<int32>(JsonObj->GetNumberField(TEXT("player_count")));
	Info.MaxPlayers = static_cast<int32>(JsonObj->GetNumberField(TEXT("max_players")));
	Info.Version = JsonObj->GetStringField(TEXT("version"));
	Info.PreviewImageURL = JsonObj->GetStringField(TEXT("thumbnail_url"));
	Info.bFeatured = JsonObj->GetBoolField(TEXT("featured"));
	Info.RequiredLevel = static_cast<int32>(JsonObj->GetNumberField(TEXT("required_level")));

	// Status
	FString StatusStr = JsonObj->GetStringField(TEXT("status"));
	if (StatusStr == TEXT("online")) Info.Status = EUWWorldStatus::Online;
	else if (StatusStr == TEXT("offline")) Info.Status = EUWWorldStatus::Offline;
	else if (StatusStr == TEXT("maintenance")) Info.Status = EUWWorldStatus::Maintenance;
	else if (StatusStr == TEXT("full")) Info.Status = EUWWorldStatus::Full;
	else if (StatusStr == TEXT("private")) Info.Status = EUWWorldStatus::Private;
	else Info.Status = EUWWorldStatus::Unknown;

	// Tags
	TArray<UVaRestJsonValue*> TagsArray = JsonObj->GetArrayField(TEXT("tags"));
	for (UVaRestJsonValue* TagValue : TagsArray)
	{
		if (TagValue)
		{
			Info.Tags.Add(TagValue->AsString());
		}
	}

	return Info;
}

FUWLevelSearchResult UUWLevelService::ParseSearchResult(UVaRestJsonObject* JsonObj) const
{
	FUWLevelSearchResult Result;
	if (!JsonObj)
	{
		return Result;
	}

	Result.TotalCount = static_cast<int32>(JsonObj->GetNumberField(TEXT("total")));
	Result.Page = static_cast<int32>(JsonObj->GetNumberField(TEXT("page")));
	Result.TotalPages = static_cast<int32>(JsonObj->GetNumberField(TEXT("total_pages")));

	TArray<UVaRestJsonValue*> DataArray = JsonObj->GetArrayField(TEXT("data"));
	for (UVaRestJsonValue* Item : DataArray)
	{
		if (Item)
		{
			Result.Worlds.Add(ParseWorldInfo(Item->AsObject()));
		}
	}

	return Result;
}

FString UUWLevelService::GetCachePath(const FString& WorldID) const
{
	return CacheDirectory / FString::Printf(TEXT("%s.pak"), *WorldID);
}

void UUWLevelService::LoadCacheManifest()
{
	FString ManifestPath = CacheDirectory / TEXT("manifest.json");
	FString JsonContent;
	if (FFileHelper::LoadFileToString(JsonContent, *ManifestPath))
	{
		TSharedPtr<FJsonObject> JsonObj;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonContent);
		if (FJsonSerializer::Deserialize(Reader, JsonObj) && JsonObj.IsValid())
		{
			TSharedPtr<FJsonObject> Levels = JsonObj->GetObjectField(TEXT("levels"));
			if (Levels.IsValid())
			{
				for (auto& Pair : Levels->Values)
				{
					FString Path;
					if (Pair.Value->TryGetString(Path))
					{
						CachedLevelPaths.Add(Pair.Key, Path);
					}
				}
			}
		}
	}

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelService: Loaded %d cached levels from manifest"), CachedLevelPaths.Num());
}

void UUWLevelService::SaveCacheManifest()
{
	TSharedPtr<FJsonObject> RootObj = MakeShareable(new FJsonObject());
	TSharedPtr<FJsonObject> LevelsObj = MakeShareable(new FJsonObject());

	for (const auto& Pair : CachedLevelPaths)
	{
		LevelsObj->SetStringField(Pair.Key, Pair.Value);
	}

	RootObj->SetObjectField(TEXT("levels"), LevelsObj);

	FString JsonContent;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonContent);
	FJsonSerializer::Serialize(RootObj.ToSharedRef(), Writer);

	FString ManifestPath = CacheDirectory / TEXT("manifest.json");
	FFileHelper::SaveStringToFile(JsonContent, *ManifestPath);
}

void UUWLevelService::OnSearchResponse(UVaRestRequestJSON* Request, FUWLevelSearchDelegate Callback)
{
	if (Request->GetResponseCode() >= 200 && Request->GetResponseCode() < 300)
	{
		FUWLevelSearchResult Result = ParseSearchResult(Request->GetResponseObject());
		Callback.ExecuteIfBound(true, Result);
		OnSearchComplete.Broadcast(true, Result);
	}
	else
	{
		FUWLevelSearchResult EmptyResult;
		Callback.ExecuteIfBound(false, EmptyResult);
		OnSearchComplete.Broadcast(false, EmptyResult);
	}
}

void UUWLevelService::OnLevelInfoResponse(UVaRestRequestJSON* Request, FUWLevelInfoDelegate Callback)
{
	if (Request->GetResponseCode() >= 200 && Request->GetResponseCode() < 300)
	{
		FUWWorldInfo Info = ParseWorldInfo(Request->GetResponseObject());
		Callback.ExecuteIfBound(true, Info);
	}
	else
	{
		FUWWorldInfo EmptyInfo;
		Callback.ExecuteIfBound(false, EmptyInfo);
	}
}

void UUWLevelService::OnUploadResponse(UVaRestRequestJSON* Request, FUWLevelUploadDelegate Callback)
{
	if (Request->GetResponseCode() >= 200 && Request->GetResponseCode() < 300)
	{
		FString WorldID = Request->GetResponseObject()->GetStringField(TEXT("id"));
		Callback.ExecuteIfBound(true, WorldID);
	}
	else
	{
		Callback.ExecuteIfBound(false, TEXT(""));
	}
}

void UUWLevelService::HandleDownloadProgress(const FString& WorldID, int64 BytesReceived, int64 TotalBytes)
{
	TSharedPtr<FUWActiveDownload>* Download = ActiveDownloads.Find(WorldID);
	if (Download && Download->IsValid())
	{
		(*Download)->Progress.BytesDownloaded = BytesReceived;
		(*Download)->Progress.TotalBytes = TotalBytes;
		(*Download)->Progress.Progress = TotalBytes > 0 ? static_cast<float>(BytesReceived) / TotalBytes : 0.0f;

		(*Download)->OnProgress.ExecuteIfBound((*Download)->Progress);
		OnDownloadProgress.Broadcast((*Download)->Progress);
	}
}

void UUWLevelService::OnDownloadComplete(const FString& WorldID, bool bSuccess, const FString& LocalPath, const FString& Error)
{
	TSharedPtr<FUWActiveDownload>* Download = ActiveDownloads.Find(WorldID);
	if (Download && Download->IsValid())
	{
		(*Download)->Progress.bIsComplete = true;
		(*Download)->Progress.bHasError = !bSuccess;
		(*Download)->Progress.ErrorMessage = Error;

		if (bSuccess)
		{
			(*Download)->Progress.Progress = 1.0f;
		}

		(*Download)->OnComplete.ExecuteIfBound(bSuccess, LocalPath);

		ActiveDownloads.Remove(WorldID);

		UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelService: Download %s %s"), *WorldID, bSuccess ? TEXT("completed") : TEXT("failed"));
	}
}
