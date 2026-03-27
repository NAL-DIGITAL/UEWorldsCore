// Copyright NALWorlds Team. All Rights Reserved.

#include "Agent/UWAgentControlSubsystem.h"
#include "Agent/UWAgentTypes.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "EngineUtils.h"

// Forward-declare — no hard module dependency
class AUWDayNightCycle;
class UUWWeatherSubsystem;

// ============================================================================
// Helpers
// ============================================================================

namespace AgentEnvironmentHelpers
{

static FString JsonToString(const TSharedRef<FJsonObject>& Json)
{
	FString Output;
	auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Output);
	FJsonSerializer::Serialize(Json, Writer);
	return Output;
}

static AActor* FindDayNightCycle(UWorld* World)
{
	static UClass* DNCClass = nullptr;
	if (!DNCClass)
	{
		DNCClass = FindObject<UClass>(nullptr, TEXT("/Script/UWEnvironment.UWDayNightCycle"));
	}
	if (!DNCClass) return nullptr;

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->IsA(DNCClass))
		{
			return *It;
		}
	}
	return nullptr;
}

static UObject* FindWeatherSubsystem(UWorld* World)
{
	static UClass* WeatherClass = nullptr;
	if (!WeatherClass)
	{
		WeatherClass = FindObject<UClass>(nullptr, TEXT("/Script/UWEnvironment.UWWeatherSubsystem"));
	}
	if (!WeatherClass) return nullptr;

	// UTickableWorldSubsystem — use GetSubsystemBase
	return World->GetSubsystemBase(WeatherClass);
}

// Map weather string to EUWWeatherType enum value
static int32 WeatherStringToEnum(const FString& WeatherStr)
{
	FString Lower = WeatherStr.ToLower();
	if (Lower == TEXT("clear"))      return 0;
	if (Lower == TEXT("cloudy"))     return 1;
	if (Lower == TEXT("rain"))       return 2;
	if (Lower == TEXT("heavyrain"))  return 3;
	if (Lower == TEXT("snow"))       return 4;
	if (Lower == TEXT("fog"))        return 5;
	if (Lower == TEXT("storm"))      return 6;
	if (Lower == TEXT("sandstorm"))  return 7;
	return -1;
}

static const TCHAR* WeatherEnumToString(uint8 Val)
{
	static const TCHAR* Names[] = {
		TEXT("Clear"), TEXT("Cloudy"), TEXT("Rain"), TEXT("HeavyRain"),
		TEXT("Snow"), TEXT("Fog"), TEXT("Storm"), TEXT("Sandstorm")
	};
	return (Val < UE_ARRAY_COUNT(Names)) ? Names[Val] : TEXT("Unknown");
}

} // namespace AgentEnvironmentHelpers

// ============================================================================
// UUWAgentControlSubsystem::RegisterEnvironmentCommands
// ============================================================================

void UUWAgentControlSubsystem::RegisterEnvironmentCommands()
{
	using namespace AgentEnvironmentHelpers;

	// ---- env.set_time_of_day ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("env.set_time_of_day");
		Schema.Category = TEXT("environment");
		Schema.Description = TEXT("Set the world time of day (0-24 hour format, converted to 0-1 internally)");
		Schema.Params.Add({TEXT("hour"), TEXT("float"), TEXT("Hour in 0-24 format (6=dawn, 12=noon, 18=dusk, 0=midnight)"), true, TEXT("")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			if (!Params.Has(TEXT("hour")))
			{
				return FUWAgentResult::Fail(TEXT("hour is required"));
			}

			float Hour = Params.GetFloat(TEXT("hour"));
			if (Hour < 0.0f || Hour > 24.0f)
			{
				return FUWAgentResult::Fail(TEXT("hour must be between 0 and 24"));
			}

			// Convert 0-24 hour to 0-1 time of day
			float NormalizedTime = FMath::Fmod(Hour, 24.0f) / 24.0f;

			AActor* DNC = FindDayNightCycle(World);
			if (!DNC)
			{
				return FUWAgentResult::Fail(TEXT("No UWDayNightCycle actor found in world"));
			}

			// Call SetTimeOfDay(float)
			UFunction* SetTimeFunc = DNC->GetClass()->FindFunctionByName(TEXT("SetTimeOfDay"));
			if (!SetTimeFunc)
			{
				return FUWAgentResult::Fail(TEXT("SetTimeOfDay function not found on DayNightCycle"));
			}

			struct FSetTimeParams
			{
				float Time;
			};
			FSetTimeParams CallParams;
			CallParams.Time = NormalizedTime;

			DNC->ProcessEvent(SetTimeFunc, &CallParams);

			return FUWAgentResult::Ok(FString::Printf(TEXT("Time of day set to %.1f (%.2f normalized)"), Hour, NormalizedTime));
		});
	}

	// ---- env.set_weather ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("env.set_weather");
		Schema.Category = TEXT("environment");
		Schema.Description = TEXT("Change the weather type");
		Schema.Params.Add({TEXT("weather"), TEXT("string"), TEXT("Weather type: clear, cloudy, rain, heavyrain, snow, fog, storm, sandstorm"), true, TEXT("")});
		Schema.Params.Add({TEXT("intensity"), TEXT("float"), TEXT("Weather intensity 0-1"), false, TEXT("1.0")});
		Schema.Params.Add({TEXT("transition_time"), TEXT("float"), TEXT("Transition duration in seconds (-1 = use default)"), false, TEXT("-1")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString WeatherStr = Params.Get(TEXT("weather"));
			if (WeatherStr.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("weather is required"));
			}

			int32 WeatherEnum = WeatherStringToEnum(WeatherStr);
			if (WeatherEnum < 0)
			{
				return FUWAgentResult::Fail(FString::Printf(
					TEXT("Unknown weather type '%s'. Valid: clear, cloudy, rain, heavyrain, snow, fog, storm, sandstorm"),
					*WeatherStr));
			}

			float Intensity = Params.GetFloat(TEXT("intensity"), 1.0f);
			float TransitionTime = Params.GetFloat(TEXT("transition_time"), -1.0f);

			UObject* WeatherSub = FindWeatherSubsystem(World);
			if (!WeatherSub)
			{
				return FUWAgentResult::Fail(TEXT("UWWeatherSubsystem not found"));
			}

			// Call SetWeather(EUWWeatherType, float, float)
			UFunction* SetWeatherFunc = WeatherSub->GetClass()->FindFunctionByName(TEXT("SetWeather"));
			if (!SetWeatherFunc)
			{
				return FUWAgentResult::Fail(TEXT("SetWeather function not found"));
			}

			struct FSetWeatherParams
			{
				uint8 NewWeather;
				float InIntensity;
				float InTransitionTime;
			};
			FSetWeatherParams CallParams;
			CallParams.NewWeather = static_cast<uint8>(WeatherEnum);
			CallParams.InIntensity = FMath::Clamp(Intensity, 0.0f, 1.0f);
			CallParams.InTransitionTime = TransitionTime;

			WeatherSub->ProcessEvent(SetWeatherFunc, &CallParams);

			return FUWAgentResult::Ok(FString::Printf(
				TEXT("Weather set to %s (intensity=%.1f, transition=%.1fs)"),
				WeatherEnumToString(CallParams.NewWeather), CallParams.InIntensity, TransitionTime));
		});
	}

	// ---- env.get_conditions ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("env.get_conditions");
		Schema.Category = TEXT("environment");
		Schema.Description = TEXT("Get current environment conditions (time, weather, temperature, wind) as JSON");

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			auto Json = MakeShared<FJsonObject>();

			// Day/Night Cycle
			AActor* DNC = FindDayNightCycle(World);
			if (DNC)
			{
				// Read CurrentTimeOfDay
				if (FFloatProperty* TimeProp = CastField<FFloatProperty>(DNC->GetClass()->FindPropertyByName(TEXT("CurrentTimeOfDay"))))
				{
					float TimeNorm = TimeProp->GetPropertyValue(TimeProp->ContainerPtrToValuePtr<void>(DNC));
					Json->SetNumberField(TEXT("timeOfDay"), TimeNorm);
					Json->SetNumberField(TEXT("hourOfDay"), TimeNorm * 24.0f);
				}

				// GetFormattedTime
				UFunction* FmtFunc = DNC->GetClass()->FindFunctionByName(TEXT("GetFormattedTime"));
				if (FmtFunc)
				{
					struct FFmtParams { FString ReturnValue; };
					FFmtParams FmtResult;
					DNC->ProcessEvent(FmtFunc, &FmtResult);
					Json->SetStringField(TEXT("formattedTime"), FmtResult.ReturnValue);
				}

				// IsNight
				UFunction* IsNightFunc = DNC->GetClass()->FindFunctionByName(TEXT("IsNight"));
				if (IsNightFunc)
				{
					struct FIsNightParams { bool ReturnValue; };
					FIsNightParams NightResult;
					NightResult.ReturnValue = false;
					DNC->ProcessEvent(IsNightFunc, &NightResult);
					Json->SetBoolField(TEXT("isNight"), NightResult.ReturnValue);
				}

				// IsDay
				UFunction* IsDayFunc = DNC->GetClass()->FindFunctionByName(TEXT("IsDay"));
				if (IsDayFunc)
				{
					struct FIsDayParams { bool ReturnValue; };
					FIsDayParams DayResult;
					DayResult.ReturnValue = false;
					DNC->ProcessEvent(IsDayFunc, &DayResult);
					Json->SetBoolField(TEXT("isDay"), DayResult.ReturnValue);
				}

				// Read DayLengthMinutes
				if (FFloatProperty* DayLenProp = CastField<FFloatProperty>(DNC->GetClass()->FindPropertyByName(TEXT("DayLengthMinutes"))))
				{
					Json->SetNumberField(TEXT("dayLengthMinutes"),
						DayLenProp->GetPropertyValue(DayLenProp->ContainerPtrToValuePtr<void>(DNC)));
				}

				// Read bPauseCycle
				if (FBoolProperty* PauseProp = CastField<FBoolProperty>(DNC->GetClass()->FindPropertyByName(TEXT("bPauseCycle"))))
				{
					Json->SetBoolField(TEXT("cyclePaused"),
						PauseProp->GetPropertyValue(PauseProp->ContainerPtrToValuePtr<void>(DNC)));
				}
			}
			else
			{
				Json->SetStringField(TEXT("timeOfDay"), TEXT("N/A (no DayNightCycle)"));
			}

			// Weather
			UObject* WeatherSub = FindWeatherSubsystem(World);
			if (WeatherSub)
			{
				UClass* WClass = WeatherSub->GetClass();

				// CurrentWeather
				if (FByteProperty* WeatherProp = CastField<FByteProperty>(WClass->FindPropertyByName(TEXT("CurrentWeather"))))
				{
					uint8 WeatherVal = WeatherProp->GetPropertyValue(WeatherProp->ContainerPtrToValuePtr<void>(WeatherSub));
					Json->SetStringField(TEXT("weather"), WeatherEnumToString(WeatherVal));
				}
				// Also check for FEnumProperty (UE can use either for UENUM in C++)
				else if (FEnumProperty* EnumProp = CastField<FEnumProperty>(WClass->FindPropertyByName(TEXT("CurrentWeather"))))
				{
					FNumericProperty* UnderlyingProp = EnumProp->GetUnderlyingProperty();
					uint8 WeatherVal = 0;
					UnderlyingProp->GetValue_InContainer(WeatherSub, &WeatherVal);
					Json->SetStringField(TEXT("weather"), WeatherEnumToString(WeatherVal));
				}

				// WeatherIntensity
				if (FFloatProperty* IntProp = CastField<FFloatProperty>(WClass->FindPropertyByName(TEXT("WeatherIntensity"))))
				{
					Json->SetNumberField(TEXT("weatherIntensity"),
						IntProp->GetPropertyValue(IntProp->ContainerPtrToValuePtr<void>(WeatherSub)));
				}

				// Temperature
				if (FFloatProperty* TempProp = CastField<FFloatProperty>(WClass->FindPropertyByName(TEXT("Temperature"))))
				{
					Json->SetNumberField(TEXT("temperature"),
						TempProp->GetPropertyValue(TempProp->ContainerPtrToValuePtr<void>(WeatherSub)));
				}

				// WindSpeed
				if (FFloatProperty* WindProp = CastField<FFloatProperty>(WClass->FindPropertyByName(TEXT("WindSpeed"))))
				{
					Json->SetNumberField(TEXT("windSpeed"),
						WindProp->GetPropertyValue(WindProp->ContainerPtrToValuePtr<void>(WeatherSub)));
				}

				// WindDirection
				if (FStructProperty* WindDirProp = CastField<FStructProperty>(WClass->FindPropertyByName(TEXT("WindDirection"))))
				{
					const FVector* WindDir = WindDirProp->ContainerPtrToValuePtr<FVector>(WeatherSub);
					if (WindDir)
					{
						auto WindJson = MakeShared<FJsonObject>();
						WindJson->SetNumberField(TEXT("x"), WindDir->X);
						WindJson->SetNumberField(TEXT("y"), WindDir->Y);
						WindJson->SetNumberField(TEXT("z"), WindDir->Z);
						Json->SetObjectField(TEXT("windDirection"), WindJson);
					}
				}
			}
			else
			{
				Json->SetStringField(TEXT("weather"), TEXT("N/A (no WeatherSubsystem)"));
			}

			// World time
			Json->SetNumberField(TEXT("worldTimeSeconds"), World->GetTimeSeconds());

			return FUWAgentResult::Ok(TEXT("Environment conditions retrieved"), JsonToString(Json));
		});
	}

	// ---- env.spawn_npc ----
	{
		FUWAgentCommandSchema Schema;
		Schema.Name = TEXT("env.spawn_npc");
		Schema.Category = TEXT("environment");
		Schema.Description = TEXT("Spawn an AI character at a location");
		Schema.Params.Add({TEXT("class_path"), TEXT("string"), TEXT("Full class path of the NPC to spawn (e.g. /Script/UWAI.UWNPCCharacter)"), true, TEXT("")});
		Schema.Params.Add({TEXT("x"), TEXT("float"), TEXT("X location"), true, TEXT("0")});
		Schema.Params.Add({TEXT("y"), TEXT("float"), TEXT("Y location"), true, TEXT("0")});
		Schema.Params.Add({TEXT("z"), TEXT("float"), TEXT("Z location"), true, TEXT("0")});
		Schema.Params.Add({TEXT("yaw"), TEXT("float"), TEXT("Rotation yaw in degrees"), false, TEXT("0")});

		RegisterCommand(Schema, [](UWorld* World, const FUWAgentParams& Params) -> FUWAgentResult
		{
			FString ClassPath = Params.Get(TEXT("class_path"));
			if (ClassPath.IsEmpty())
			{
				return FUWAgentResult::Fail(TEXT("class_path is required"));
			}

			// Resolve the class
			UClass* NPCClass = FindObject<UClass>(nullptr, *ClassPath);
			if (!NPCClass)
			{
				NPCClass = LoadObject<UClass>(nullptr, *ClassPath);
			}
			if (!NPCClass)
			{
				// Try with _C suffix for Blueprint classes
				FString BPPath = ClassPath;
				if (!BPPath.EndsWith(TEXT("_C")))
				{
					BPPath += TEXT("_C");
				}
				NPCClass = LoadObject<UClass>(nullptr, *BPPath);
			}
			if (!NPCClass)
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Class '%s' not found"), *ClassPath));
			}

			if (!NPCClass->IsChildOf(APawn::StaticClass()))
			{
				return FUWAgentResult::Fail(FString::Printf(TEXT("Class '%s' is not a Pawn subclass"), *ClassPath));
			}

			float X = Params.GetFloat(TEXT("x"), 0.0f);
			float Y = Params.GetFloat(TEXT("y"), 0.0f);
			float Z = Params.GetFloat(TEXT("z"), 0.0f);
			float Yaw = Params.GetFloat(TEXT("yaw"), 0.0f);

			FTransform SpawnTransform(FRotator(0.0f, Yaw, 0.0f), FVector(X, Y, Z));

			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

			AActor* SpawnedActor = World->SpawnActor(NPCClass, &SpawnTransform, SpawnParams);
			if (!SpawnedActor)
			{
				return FUWAgentResult::Fail(TEXT("SpawnActor returned null (spawn blocked or class invalid)"));
			}

			// Try to spawn a default AI controller if none is set
			APawn* SpawnedPawn = Cast<APawn>(SpawnedActor);
			if (SpawnedPawn && !SpawnedPawn->GetController())
			{
				SpawnedPawn->SpawnDefaultController();
			}

			// Build result
			auto Json = MakeShared<FJsonObject>();
			Json->SetStringField(TEXT("actorId"), SpawnedActor->GetName());
			Json->SetStringField(TEXT("class"), NPCClass->GetName());
			auto LocJson = MakeShared<FJsonObject>();
			FVector ActualLoc = SpawnedActor->GetActorLocation();
			LocJson->SetNumberField(TEXT("x"), ActualLoc.X);
			LocJson->SetNumberField(TEXT("y"), ActualLoc.Y);
			LocJson->SetNumberField(TEXT("z"), ActualLoc.Z);
			Json->SetObjectField(TEXT("location"), LocJson);

			return FUWAgentResult::Ok(
				FString::Printf(TEXT("Spawned NPC '%s' at (%.0f, %.0f, %.0f)"), *SpawnedActor->GetName(), ActualLoc.X, ActualLoc.Y, ActualLoc.Z),
				JsonToString(Json));
		});
	}
}
