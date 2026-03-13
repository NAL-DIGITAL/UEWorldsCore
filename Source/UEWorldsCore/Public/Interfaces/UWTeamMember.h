// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "UObject/Interface.h"
#include "UWTeamMember.generated.h"

UINTERFACE(BlueprintType, MinimalAPI)
class UUWTeamMember : public UInterface { GENERATED_BODY() };

class UEWORLDSCORE_API IUWTeamMember
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Team")
	int32 GetTeamId() const;
	virtual int32 GetTeamId_Implementation() const { return 0; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Team")
	void SetTeamId(int32 NewTeamId);
	virtual void SetTeamId_Implementation(int32 NewTeamId) {}

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Team")
	bool IsFriendly(const AActor* OtherActor) const;
	virtual bool IsFriendly_Implementation(const AActor* OtherActor) const;
};
