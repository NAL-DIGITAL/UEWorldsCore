// Copyright NALWorlds Team. All Rights Reserved.

#include "Avatar/UWAvatarSyncClient.h"
#include "UWAvatar.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFilemanager.h"

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

TSharedRef<IHttpRequest> UUWAvatarSyncClient::CreateRequest(
	const FString& Verb, const FString& Endpoint) const
{
	TSharedRef<IHttpRequest> Request = FHttpModule::Get().CreateRequest();
	Request->SetVerb(Verb);
	Request->SetURL(ServerBaseURL / Endpoint);
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));

	if (!AuthToken.IsEmpty())
	{
		Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *AuthToken));
	}

	return Request;
}

FString UUWAvatarSyncClient::ProfileToJsonString(const FUWAvatarProfile& Profile) const
{
	FString JsonString;
	FJsonObjectConverter::UStructToJsonObjectString(Profile, JsonString);
	return JsonString;
}

bool UUWAvatarSyncClient::JsonObjectToProfile(
	const TSharedPtr<FJsonObject>& JsonObject, FUWAvatarProfile& OutProfile) const
{
	if (!JsonObject.IsValid())
	{
		return false;
	}

	return FJsonObjectConverter::JsonObjectToUStruct(JsonObject.ToSharedRef(), &OutProfile);
}

FUWAvatarProfile UUWAvatarSyncClient::ResolveConflict(
	const FUWAvatarProfile& Local, const FUWAvatarProfile& Server)
{
	// Last-Writer-Wins by LastModified timestamp
	if (Local.LastModified > Server.LastModified)
	{
		UE_LOG(LogUWAvatar, Log,
			TEXT("Conflict resolved: local wins for profile %s (local=%s > server=%s)"),
			*Local.ProfileID.ToString(),
			*Local.LastModified.ToString(),
			*Server.LastModified.ToString());

		// Keep local data but adopt server version for next PUT
		FUWAvatarProfile Merged = Local;
		Merged.Version = Server.Version;
		return Merged;
	}
	else
	{
		UE_LOG(LogUWAvatar, Log,
			TEXT("Conflict resolved: server wins for profile %s (server=%s >= local=%s)"),
			*Server.ProfileID.ToString(),
			*Server.LastModified.ToString(),
			*Local.LastModified.ToString());
		return Server;
	}
}

void UUWAvatarSyncClient::CheckReconcileComplete()
{
	if (PendingReconcileOps <= 0)
	{
		const bool bAllSuccess = (ReconcileFailCount == 0);
		const FString Message = FString::Printf(
			TEXT("Reconcile complete: %d succeeded, %d failed"),
			ReconcileSuccessCount, ReconcileFailCount);

		UE_LOG(LogUWAvatar, Log, TEXT("%s"), *Message);
		OnSyncComplete.Broadcast(bAllSuccess, Message);

		ReconcileSuccessCount = 0;
		ReconcileFailCount = 0;
	}
}

// ---------------------------------------------------------------------------
// Reconcile — full bidirectional sync
// ---------------------------------------------------------------------------

void UUWAvatarSyncClient::Reconcile(const TArray<FUWAvatarProfile>& LocalProfiles)
{
	PendingLocalProfiles = LocalProfiles;
	PendingReconcileOps = 0;
	ReconcileSuccessCount = 0;
	ReconcileFailCount = 0;

	// GET /api/v1/avatars/profiles — server returns list with ID + Version
	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), TEXT("api/v1/avatars/profiles"));

	Request->OnProcessRequestComplete().BindUObject(
		this, &UUWAvatarSyncClient::OnReconcileResponse);

	UE_LOG(LogUWAvatar, Log, TEXT("Starting reconcile with %d local profiles"), LocalProfiles.Num());
	Request->ProcessRequest();
}

void UUWAvatarSyncClient::OnReconcileResponse(
	FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess)
{
	if (!bSuccess || !Response.IsValid())
	{
		const FString Msg = TEXT("Reconcile failed: no response from server");
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	const int32 Code = Response->GetResponseCode();
	if (Code < 200 || Code >= 300)
	{
		const FString Msg = FString::Printf(
			TEXT("Reconcile failed: HTTP %d — %s"), Code, *Response->GetContentAsString());
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	// Parse server profile list
	TSharedPtr<FJsonValue> JsonValue;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, JsonValue) || !JsonValue.IsValid())
	{
		const FString Msg = TEXT("Reconcile failed: invalid JSON from server");
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	const TArray<TSharedPtr<FJsonValue>>* ServerArray = nullptr;
	if (!JsonValue->TryGetArray(ServerArray) || ServerArray == nullptr)
	{
		const FString Msg = TEXT("Reconcile failed: expected JSON array from server");
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	// Build server profile map: ProfileID string → {Version, full JSON object}
	struct FServerEntry
	{
		FGuid ProfileID;
		int32 Version;
		TSharedPtr<FJsonObject> JsonObj;
	};
	TMap<FString, FServerEntry> ServerMap;

	for (const TSharedPtr<FJsonValue>& Entry : *ServerArray)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!Entry->TryGetObject(Obj) || !Obj || !(*Obj).IsValid())
		{
			continue;
		}

		FServerEntry SE;
		FString IdStr;
		if ((*Obj)->TryGetStringField(TEXT("ProfileID"), IdStr))
		{
			FGuid::Parse(IdStr, SE.ProfileID);
		}
		else if ((*Obj)->TryGetStringField(TEXT("profile_id"), IdStr))
		{
			// Handle snake_case from Python backend
			FGuid::Parse(IdStr, SE.ProfileID);
		}

		(*Obj)->TryGetNumberField(TEXT("Version"), SE.Version);
		if (SE.Version == 0)
		{
			// Try snake_case
			int32 V = 0;
			if ((*Obj)->TryGetNumberField(TEXT("version"), V))
			{
				SE.Version = V;
			}
		}

		SE.JsonObj = *Obj;

		if (SE.ProfileID.IsValid())
		{
			ServerMap.Add(SE.ProfileID.ToString(), SE);
		}
	}

	UE_LOG(LogUWAvatar, Log,
		TEXT("Reconcile: %d local, %d server profiles"),
		PendingLocalProfiles.Num(), ServerMap.Num());

	// Track which server profiles we matched
	TSet<FString> MatchedServerIDs;

	// Compare each local profile against server
	for (const FUWAvatarProfile& Local : PendingLocalProfiles)
	{
		const FString IdStr = Local.ProfileID.ToString();
		const FServerEntry* ServerEntry = ServerMap.Find(IdStr);

		if (!ServerEntry)
		{
			// Local-only: upload to server (POST new)
			UE_LOG(LogUWAvatar, Log, TEXT("Reconcile: uploading new profile %s"), *IdStr);
			PendingReconcileOps++;
			UploadProfile(Local);
		}
		else
		{
			MatchedServerIDs.Add(IdStr);

			if (Local.Version == ServerEntry->Version)
			{
				// Same version — no action needed
				UE_LOG(LogUWAvatar, Verbose,
					TEXT("Reconcile: profile %s is in sync (v%d)"), *IdStr, Local.Version);
			}
			else
			{
				// Version mismatch — need to resolve
				FUWAvatarProfile ServerProfile;
				if (JsonObjectToProfile(ServerEntry->JsonObj, ServerProfile))
				{
					FUWAvatarProfile Winner = ResolveConflict(Local, ServerProfile);
					if (Winner.LastModified == Local.LastModified)
					{
						// Local won — push to server with server's version
						UE_LOG(LogUWAvatar, Log,
							TEXT("Reconcile: local wins conflict for %s, uploading"), *IdStr);
						PendingReconcileOps++;
						UploadProfile(Winner);
					}
					else
					{
						// Server won — already have the data in ServerProfile
						// Broadcast will happen via CheckReconcileComplete
						UE_LOG(LogUWAvatar, Log,
							TEXT("Reconcile: server wins conflict for %s, keeping server data"), *IdStr);
					}
				}
				else
				{
					UE_LOG(LogUWAvatar, Warning,
						TEXT("Reconcile: failed to parse server profile %s, uploading local"), *IdStr);
					PendingReconcileOps++;
					UploadProfile(Local);
				}
			}
		}
	}

	// Server-only profiles: download from server to local.
	DownloadedProfiles.Empty();
	for (const auto& Pair : ServerMap)
	{
		if (!MatchedServerIDs.Contains(Pair.Key))
		{
			// Try to parse the full profile from the listing data we already have
			FUWAvatarProfile ServerProfile;
			if (JsonObjectToProfile(Pair.Value.JsonObj, ServerProfile))
			{
				UE_LOG(LogUWAvatar, Log,
					TEXT("Reconcile: downloaded server-only profile %s from listing data"),
					*Pair.Key);
				DownloadedProfiles.Add(ServerProfile);
				ReconcileSuccessCount++;
			}
			else
			{
				// Listing data was incomplete — fetch the full profile from the server
				UE_LOG(LogUWAvatar, Log,
					TEXT("Reconcile: fetching full server-only profile %s"),
					*Pair.Key);
				PendingReconcileOps++;
				DownloadProfile(Pair.Key);
			}
		}
	}

	// If no async ops were queued, signal completion immediately
	if (PendingReconcileOps == 0)
	{
		const FString Msg = TEXT("Reconcile complete: all profiles in sync");
		UE_LOG(LogUWAvatar, Log, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(true, Msg);
	}
}

// ---------------------------------------------------------------------------
// Upload Profile — PUT (existing) or POST (new)
// ---------------------------------------------------------------------------

void UUWAvatarSyncClient::UploadProfile(const FUWAvatarProfile& Profile)
{
	const FString IdStr = Profile.ProfileID.ToString();
	const bool bIsNew = (Profile.Version == 0);

	TSharedRef<IHttpRequest> Request = bIsNew
		? CreateRequest(TEXT("POST"), TEXT("api/v1/avatars/profiles"))
		: CreateRequest(TEXT("PUT"), FString::Printf(TEXT("api/v1/avatars/profiles/%s"), *IdStr));

	const FString Body = ProfileToJsonString(Profile);
	Request->SetContentAsString(Body);

	Request->OnProcessRequestComplete().BindUObject(
		this, &UUWAvatarSyncClient::OnUploadProfileResponse);

	UE_LOG(LogUWAvatar, Log,
		TEXT("Uploading profile %s (%s, v%d)"),
		*IdStr, bIsNew ? TEXT("POST new") : TEXT("PUT update"), Profile.Version);

	Request->ProcessRequest();
}

void UUWAvatarSyncClient::OnUploadProfileResponse(
	FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess)
{
	const bool bIsReconcileOp = (PendingReconcileOps > 0);

	if (!bSuccess || !Response.IsValid())
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Upload profile failed: no response"));
		if (bIsReconcileOp)
		{
			PendingReconcileOps--;
			ReconcileFailCount++;
			CheckReconcileComplete();
		}
		else
		{
			OnSyncComplete.Broadcast(false, TEXT("Upload failed: no response"));
		}
		return;
	}

	const int32 Code = Response->GetResponseCode();

	if (Code == 409)
	{
		// Conflict — optimistic concurrency violation.
		// Re-fetch the server version, merge via LWW, then retry.
		UE_LOG(LogUWAvatar, Warning, TEXT("Upload got 409 Conflict, attempting LWW merge"));

		// Extract the profile ID from the request URL
		const FString URL = Request->GetURL();

		// Parse the profile ID from URL: .../profiles/{id}
		FString ProfileIdStr;
		int32 LastSlash = INDEX_NONE;
		if (URL.FindLastChar(TEXT('/'), LastSlash) && LastSlash != INDEX_NONE)
		{
			ProfileIdStr = URL.RightChop(LastSlash + 1);
		}

		if (ProfileIdStr.IsEmpty())
		{
			UE_LOG(LogUWAvatar, Error, TEXT("409 Conflict but cannot extract profile ID from URL: %s"), *URL);
			if (bIsReconcileOp)
			{
				PendingReconcileOps--;
				ReconcileFailCount++;
				CheckReconcileComplete();
			}
			else
			{
				OnSyncComplete.Broadcast(false, TEXT("Conflict: cannot determine profile ID"));
			}
			return;
		}

		// Find the local profile we were trying to upload
		FUWAvatarProfile LocalProfile;
		bool bFoundLocal = false;
		FGuid TargetID;
		FGuid::Parse(ProfileIdStr, TargetID);

		for (const FUWAvatarProfile& LP : PendingLocalProfiles)
		{
			if (LP.ProfileID == TargetID)
			{
				LocalProfile = LP;
				bFoundLocal = true;
				break;
			}
		}

		// Also try to deserialize from the original request body
		if (!bFoundLocal)
		{
			const TArray<uint8>& ContentPayload = Request->GetContent();
			if (ContentPayload.Num() > 0)
			{
				const FString BodyStr = FString(
					UTF8_TO_TCHAR(reinterpret_cast<const char*>(ContentPayload.GetData())));

				TSharedPtr<FJsonObject> BodyJson;
				const TSharedRef<TJsonReader<>> BodyReader = TJsonReaderFactory<>::Create(BodyStr);
				if (FJsonSerializer::Deserialize(BodyReader, BodyJson) && BodyJson.IsValid())
				{
					bFoundLocal = JsonObjectToProfile(BodyJson, LocalProfile);
				}
			}
		}

		if (!bFoundLocal)
		{
			UE_LOG(LogUWAvatar, Error, TEXT("409 Conflict but cannot find local profile for ID %s"), *ProfileIdStr);
			if (bIsReconcileOp)
			{
				PendingReconcileOps--;
				ReconcileFailCount++;
				CheckReconcileComplete();
			}
			else
			{
				OnSyncComplete.Broadcast(false, TEXT("Conflict: cannot find local profile for merge"));
			}
			return;
		}

		// Fetch the current server version
		TSharedRef<IHttpRequest> FetchRequest = CreateRequest(
			TEXT("GET"),
			FString::Printf(TEXT("api/v1/avatars/profiles/%s"), *ProfileIdStr));

		FetchRequest->OnProcessRequestComplete().BindUObject(
			this, &UUWAvatarSyncClient::OnConflictFetchResponse, LocalProfile);

		FetchRequest->ProcessRequest();
		return; // Do NOT decrement PendingReconcileOps — the re-fetch continues the chain
	}

	if (Code < 200 || Code >= 300)
	{
		const FString Msg = FString::Printf(
			TEXT("Upload profile failed: HTTP %d — %s"), Code, *Response->GetContentAsString());
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		if (bIsReconcileOp)
		{
			PendingReconcileOps--;
			ReconcileFailCount++;
			CheckReconcileComplete();
		}
		else
		{
			OnSyncComplete.Broadcast(false, Msg);
		}
		return;
	}

	// Success
	UE_LOG(LogUWAvatar, Log, TEXT("Profile uploaded successfully (HTTP %d)"), Code);
	if (bIsReconcileOp)
	{
		PendingReconcileOps--;
		ReconcileSuccessCount++;
		CheckReconcileComplete();
	}
	else
	{
		OnSyncComplete.Broadcast(true, TEXT("Profile uploaded"));
	}
}

void UUWAvatarSyncClient::OnConflictFetchResponse(
	FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess,
	FUWAvatarProfile LocalProfile)
{
	const bool bIsReconcileOp = (PendingReconcileOps > 0);

	if (!bSuccess || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Conflict resolution fetch failed"));
		if (bIsReconcileOp)
		{
			PendingReconcileOps--;
			ReconcileFailCount++;
			CheckReconcileComplete();
		}
		else
		{
			OnSyncComplete.Broadcast(false, TEXT("Conflict: failed to fetch server version"));
		}
		return;
	}

	// Parse server profile
	TSharedPtr<FJsonObject> ServerJson;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, ServerJson) || !ServerJson.IsValid())
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Conflict resolution: invalid JSON from server"));
		if (bIsReconcileOp)
		{
			PendingReconcileOps--;
			ReconcileFailCount++;
			CheckReconcileComplete();
		}
		else
		{
			OnSyncComplete.Broadcast(false, TEXT("Conflict: invalid server response"));
		}
		return;
	}

	FUWAvatarProfile ServerProfile;
	if (!JsonObjectToProfile(ServerJson, ServerProfile))
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Conflict resolution: failed to parse server profile"));
		if (bIsReconcileOp)
		{
			PendingReconcileOps--;
			ReconcileFailCount++;
			CheckReconcileComplete();
		}
		else
		{
			OnSyncComplete.Broadcast(false, TEXT("Conflict: failed to parse server profile"));
		}
		return;
	}

	// LWW merge
	FUWAvatarProfile Merged = ResolveConflict(LocalProfile, ServerProfile);

	// Re-upload the merged result with the server's current version
	Merged.Version = ServerProfile.Version;

	const FString IdStr = Merged.ProfileID.ToString();
	TSharedRef<IHttpRequest> PutRequest = CreateRequest(
		TEXT("PUT"),
		FString::Printf(TEXT("api/v1/avatars/profiles/%s"), *IdStr));

	PutRequest->SetContentAsString(ProfileToJsonString(Merged));
	PutRequest->OnProcessRequestComplete().BindUObject(
		this, &UUWAvatarSyncClient::OnUploadProfileResponse);

	UE_LOG(LogUWAvatar, Log,
		TEXT("Conflict resolved, re-uploading merged profile %s (v%d)"),
		*IdStr, Merged.Version);

	PutRequest->ProcessRequest();
}

// ---------------------------------------------------------------------------
// Download Profile — fetch a single profile by ID from the server
// ---------------------------------------------------------------------------

void UUWAvatarSyncClient::DownloadProfile(const FString& ProfileID)
{
	TSharedRef<IHttpRequest> Request = CreateRequest(
		TEXT("GET"),
		FString::Printf(TEXT("api/v1/avatars/profiles/%s"), *ProfileID));

	Request->OnProcessRequestComplete().BindUObject(
		this, &UUWAvatarSyncClient::OnDownloadProfileResponse);

	UE_LOG(LogUWAvatar, Log, TEXT("Downloading profile %s from server"), *ProfileID);
	Request->ProcessRequest();
}

void UUWAvatarSyncClient::OnDownloadProfileResponse(
	FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess)
{
	const bool bIsReconcileOp = (PendingReconcileOps > 0);

	if (!bSuccess || !Response.IsValid())
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Download profile failed: no response"));
		if (bIsReconcileOp)
		{
			PendingReconcileOps--;
			ReconcileFailCount++;
			CheckReconcileComplete();
		}
		else
		{
			OnSyncComplete.Broadcast(false, TEXT("Download profile failed: no response"));
		}
		return;
	}

	const int32 Code = Response->GetResponseCode();
	if (Code < 200 || Code >= 300)
	{
		const FString Msg = FString::Printf(
			TEXT("Download profile failed: HTTP %d — %s"), Code, *Response->GetContentAsString());
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		if (bIsReconcileOp)
		{
			PendingReconcileOps--;
			ReconcileFailCount++;
			CheckReconcileComplete();
		}
		else
		{
			OnSyncComplete.Broadcast(false, Msg);
		}
		return;
	}

	// Parse the profile
	TSharedPtr<FJsonObject> ProfileJson;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, ProfileJson) || !ProfileJson.IsValid())
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Download profile: invalid JSON from server"));
		if (bIsReconcileOp)
		{
			PendingReconcileOps--;
			ReconcileFailCount++;
			CheckReconcileComplete();
		}
		else
		{
			OnSyncComplete.Broadcast(false, TEXT("Download profile: invalid JSON"));
		}
		return;
	}

	FUWAvatarProfile DownloadedProfile;
	if (!JsonObjectToProfile(ProfileJson, DownloadedProfile))
	{
		UE_LOG(LogUWAvatar, Error, TEXT("Download profile: failed to deserialize profile"));
		if (bIsReconcileOp)
		{
			PendingReconcileOps--;
			ReconcileFailCount++;
			CheckReconcileComplete();
		}
		else
		{
			OnSyncComplete.Broadcast(false, TEXT("Download profile: deserialization failed"));
		}
		return;
	}

	// Store the downloaded profile
	DownloadedProfiles.Add(DownloadedProfile);

	UE_LOG(LogUWAvatar, Log, TEXT("Profile %s downloaded successfully (v%d)"),
		*DownloadedProfile.ProfileID.ToString(), DownloadedProfile.Version);

	if (bIsReconcileOp)
	{
		PendingReconcileOps--;
		ReconcileSuccessCount++;
		CheckReconcileComplete();
	}
	else
	{
		OnSyncComplete.Broadcast(true, TEXT("Profile downloaded"));
	}
}

// ---------------------------------------------------------------------------
// VRM Upload — presigned URL flow
// ---------------------------------------------------------------------------

void UUWAvatarSyncClient::UploadVRM(const FString& FilePath, const FString& SourceHash)
{
	if (!FPaths::FileExists(FilePath))
	{
		const FString Msg = FString::Printf(TEXT("VRM file not found: %s"), *FilePath);
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	// POST /api/v1/avatars/vrm/upload with source_hash to get presigned URL
	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("POST"), TEXT("api/v1/avatars/vrm/upload"));

	TSharedPtr<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("source_hash"), SourceHash);

	FString BodyStr;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&BodyStr);
	FJsonSerializer::Serialize(Body.ToSharedRef(), Writer);

	Request->SetContentAsString(BodyStr);
	Request->OnProcessRequestComplete().BindUObject(
		this, &UUWAvatarSyncClient::OnUploadVRMPresignResponse, FilePath);

	UE_LOG(LogUWAvatar, Log, TEXT("Requesting presigned upload URL for VRM (hash=%s)"), *SourceHash);
	Request->ProcessRequest();
}

void UUWAvatarSyncClient::OnUploadVRMPresignResponse(
	FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess, FString FilePath)
{
	if (!bSuccess || !Response.IsValid())
	{
		const FString Msg = TEXT("VRM upload presign failed: no response");
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	const int32 Code = Response->GetResponseCode();
	if (Code < 200 || Code >= 300)
	{
		const FString Msg = FString::Printf(
			TEXT("VRM upload presign failed: HTTP %d — %s"), Code, *Response->GetContentAsString());
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	// Parse presigned URL from response
	TSharedPtr<FJsonObject> JsonObj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, JsonObj) || !JsonObj.IsValid())
	{
		const FString Msg = TEXT("VRM upload presign: invalid JSON response");
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	FString PresignedURL;
	if (!JsonObj->TryGetStringField(TEXT("upload_url"), PresignedURL))
	{
		// Try alternate field name
		if (!JsonObj->TryGetStringField(TEXT("url"), PresignedURL))
		{
			const FString Msg = TEXT("VRM upload presign: no upload_url in response");
			UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
			OnSyncComplete.Broadcast(false, Msg);
			return;
		}
	}

	// Read VRM file bytes
	TArray<uint8> FileData;
	if (!FFileHelper::LoadFileToArray(FileData, *FilePath))
	{
		const FString Msg = FString::Printf(TEXT("Failed to read VRM file: %s"), *FilePath);
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	// PUT file bytes to the presigned S3 URL
	TSharedRef<IHttpRequest> UploadRequest = FHttpModule::Get().CreateRequest();
	UploadRequest->SetVerb(TEXT("PUT"));
	UploadRequest->SetURL(PresignedURL);
	UploadRequest->SetHeader(TEXT("Content-Type"), TEXT("application/octet-stream"));
	UploadRequest->SetContent(FileData);

	UploadRequest->OnProcessRequestComplete().BindUObject(
		this, &UUWAvatarSyncClient::OnUploadVRMToS3Response);

	UE_LOG(LogUWAvatar, Log,
		TEXT("Uploading VRM to S3 (%d bytes from %s)"),
		FileData.Num(), *FilePath);

	UploadRequest->ProcessRequest();
}

void UUWAvatarSyncClient::OnUploadVRMToS3Response(
	FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess)
{
	if (!bSuccess || !Response.IsValid())
	{
		const FString Msg = TEXT("VRM S3 upload failed: no response");
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	const int32 Code = Response->GetResponseCode();
	if (Code < 200 || Code >= 300)
	{
		const FString Msg = FString::Printf(
			TEXT("VRM S3 upload failed: HTTP %d"), Code);
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	UE_LOG(LogUWAvatar, Log, TEXT("VRM file uploaded to S3 successfully"));
	OnSyncComplete.Broadcast(true, TEXT("VRM uploaded"));
}

// ---------------------------------------------------------------------------
// VRM Download — presigned URL flow
// ---------------------------------------------------------------------------

void UUWAvatarSyncClient::DownloadVRM(const FString& SourceHash, const FString& DestPath)
{
	// GET /api/v1/avatars/vrm/{source_hash} to get presigned download URL
	TSharedRef<IHttpRequest> Request = CreateRequest(
		TEXT("GET"),
		FString::Printf(TEXT("api/v1/avatars/vrm/%s"), *SourceHash));

	Request->OnProcessRequestComplete().BindUObject(
		this, &UUWAvatarSyncClient::OnDownloadVRMPresignResponse, DestPath);

	UE_LOG(LogUWAvatar, Log, TEXT("Requesting presigned download URL for VRM (hash=%s)"), *SourceHash);
	Request->ProcessRequest();
}

void UUWAvatarSyncClient::OnDownloadVRMPresignResponse(
	FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess, FString DestPath)
{
	if (!bSuccess || !Response.IsValid())
	{
		const FString Msg = TEXT("VRM download presign failed: no response");
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	const int32 Code = Response->GetResponseCode();
	if (Code < 200 || Code >= 300)
	{
		const FString Msg = FString::Printf(
			TEXT("VRM download presign failed: HTTP %d — %s"), Code, *Response->GetContentAsString());
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	// Parse presigned URL
	TSharedPtr<FJsonObject> JsonObj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, JsonObj) || !JsonObj.IsValid())
	{
		const FString Msg = TEXT("VRM download presign: invalid JSON response");
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	FString PresignedURL;
	if (!JsonObj->TryGetStringField(TEXT("download_url"), PresignedURL))
	{
		if (!JsonObj->TryGetStringField(TEXT("url"), PresignedURL))
		{
			const FString Msg = TEXT("VRM download presign: no download_url in response");
			UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
			OnSyncComplete.Broadcast(false, Msg);
			return;
		}
	}

	// GET the actual VRM file from S3
	TSharedRef<IHttpRequest> DownloadRequest = FHttpModule::Get().CreateRequest();
	DownloadRequest->SetVerb(TEXT("GET"));
	DownloadRequest->SetURL(PresignedURL);

	DownloadRequest->OnProcessRequestComplete().BindUObject(
		this, &UUWAvatarSyncClient::OnDownloadVRMFileResponse, DestPath);

	UE_LOG(LogUWAvatar, Log, TEXT("Downloading VRM from S3 to %s"), *DestPath);
	DownloadRequest->ProcessRequest();
}

void UUWAvatarSyncClient::OnDownloadVRMFileResponse(
	FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess, FString DestPath)
{
	if (!bSuccess || !Response.IsValid())
	{
		const FString Msg = TEXT("VRM S3 download failed: no response");
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	const int32 Code = Response->GetResponseCode();
	if (Code < 200 || Code >= 300)
	{
		const FString Msg = FString::Printf(TEXT("VRM S3 download failed: HTTP %d"), Code);
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	// Ensure destination directory exists
	const FString Directory = FPaths::GetPath(DestPath);
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	if (!PlatformFile.DirectoryExists(*Directory))
	{
		PlatformFile.CreateDirectoryTree(*Directory);
	}

	// Write file bytes
	const TArray<uint8>& Content = Response->GetContent();
	if (!FFileHelper::SaveArrayToFile(Content, *DestPath))
	{
		const FString Msg = FString::Printf(TEXT("Failed to write VRM file: %s"), *DestPath);
		UE_LOG(LogUWAvatar, Error, TEXT("%s"), *Msg);
		OnSyncComplete.Broadcast(false, Msg);
		return;
	}

	UE_LOG(LogUWAvatar, Log, TEXT("VRM downloaded to %s (%d bytes)"), *DestPath, Content.Num());
	OnSyncComplete.Broadcast(true, FString::Printf(TEXT("VRM downloaded: %s"), *DestPath));
}
