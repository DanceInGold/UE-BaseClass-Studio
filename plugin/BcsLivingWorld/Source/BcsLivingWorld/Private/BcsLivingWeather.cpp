// The weather as a system: which weather it is, how strong and how fast it changes. It only counts, what one sees are the clouds, the air and the sea
#include "BcsLivingWeather.h"

#include "BcsLivingSea.h"
#include "BcsLivingSky.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "LivingSettingTexts.h"

namespace BcsLivingWeatherParts
{
	const UBcsLivingWeather::FWeatherName Names[] = {
		{ EBcsLivingWeather::Auto, TEXT("Auto"), TEXT("Automatisch") },
		{ EBcsLivingWeather::Clear, TEXT("Clear"), TEXT("Klar") },
		{ EBcsLivingWeather::Fair, TEXT("Fair"), TEXT("Heiter") },
		{ EBcsLivingWeather::Cloudy, TEXT("Cloudy"), TEXT("Wolkig") },
		{ EBcsLivingWeather::Overcast, TEXT("Overcast"), TEXT("Bedeckt") },
		{ EBcsLivingWeather::Drizzle, TEXT("Drizzle"), TEXT("Niesel") },
		{ EBcsLivingWeather::Rain, TEXT("Rain"), TEXT("Regen") },
		{ EBcsLivingWeather::Thunder, TEXT("Thunder"), TEXT("Gewitter") },
		{ EBcsLivingWeather::Storm, TEXT("Storm"), TEXT("Sturm") },
		{ EBcsLivingWeather::Fog, TEXT("Fog"), TEXT("Nebel") },
		{ EBcsLivingWeather::Snow, TEXT("Snow"), TEXT("Schnee") },
		{ EBcsLivingWeather::Dust, TEXT("Dust"), TEXT("Staub") },
	};
}

TConstArrayView<UBcsLivingWeather::FWeatherName> UBcsLivingWeather::GetWeatherNames()
{
	return MakeArrayView(BcsLivingWeatherParts::Names);
}

void UBcsLivingWeather::FindTarget()
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	if (!Living || !IsSystemOn())
	{
		// Calm and friendly, so that sea and clouds still have something to follow
		WeatherTarget = WeatherAsIs = BcsLiving::FWeather();
		return;
	}
	const UBcsLivingSky* Sky = Living->GetSkySystem();
	const BcsLiving::FWeather Own = BcsLiving::ComputeWeather(Sky->GetUnixTime(), Living->GetShipLatitude(), Living->GetShipLongitude(), Sky->GetSky().SolarHour);
	const auto Preset = [&Own](EBcsLivingWeather Mode)
	{
		return Mode == EBcsLivingWeather::Auto ? Own : BcsLiving::PresetWeather(static_cast<BcsLiving::EWeatherPreset>(Mode), Own);
	};
	BcsLiving::FWeather Wanted = Preset(WeatherMode);
	// The lowest priority first, so that the highest one has the last word
	TArray<FNamedOverride> Sorted = Overrides;
	Sorted.StableSort([](const FNamedOverride& A, const FNamedOverride& B) { return A.Values.Priority < B.Values.Priority; });
	for (const FNamedOverride& Override : Sorted)
	{
		Wanted = BcsLiving::MixWeather(Wanted, Preset(Override.Values.Weather), FMath::Clamp(Override.Values.Weight, 0.0, 1.0));
	}
	BcsLiving::FWeatherScale Scale;
	Scale.Clouds = CloudBias;
	Scale.Rain = RainAmount;
	Scale.Wind = WindAmount;
	Scale.Fog = FogAmount;
	Scale.Thunder = ThunderAmount;
	WeatherAsIs = Wanted;
	WeatherTarget = BcsLiving::ScaleWeather(Wanted, Scale);
}

void UBcsLivingWeather::StartWeather()
{
	SkipBlend();
}

void UBcsLivingWeather::SkipBlend()
{
	FindTarget();
	Weather = WeatherTarget;
}

void UBcsLivingWeather::ApplySwitch()
{
	NextWeather = 0.0;
}

void UBcsLivingWeather::ForgetPlace()
{
	NextWeather = 0.0;
}

void UBcsLivingWeather::SetWeather(EBcsLivingWeather NewWeather)
{
	WeatherMode = NewWeather;
	NextWeather = 0.0;
}

void UBcsLivingWeather::RestoreWeather(EBcsLivingWeather Mode, double NewWetness, double NewSnowCover)
{
	WeatherMode = Mode;
	SkipBlend();
	Wetness = FMath::Clamp(NewWetness, 0.0, 1.0);
	SnowCover = FMath::Clamp(NewSnowCover, 0.0, 1.0);
}

void UBcsLivingWeather::SetWeatherOverride(FName Source, const FBcsWeatherOverride& Override)
{
	NextWeather = 0.0;
	for (FNamedOverride& Known : Overrides)
	{
		if (Known.Source == Source)
		{
			Known.Values = Override;
			return;
		}
	}
	FNamedOverride& Added = Overrides.AddDefaulted_GetRef();
	Added.Source = Source;
	Added.Values = Override;
}

void UBcsLivingWeather::ClearWeatherOverride(FName Source)
{
	NextWeather = 0.0;
	Overrides.RemoveAll([Source](const FNamedOverride& Known) { return Known.Source == Source; });
}

FBcsLivingWeatherState UBcsLivingWeather::GetWeatherState() const
{
	FBcsLivingWeatherState State;
	State.Clouds = static_cast<float>(Weather.Clouds);
	State.Rain = static_cast<float>(Weather.Rain);
	State.Snow = static_cast<float>(Weather.Snow);
	State.Fog = static_cast<float>(Weather.Fog);
	State.Thunder = static_cast<float>(Weather.Thunder);
	State.WindSpeed = static_cast<float>(Weather.Wind);
	State.WindDirection = FVector(FMath::Cos(Weather.WindDirection), FMath::Sin(Weather.WindDirection), 0.0);
	State.Temperature = static_cast<float>(Weather.Temperature);
	State.WaveHeight = static_cast<float>(GetLivingWorld() ? GetLivingWorld()->GetSea()->GetWaveHeight() : 0.0);
	return State;
}

void UBcsLivingWeather::UpdateWeather(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextWeather)
	{
		NextWeather = Now + 1.0;
		FindTarget();
	}
	Weather = BcsLiving::MixWeather(Weather, WeatherTarget, 1.0 - FMath::Exp(-DeltaSeconds / FMath::Max(WeatherBlendTime * 0.4, 0.05)));
	Wetness = FMath::Clamp(Wetness + DeltaSeconds * (Weather.Rain > 0.05 ? 0.06 * Weather.Rain : -0.008), 0.0, 1.0);
	SnowCover = FMath::Clamp(SnowCover + DeltaSeconds * (Weather.Snow > 0.05 ? 0.03 * Weather.Snow : Weather.Temperature > 1.0 ? -0.02 : 0.0), 0.0, 1.0);
}

TConstArrayView<FBcsLivingSetting> UBcsLivingWeather::GetSettings() const
{
	return MakeArrayView(BcsLivingSettings::Weather);
}

FString UBcsLivingWeather::GetSystemLabel() const
{
	return TEXT("Wetter");
}

double UBcsLivingWeather::GetNumber(const FString& Name) const
{
	// What the weather brings before the values change it. Rain that somebody has set to 0 is no missing rain
	if (Name == TEXT("Wet"))
	{
		return FMath::Max(WeatherAsIs.Rain, WeatherAsIs.Snow);
	}
	if (Name == TEXT("Misty"))
	{
		return WeatherAsIs.Fog;
	}
	if (Name == TEXT("Stormy"))
	{
		return WeatherAsIs.Thunder;
	}
	return Super::GetNumber(Name);
}

TArray<FString> UBcsLivingWeather::GetSystemLines() const
{
	TArray<FString> Lines;
	const TCHAR* Label = TEXT("");
	for (const FWeatherName& Entry : GetWeatherNames())
	{
		if (Entry.Weather == WeatherMode)
		{
			Label = Entry.Label;
		}
	}
	Lines.Add(FString::Printf(TEXT("%s  Wind %.0f m/s  %.0f \u00B0C"), Label, Weather.Wind, Weather.Temperature));
	Lines.Add(FString::Printf(TEXT("Wolken %.0f %%  Regen %.0f %%  Nebel %.0f %%  Gewitter %.0f %%"), Weather.Clouds * 100.0, FMath::Max(Weather.Rain, Weather.Snow) * 100.0, Weather.Fog * 100.0, Weather.Thunder * 100.0));
	for (const FNamedOverride& Override : Overrides)
	{
		Lines.Add(FString::Printf(TEXT("Vorgabe von %s: Gewicht %.2f, Vorrang %d"), *Override.Source.ToString(), Override.Values.Weight, Override.Values.Priority));
	}
	return Lines;
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarWeatherDebug(
	TEXT("bcs.Weather.Debug"),
	0,
	TEXT("1 = show the state of the system and its hints on the screen."));

/** Runs an action on this system of the living world whose name contains the last argument. */
static void ForWeather(const TArray<FString>& Args, int32 FilterIndex, UWorld* World, TFunctionRef<void(UBcsLivingWeather&)> Action)
{
	ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
	if (!Actor || (Args.IsValidIndex(FilterIndex) && !Actor->GetName().Contains(Args[FilterIndex])))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
		return;
	}
	Action(*Actor->GetWeatherSystem());
}

static FAutoConsoleCommandWithWorldAndArgs WeatherEnableCommand(TEXT("bcs.Weather.Enable"), TEXT("Switches only this system: <0|1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForWeather(Args, 1, World, [&Args](UBcsLivingWeather& System)
		{
			System.SetSystemOn(Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !System.bSystemOn);
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs WeatherSetCommand(TEXT("bcs.Weather.Set"), TEXT("Sets a value by its name, without a name lists them all: <Name> <number> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForWeather(Args, 2, World, [&Args](UBcsLivingWeather& System)
		{
			if (Args.Num() > 1 && !System.SetNumber(Args[0], FCString::Atod(*Args[1])))
			{
				UE_LOG(LogBcsLivingWorld, Warning, TEXT("There is no value %s."), *Args[0]);
			}
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs WeatherListCommand(TEXT("bcs.Weather.List"), TEXT("Writes the state of the system, its values and why they may have no effect to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForWeather(Args, 0, World, [](UBcsLivingWeather& System) { System.LogSystem(); });
	}));

/** The kind of weather by its English or German name. */
static bool FindWeatherKind(const TArray<FString>& Args, int32 Index, EBcsLivingWeather& OutWeather)
{
	for (const UBcsLivingWeather::FWeatherName& Entry : UBcsLivingWeather::GetWeatherNames())
	{
		if (Args.IsValidIndex(Index) && (Args[Index].Equals(Entry.Name, ESearchCase::IgnoreCase) || Args[Index].Equals(Entry.Label, ESearchCase::IgnoreCase)))
		{
			OutWeather = Entry.Weather;
			return true;
		}
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Auto, Clear, Fair, Cloudy, Overcast, Drizzle, Rain, Thunder, Storm, Fog, Snow or Dust"));
	return false;
}

static FAutoConsoleCommandWithWorldAndArgs WeatherKindCommand(TEXT("bcs.Weather.Kind"), TEXT("Auto, Clear, Fair, Cloudy, Overcast, Drizzle, Rain, Thunder, Storm, Fog, Snow or Dust [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForWeather(Args, 1, World, [&Args](UBcsLivingWeather& System)
		{
			EBcsLivingWeather Kind = EBcsLivingWeather::Auto;
			if (FindWeatherKind(Args, 0, Kind))
			{
				System.SetWeather(Kind);
			}
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs WeatherOverrideCommand(TEXT("bcs.Weather.Override"), TEXT("Tries a zone with other weather: <0-1> weight and the kind. Without arguments it ends [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForWeather(Args, 2, World, [&Args](UBcsLivingWeather& System)
		{
			const FName Source(TEXT("Console"));
			EBcsLivingWeather Kind = EBcsLivingWeather::Auto;
			if (Args.Num() < 2)
			{
				System.ClearWeatherOverride(Source);
			}
			else if (FindWeatherKind(Args, 1, Kind))
			{
				FBcsWeatherOverride Override;
				Override.Weight = FMath::Clamp(FCString::Atod(*Args[0]), 0.0, 1.0);
				Override.Priority = 1000;
				Override.Weather = Kind;
				System.SetWeatherOverride(Source, Override);
			}
			System.LogSystem();
		});
	}));
#endif

void UBcsLivingWeather::DrawWeatherDebug() const
{
#if !UE_BUILD_SHIPPING
	if (CVarWeatherDebug.GetValueOnGameThread() == 0 || !GEngine)
	{
		return;
	}
	int32 Key = 7620;
	for (const TArray<FString>& Lines : { GetSystemLines(), GetHints() })
	{
		for (const FString& Line : Lines)
		{
			GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(150, 215, 255), Line);
		}
	}
#endif
}
