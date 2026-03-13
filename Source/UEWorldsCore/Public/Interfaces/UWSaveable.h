// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "UObject/Interface.h"
#include "UWSaveable.generated.h"

USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWActorSaveData
{
	GENERATED_BODY()

	UPROPERTY()
	FName SaveID;

	UPROPERTY()
	TSubclassOf<AActor> ActorClass;

	UPROPERTY()
	FTransform Transform;

	UPROPERTY()
	TArray<uint8> SerializedData;
};

UINTERFACE(BlueprintType, MinimalAPI)
class UUWSaveable : public UInterface { GENERATED_BODY() };

class UEWORLDSCORE_API IUWSaveable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Save")
	void WriteSaveData(FUWActorSaveData& OutData);
	virtual void WriteSaveData_Implementation(FUWActorSaveData& OutData) {}

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Save")
	void ReadSaveData(const FUWActorSaveData& InData);
	virtual void ReadSaveData_Implementation(const FUWActorSaveData& InData) {}

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Save")
	FName GetSaveID() const;
	virtual FName GetSaveID_Implementation() const { return NAME_None; }
};
