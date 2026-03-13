// Copyright NALWorlds Team. All Rights Reserved.

#include "Metaverse/UWWorldGate.h"
#include "Metaverse/UWLevelService.h"
#include "Metaverse/UWLevelLoader.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UEWorldsGameplay.h"

AUWWorldGate::AUWWorldGate()
{
	PrimaryActorTick.bCanEverTick = true;

	GateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GateMesh"));
	RootComponent = GateMesh;

	InfoDisplayPoint = CreateDefaultSubobject<USceneComponent>(TEXT("InfoDisplayPoint"));
	InfoDisplayPoint->SetupAttachment(GateMesh);
	InfoDisplayPoint->SetRelativeLocation(FVector(0.0f, 0.0f, 200.0f));

	InteractionTrigger = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionTrigger"));
	InteractionTrigger->SetupAttachment(GateMesh);
	InteractionTrigger->SetSphereRadius(300.0f);
	InteractionTrigger->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
}

void AUWWorldGate::BeginPlay()
{
	Super::BeginPlay();

	// Initialize cached world info from static config
	if (!bDynamicWorld)
	{
		CachedWorldInfo = TargetWorld;
		CachedWorldInfo.Status = EUWWorldStatus::Online;
	}
	else
	{
		RefreshWorldInfo();
	}

	UpdateDisplay();
}

void AUWWorldGate::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Periodic refresh
	if (bDynamicWorld || bShowFeaturedWorld)
	{
		TimeSinceRefresh += DeltaTime;
		if (TimeSinceRefresh >= RefreshInterval)
		{
			TimeSinceRefresh = 0.0f;
			RefreshWorldInfo();
		}
	}
}

bool AUWWorldGate::IsWorldAvailable() const
{
	return CachedWorldInfo.Status == EUWWorldStatus::Online &&
		(CachedWorldInfo.MaxPlayers == 0 || CachedWorldInfo.PlayerCount < CachedWorldInfo.MaxPlayers);
}

void AUWWorldGate::RefreshWorldInfo()
{
	if (bIsFetching)
	{
		return;
	}

	bIsFetching = true;

	FString WorldID = bDynamicWorld ? DynamicWorldID : TargetWorld.WorldID;

	if (bShowFeaturedWorld)
	{
		// TODO: Fetch featured world from service
		WorldID = TEXT("featured");
	}

	FetchWorldInfo(WorldID);
}

void AUWWorldGate::FetchWorldInfo_Implementation(const FString& WorldID)
{
	// Use LevelService if available
	UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this);
	if (GameInstance)
	{
		UUWLevelService* LevelService = GameInstance->GetSubsystem<UUWLevelService>();
		if (LevelService)
		{
			if (bShowFeaturedWorld)
			{
				// Fetch featured world
				LevelService->GetFeaturedLevels(1, FUWLevelSearchDelegate::CreateLambda(
					[this](bool bSuccess, const FUWLevelSearchResult& Result)
					{
						if (bSuccess && Result.Worlds.Num() > 0)
						{
							OnWorldInfoReceived(Result.Worlds[0]);
						}
						else
						{
							// Fallback to placeholder
							FUWWorldInfo Info;
							Info.WorldID = TEXT("featured");
							Info.WorldName = NSLOCTEXT("UWWorldGate", "NoFeatured", "No Featured World");
							Info.Status = EUWWorldStatus::Offline;
							OnWorldInfoReceived(Info);
						}
					}));
			}
			else
			{
				// Fetch specific world info
				LevelService->GetLevelInfo(WorldID, FUWLevelInfoDelegate::CreateLambda(
					[this, WorldID](bool bSuccess, const FUWWorldInfo& Info)
					{
						if (bSuccess)
						{
							OnWorldInfoReceived(Info);
						}
						else
						{
							// Fallback to placeholder
							FUWWorldInfo PlaceholderInfo;
							PlaceholderInfo.WorldID = WorldID;
							PlaceholderInfo.WorldName = FText::FromString(FString::Printf(TEXT("World %s"), *WorldID));
							PlaceholderInfo.Status = EUWWorldStatus::Unknown;
							OnWorldInfoReceived(PlaceholderInfo);
						}
					}));
			}
			return;
		}
	}

	// Fallback implementation if no LevelService available
	FUWWorldInfo Info;
	Info.WorldID = WorldID;
	Info.WorldName = FText::FromString(FString::Printf(TEXT("World %s"), *WorldID));
	Info.Status = EUWWorldStatus::Online;
	Info.PlayerCount = FMath::RandRange(0, 50);
	Info.MaxPlayers = 100;

	// Simulate delay
	FTimerHandle TimerHandle;
	GetWorld()->GetTimerManager().SetTimer(TimerHandle,
		[this, Info]()
		{
			OnWorldInfoReceived(Info);
		},
		0.5f, false);
}

bool AUWWorldGate::TravelToWorld(AActor* Traveler)
{
	if (!CanTravel(Traveler))
	{
		OnTravelFailed.Broadcast(this, Traveler, CachedWorldInfo.WorldID);
		return false;
	}

	if (!K2_OnPreTravel(Traveler))
	{
		return false;
	}

	OnTravelBegin.Broadcast(this, Traveler, CachedWorldInfo.WorldID);

	// Save state if configured
	if (bSaveStateOnTravel)
	{
		// TODO: Save player state via game instance
	}

	ExecuteWorldTravel(Traveler, CachedWorldInfo.WorldID);

	return true;
}

bool AUWWorldGate::TravelWithParty(AActor* PartyLeader)
{
	if (!bAllowPartyTravel || !PartyLeader)
	{
		return false;
	}

	// TODO: Get party members and travel together
	return TravelToWorld(PartyLeader);
}

void AUWWorldGate::SetTargetWorld(const FUWWorldInfo& NewWorld)
{
	TargetWorld = NewWorld;
	CachedWorldInfo = NewWorld;
	UpdateDisplay();

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("WorldGate %s: Target set to %s"),
		*GetName(), *NewWorld.WorldID);
}

bool AUWWorldGate::CanTravel(AActor* Traveler) const
{
	if (!Traveler || !IsActive())
	{
		return false;
	}

	if (!IsWorldAvailable())
	{
		return false;
	}

	// Check level requirement
	if (CachedWorldInfo.RequiredLevel > 0)
	{
		// TODO: Check player level
	}

	return true;
}

void AUWWorldGate::ExecuteWorldTravel_Implementation(AActor* Traveler, const FString& WorldID)
{
	UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(this);
	if (!GameInstance)
	{
		OnTravelFailed.Broadcast(this, Traveler, WorldID);
		return;
	}

	// Check if level is a user-created world (needs downloading/mounting)
	UUWLevelService* LevelService = GameInstance->GetSubsystem<UUWLevelService>();
	UUWLevelLoader* LevelLoader = GameInstance->GetSubsystem<UUWLevelLoader>();

	if (LevelLoader && LevelLoader->IsLevelMounted(WorldID))
	{
		// Level is already mounted, load it directly
		FString Error;
		if (LevelLoader->CanLoadLevel(WorldID, Error))
		{
			LevelLoader->LoadLevel(WorldID);
			UE_LOG(LogUEWorldsGameplay, Log, TEXT("WorldGate %s: Loading mounted world %s"), *GetName(), *WorldID);
		}
		else
		{
			UE_LOG(LogUEWorldsGameplay, Warning, TEXT("WorldGate %s: Cannot load world %s: %s"), *GetName(), *WorldID, *Error);
			OnTravelFailed.Broadcast(this, Traveler, WorldID);
		}
		return;
	}

	// Check if level needs to be downloaded first
	if (LevelService && !LevelService->IsLevelCached(WorldID))
	{
		// Download the level first
		UE_LOG(LogUEWorldsGameplay, Log, TEXT("WorldGate %s: Downloading world %s"), *GetName(), *WorldID);

		LevelService->DownloadLevel(WorldID,
			FUWLevelDownloadProgressDelegate::CreateLambda([this, WorldID](const FUWLevelDownloadProgress& Progress)
			{
				UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("WorldGate %s: Download progress %.1f%%"), *GetName(), Progress.Progress * 100.0f);
			}),
			FUWLevelDownloadCompleteDelegate::CreateLambda([this, Traveler, WorldID](bool bSuccess, const FString& LocalPath)
			{
				if (bSuccess)
				{
					// Mount and load the level
					UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
					if (GI)
					{
						UUWLevelLoader* Loader = GI->GetSubsystem<UUWLevelLoader>();
						if (Loader)
						{
							Loader->MountLevel(LocalPath, FUWLevelMountDelegate::CreateLambda(
								[this, Traveler, WorldID](bool bMounted, const FString& MountedWorldID)
								{
									if (bMounted)
									{
										UGameInstance* GI2 = UGameplayStatics::GetGameInstance(this);
										if (GI2)
										{
											UUWLevelLoader* Loader2 = GI2->GetSubsystem<UUWLevelLoader>();
											if (Loader2)
											{
												Loader2->LoadLevel(WorldID);
											}
										}
									}
									else
									{
										OnTravelFailed.Broadcast(this, Traveler, WorldID);
									}
								}));
						}
					}
				}
				else
				{
					OnTravelFailed.Broadcast(this, Traveler, WorldID);
				}
			}));
		return;
	}

	// If level is cached but not mounted, mount and load it
	if (LevelService && LevelLoader && LevelService->IsLevelCached(WorldID))
	{
		FString CachedPath = LevelService->GetCachedLevelPath(WorldID);
		LevelLoader->MountLevel(CachedPath, FUWLevelMountDelegate::CreateLambda(
			[this, Traveler, WorldID](bool bMounted, const FString& MountedWorldID)
			{
				if (bMounted)
				{
					UGameInstance* GI = UGameplayStatics::GetGameInstance(this);
					if (GI)
					{
						UUWLevelLoader* Loader = GI->GetSubsystem<UUWLevelLoader>();
						if (Loader)
						{
							Loader->LoadLevel(WorldID);
						}
					}
				}
				else
				{
					OnTravelFailed.Broadcast(this, Traveler, WorldID);
				}
			}));
		return;
	}

	// Fallback: treat as server address for non-user-created worlds
	if (APlayerController* PC = Cast<APlayerController>(Cast<APawn>(Traveler)->GetController()))
	{
		// Build travel URL
		FString TravelURL = WorldID;

		// Add options
		TravelURL += TEXT("?game=NALWorlds");

		PC->ClientTravel(TravelURL, ETravelType::TRAVEL_Absolute);

		UE_LOG(LogUEWorldsGameplay, Log, TEXT("WorldGate %s: Traveling to world %s"), *GetName(), *WorldID);
	}
}

void AUWWorldGate::OnWorldInfoReceived(const FUWWorldInfo& WorldInfo)
{
	bIsFetching = false;
	CachedWorldInfo = WorldInfo;

	OnWorldInfoUpdated.Broadcast(this, WorldInfo);
	K2_OnWorldInfoReceived(WorldInfo);

	UpdateDisplay();

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("WorldGate %s: Received info for %s (players: %d/%d)"),
		*GetName(), *WorldInfo.WorldID, WorldInfo.PlayerCount, WorldInfo.MaxPlayers);
}

void AUWWorldGate::UpdateDisplay()
{
	// TODO: Update 3D UI/hologram display with world info
	// This would typically involve:
	// - Updating text components with world name, description
	// - Showing player count
	// - Displaying preview image
	// - Showing status indicator
}
