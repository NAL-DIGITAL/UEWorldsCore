// Copyright NALWorlds Team. All Rights Reserved.

#include "UWSocial.h"
#include "Primitives/UWPrimitive.h"
#include "Social/UWTrustTracker.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"

DEFINE_LOG_CATEGORY(LogUWSocial);

#define LOCTEXT_NAMESPACE "FUWSocialModule"

namespace UWSocialInternal
{
	/**
	 * Trust check callback bound to AUWPrimitive::OnTrustCheck.
	 * Iterates all player states in every active world to find the matching player,
	 * then checks their trust tracker component.
	 */
	static bool CheckPlayerTrust(const FUniqueNetIdRepl& PlayerID, int32 RequiredRank)
	{
		if (!PlayerID.IsValid() || RequiredRank <= 0)
		{
			return true;
		}

		// Iterate all worlds to find the player
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			UWorld* World = Context.World();
			if (!World)
			{
				continue;
			}

			AGameStateBase* GameState = World->GetGameState();
			if (!GameState)
			{
				continue;
			}

			for (APlayerState* PS : GameState->PlayerArray)
			{
				if (!PS || PS->GetUniqueId() != PlayerID)
				{
					continue;
				}

				APawn* Pawn = PS->GetPawn();
				if (!Pawn)
				{
					// Player has no pawn yet — deny by default for safety
					UE_LOG(LogUWSocial, Verbose, TEXT("Trust check: player has no pawn, denying spawn (RequiredRank=%d)"), RequiredRank);
					return false;
				}

				UUWTrustTracker* TrustTracker = Pawn->FindComponentByClass<UUWTrustTracker>();
				if (!TrustTracker)
				{
					// No trust tracker component — treat as untrusted (rank 0)
					UE_LOG(LogUWSocial, Verbose, TEXT("Trust check: no TrustTracker component on pawn, denying spawn (RequiredRank=%d)"), RequiredRank);
					return RequiredRank <= 0;
				}

				return TrustTracker->MeetsTrustRequirement(RequiredRank);
			}
		}

		// Player not found in any world — deny
		UE_LOG(LogUWSocial, Warning, TEXT("Trust check: player not found in any world, denying spawn (RequiredRank=%d)"), RequiredRank);
		return false;
	}
}

void FUWSocialModule::StartupModule()
{
	// Bind the trust check delegate so UEWorldsCore can verify trust without depending on UWSocial
	AUWPrimitive::OnTrustCheck.BindStatic(&UWSocialInternal::CheckPlayerTrust);

	UE_LOG(LogUWSocial, Log, TEXT("UWSocial module started (trust-gated spawning bound)"));
}

void FUWSocialModule::ShutdownModule()
{
	// Unbind the delegate on shutdown
	AUWPrimitive::OnTrustCheck.Unbind();

	UE_LOG(LogUWSocial, Log, TEXT("UWSocial module shutdown"));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUWSocialModule, UWSocial)
