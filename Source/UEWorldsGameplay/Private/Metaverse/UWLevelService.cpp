// Copyright NALWorlds Team. All Rights Reserved.

#include "Metaverse/UWLevelService.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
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

TSharedRef<IHttpRequest, ESPMode::ThreadSafe> UUWLevelService::CreateRequest(const FString& Verb, const FString& URL) const
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetVerb(Verb);
	Request->SetURL(URL);
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	if (!AuthToken.IsEmpty())
	{
		Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *AuthToken));
	}
	return Request;
}

void UUWLevelService::SearchLevels(const FUWLevelSearchParams& Params, const FUWLevelSearchDelegate& Callback)
{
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

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = CreateRequest(TEXT("GET"), URL);

	FUWLevelSearchDelegate CallbackCopy = Callback;
	Request->OnProcessRequestComplete().BindLambda([this, CallbackCopy](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bSuccess)
	{
		if (bSuccess && Response.IsValid() && Response->GetResponseCode() >= 200 && Response->GetResponseCode() < 300)
		{
			TSharedPtr<FJsonObject> JsonObj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, JsonObj) && JsonObj.IsValid())
			{
				FUWLevelSearchResult Result = ParseSearchResult(JsonObj);
				CallbackCopy.ExecuteIfBound(true, Result);
				OnSearchComplete.Broadcast(true, Result);
				return;
			}
		}
		FUWLevelSearchResult EmptyResult;
		CallbackCopy.ExecuteIfBound(false, EmptyResult);
		OnSearchComplete.Broadcast(false, EmptyResult);
	});

	Request->ProcessRequest();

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
	FString URL = FString::Printf(TEXT("%s/levels/%s"), *APIBaseURL, *WorldID);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = CreateRequest(TEXT("GET"), URL);

	FUWLevelInfoDelegate CallbackCopy = Callback;
	Request->OnProcessRequestComplete().BindLambda([this, CallbackCopy](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bSuccess)
	{
		if (bSuccess && Response.IsValid() && Response->GetResponseCode() >= 200 && Response->GetResponseCode() < 300)
		{
			TSharedPtr<FJsonObject> JsonObj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, JsonObj) && JsonObj.IsValid())
			{
				FUWWorldInfo Info = ParseWorldInfo(JsonObj);
				CallbackCopy.ExecuteIfBound(true, Info);
				return;
			}
		}
		FUWWorldInfo EmptyInfo;
		CallbackCopy.ExecuteIfBound(false, EmptyInfo);
	});

	Request->ProcessRequest();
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
	FString URL;
	FString Verb;
	if (Params.bIsUpdate)
	{
		URL = FString::Printf(TEXT("%s/levels/%s"), *APIBaseURL, *Params.WorldInfo.WorldID);
		Verb = TEXT("PUT");
	}
	else
	{
		URL = FString::Printf(TEXT("%s/levels"), *APIBaseURL);
		Verb = TEXT("POST");
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = CreateRequest(Verb, URL);

	// Build JSON body
	TSharedPtr<FJsonObject> Body = MakeShareable(new FJsonObject());
	Body->SetStringField(TEXT("name"), Params.WorldInfo.WorldName.ToString());
	Body->SetStringField(TEXT("description"), Params.WorldInfo.Description.ToString());
	Body->SetStringField(TEXT("version"), Params.WorldInfo.Version);
	Body->SetNumberField(TEXT("max_players"), Params.WorldInfo.MaxPlayers);
	Body->SetNumberField(TEXT("required_level"), Params.WorldInfo.RequiredLevel);
	Body->SetBoolField(TEXT("featured"), Params.WorldInfo.bFeatured);

	// Tags as JSON array
	TArray<TSharedPtr<FJsonValue>> TagsArray;
	for (const FString& Tag : Params.WorldInfo.Tags)
	{
		TagsArray.Add(MakeShareable(new FJsonValueString(Tag)));
	}
	Body->SetArrayField(TEXT("tags"), TagsArray);

	FString BodyString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&BodyString);
	FJsonSerializer::Serialize(Body.ToSharedRef(), Writer);
	Request->SetContentAsString(BodyString);

	FUWLevelUploadDelegate CallbackCopy = Callback;
	Request->OnProcessRequestComplete().BindLambda([CallbackCopy](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bSuccess)
	{
		if (bSuccess && Response.IsValid() && Response->GetResponseCode() >= 200 && Response->GetResponseCode() < 300)
		{
			TSharedPtr<FJsonObject> JsonObj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, JsonObj) && JsonObj.IsValid())
			{
				FString WorldID = JsonObj->GetStringField(TEXT("id"));
				CallbackCopy.ExecuteIfBound(true, WorldID);
				return;
			}
		}
		CallbackCopy.ExecuteIfBound(false, TEXT(""));
	});

	Request->ProcessRequest();

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelService: Uploading level %s"), *Params.WorldInfo.WorldName.ToString());
}

void UUWLevelService::DeleteLevel(const FString& WorldID, const FUWLevelUploadDelegate& Callback)
{
	FString URL = FString::Printf(TEXT("%s/levels/%s"), *APIBaseURL, *WorldID);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = CreateRequest(TEXT("DELETE"), URL);

	FUWLevelUploadDelegate CallbackCopy = Callback;
	FString WorldIDCopy = WorldID;
	Request->OnProcessRequestComplete().BindLambda([CallbackCopy, WorldIDCopy](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bSuccess)
	{
		const bool bOk = bSuccess && Response.IsValid() && Response->GetResponseCode() >= 200 && Response->GetResponseCode() < 300;
		CallbackCopy.ExecuteIfBound(bOk, bOk ? WorldIDCopy : FString());
	});

	Request->ProcessRequest();
}

void UUWLevelService::UpdateLevelInfo(const FString& WorldID, const FUWWorldInfo& NewInfo, const FUWLevelInfoDelegate& Callback)
{
	FString URL = FString::Printf(TEXT("%s/levels/%s"), *APIBaseURL, *WorldID);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = CreateRequest(TEXT("PUT"), URL);

	// Build JSON body
	TSharedPtr<FJsonObject> Body = MakeShareable(new FJsonObject());
	Body->SetStringField(TEXT("name"), NewInfo.WorldName.ToString());
	Body->SetStringField(TEXT("description"), NewInfo.Description.ToString());
	Body->SetStringField(TEXT("version"), NewInfo.Version);
	Body->SetNumberField(TEXT("max_players"), NewInfo.MaxPlayers);
	Body->SetNumberField(TEXT("required_level"), NewInfo.RequiredLevel);
	Body->SetBoolField(TEXT("featured"), NewInfo.bFeatured);

	// Tags as JSON array
	TArray<TSharedPtr<FJsonValue>> TagsArray;
	for (const FString& Tag : NewInfo.Tags)
	{
		TagsArray.Add(MakeShareable(new FJsonValueString(Tag)));
	}
	Body->SetArrayField(TEXT("tags"), TagsArray);

	FString BodyString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&BodyString);
	FJsonSerializer::Serialize(Body.ToSharedRef(), Writer);
	Request->SetContentAsString(BodyString);

	FUWLevelInfoDelegate CallbackCopy = Callback;
	Request->OnProcessRequestComplete().BindLambda([this, CallbackCopy](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bSuccess)
	{
		if (bSuccess && Response.IsValid() && Response->GetResponseCode() >= 200 && Response->GetResponseCode() < 300)
		{
			TSharedPtr<FJsonObject> JsonObj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, JsonObj) && JsonObj.IsValid())
			{
				FUWWorldInfo Info = ParseWorldInfo(JsonObj);
				CallbackCopy.ExecuteIfBound(true, Info);
				return;
			}
		}
		FUWWorldInfo EmptyInfo;
		CallbackCopy.ExecuteIfBound(false, EmptyInfo);
	});

	Request->ProcessRequest();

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

	// Fetch level info first to validate the level exists
	FString URL = FString::Printf(TEXT("%s/levels/%s"), *APIBaseURL, *WorldID);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = CreateRequest(TEXT("GET"), URL);

	FString WorldIDCopy = WorldID;
	Request->OnProcessRequestComplete().BindLambda([this, WorldIDCopy](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bSuccess)
	{
		if (bSuccess && Response.IsValid() && Response->GetResponseCode() >= 200 && Response->GetResponseCode() < 300)
		{
			TSharedPtr<FJsonObject> JsonObj;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, JsonObj) && JsonObj.IsValid())
			{
				StartDownloadAfterInfoFetch(true, ParseWorldInfo(JsonObj), WorldIDCopy);
				return;
			}
		}
		OnDownloadComplete(WorldIDCopy, false, TEXT(""), TEXT("Failed to get level info"));
	});

	Request->ProcessRequest();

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

	HttpRequest->OnRequestProgress64().BindLambda([this, WorldID](FHttpRequestPtr Request, uint64 BytesSent, uint64 BytesReceived)
	{
		int64 TotalSize = 0;
		if (Request->GetResponse().IsValid())
		{
			TotalSize = Request->GetResponse()->GetContentLength();
		}
		HandleDownloadProgress(WorldID, static_cast<int64>(BytesReceived), TotalSize);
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

FUWWorldInfo UUWLevelService::ParseWorldInfo(TSharedPtr<FJsonObject> JsonObj) const
{
	FUWWorldInfo Info;
	if (!JsonObj.IsValid())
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
	const TArray<TSharedPtr<FJsonValue>>* TagsArray;
	if (JsonObj->TryGetArrayField(TEXT("tags"), TagsArray))
	{
		for (const TSharedPtr<FJsonValue>& TagValue : *TagsArray)
		{
			FString TagStr;
			if (TagValue.IsValid() && TagValue->TryGetString(TagStr))
			{
				Info.Tags.Add(TagStr);
			}
		}
	}

	return Info;
}

FUWLevelSearchResult UUWLevelService::ParseSearchResult(TSharedPtr<FJsonObject> JsonObj) const
{
	FUWLevelSearchResult Result;
	if (!JsonObj.IsValid())
	{
		return Result;
	}

	Result.TotalCount = static_cast<int32>(JsonObj->GetNumberField(TEXT("total")));
	Result.Page = static_cast<int32>(JsonObj->GetNumberField(TEXT("page")));
	Result.TotalPages = static_cast<int32>(JsonObj->GetNumberField(TEXT("total_pages")));

	const TArray<TSharedPtr<FJsonValue>>* DataArray;
	if (JsonObj->TryGetArrayField(TEXT("data"), DataArray))
	{
		for (const TSharedPtr<FJsonValue>& Item : *DataArray)
		{
			if (Item.IsValid())
			{
				const TSharedPtr<FJsonObject>* ItemObj;
				if (Item->TryGetObject(ItemObj))
				{
					Result.Worlds.Add(ParseWorldInfo(*ItemObj));
				}
			}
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
