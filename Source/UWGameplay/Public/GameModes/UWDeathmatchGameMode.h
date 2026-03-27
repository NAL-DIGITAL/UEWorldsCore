// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "UWDeathmatchGameMode.generated.h"

/**
 * Deathmatch mode type
 */
UENUM(BlueprintType)
enum class EUWDeathmatchType : uint8
{
	/** Free-for-all */
	FFA,
	/** Team deathmatch */
	Team
};

/**
 * UWDeathmatchGameMode - Classic deathmatch game mode.
 * Supports FFA and Team variants.
 */
UCLASS()
class UWGAMEPLAY_API AUWDeathmatchGameMode : public AUWGameModeBase
{
	GENERATED_BODY()

public:
	AUWDeathmatchGameMode();

	// ========== Configuration ==========

	/** Deathmatch type */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Deathmatch")
	EUWDeathmatchType DeathmatchType = EUWDeathmatchType::FFA;

	/** Kill limit (0 = no limit) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Deathmatch")
	int32 KillLimit = 25;

	/** Time limit in seconds (0 = no limit) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Deathmatch")
	float TimeLimit = 600.0f; // 10 minutes

	/** Enable multi-kill announcements? */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Deathmatch")
	bool bEnableMultiKills = true;

	/** Time window for multi-kill (seconds) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Deathmatch", meta = (EditCondition = "bEnableMultiKills"))
	float MultiKillWindow = 4.0f;

	// ========== Events ==========

	/** Called on multi-kill */
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWMultiKillDelegate, AUWPlayerState*, Killer, int32, KillCount);
	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWMultiKillDelegate OnMultiKill;

	/** Called on kill streak */
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWKillStreakDelegate, AUWPlayerState*, Player, int32, StreakCount);
	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWKillStreakDelegate OnKillStreak;

	/** Called when kill streak is ended */
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWStreakEndedDelegate, AUWPlayerState*, Victim, AUWPlayerState*, Ender, int32, StreakEnded);
	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWStreakEndedDelegate OnStreakEnded;

protected:
	virtual void BeginPlay() override;
	virtual void InitGameState() override;
	virtual void OnGameEvent(const FUWScoreEventData& Event) override;

	/** Track multi-kills */
	void TrackMultiKill(AController* Killer);

	/** Check for streak announcements */
	void CheckStreakAnnouncement(AUWPlayerState* Killer, AUWPlayerState* Victim);

	/** Remove stale (disconnected) entries from MultiKillTracker */
	void CleanupStaleMultiKillEntries();

	virtual void Logout(AController* Exiting) override;
	virtual void EndMatch() override;

private:
	/** Multi-kill tracking: Player -> (Last kill time, Kill count) */
	TMap<TWeakObjectPtr<AController>, TPair<float, int32>> MultiKillTracker;
};
