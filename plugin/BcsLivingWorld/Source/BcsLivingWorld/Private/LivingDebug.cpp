// Test panel, console commands and log. Open the panel with F10 or bcs.LivingWorld.Menu
#include "BcsLivingWorldActor.h"

#include "BcsLivingSea.h"
#include "BcsLivingWorldLog.h"
#include "Components/InputComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/DateTime.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace BcsLivingDebug
{
	struct FWeatherName
	{
		EBcsLivingWeather Weather;
		const TCHAR* Name;
		const TCHAR* Label;
	};
	const FWeatherName WeatherNames[] = {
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

	const ABcsLivingWorldActor::FRegion Regions[] = {
		{ TEXT("Cuxhaven"), TEXT("Cuxhaven"), 53.895, 8.69 },
		{ TEXT("Dover"), TEXT("Dover"), 51.10, 1.36 },
		{ TEXT("Bergen"), TEXT("Bergen"), 60.40, 5.27 },
		{ TEXT("Reykjavik"), TEXT("Reykjav\u00EDk"), 64.17, -21.94 },
		{ TEXT("Greenland"), TEXT("Gr\u00F6nland"), 69.20, -51.20 },
		{ TEXT("Portofino"), TEXT("Portofino"), 44.29, 9.21 },
		{ TEXT("Santorini"), TEXT("Santorin"), 36.437, 25.39 },
		{ TEXT("Istanbul"), TEXT("Istanbul"), 41.02, 28.99 },
		{ TEXT("Muscat"), TEXT("Maskat"), 23.65, 58.58 },
		{ TEXT("Kobe"), TEXT("Kobe"), 34.638, 135.178 },
		{ TEXT("HongKong"), TEXT("Hongkong"), 22.2945, 114.156 },
		{ TEXT("Phuket"), TEXT("Phuket"), 7.80, 98.27 },
		{ TEXT("BoraBora"), TEXT("Bora Bora"), -16.49, -151.78 },
		{ TEXT("NewYork"), TEXT("New York"), 40.66, -74.05 },
		{ TEXT("SanFrancisco"), TEXT("San Francisco"), 37.83, -122.44 },
		{ TEXT("Rio"), TEXT("Rio de Janeiro"), -22.945, -43.14 },
		{ TEXT("CapeTown"), TEXT("Kapstadt"), -33.88, 18.42 },
		{ TEXT("CapeHorn"), TEXT("Kap Hoorn"), -56.00, -67.27 },
	};
}

TConstArrayView<ABcsLivingWorldActor::FRegion> ABcsLivingWorldActor::GetRegions()
{
	return MakeArrayView(BcsLivingDebug::Regions);
}

TArray<FString> ABcsLivingWorldActor::GetStatusLines() const
{
	TArray<FString> Lines;
	const FDateTime Date = FDateTime::FromUnixTimestamp(static_cast<int64>(UnixTime));
	const int32 Minutes = static_cast<int32>(Sky.SolarHour * 60.0);
	Lines.Add(FString::Printf(TEXT("%02d:%02d  %s  Sonne %.0f\u00B0  Mond %.0f %%"), Minutes / 60, Minutes % 60, *Date.ToString(TEXT("%d.%m.%Y")), Sky.SunHeight, Sky.MoonLight * 100.0));
	Lines.Add(FString::Printf(TEXT("%.3f\u00B0, %.3f\u00B0  %s"), ShipLatitude, ShipLongitude, ANSI_TO_TCHAR(BcsLiving::BiomeName(Biome))));
	Lines.Add(FString::Printf(TEXT("Wind %.0f m/s  Wellen %.1f m  %.0f \u00B0C"), Weather.Wind, Sea->GetWaveHeight(), Weather.Temperature));
	Lines.Add(FString::Printf(TEXT("Wolken %.0f %%  Regen %.0f %%  Nebel %.0f %%"), Weather.Clouds * 100.0, FMath::Max(Weather.Rain, Weather.Snow) * 100.0, Weather.Fog * 100.0));
	int32 Plants = 0;
	for (const TPair<TObjectKey<UProceduralMeshComponent>, FBcsForestPatch>& Pair : Forests)
	{
		Plants += Pair.Value.PlantCount;
	}
	int32 Houses = 0;
	int32 Built = 0;
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		if (Town->Result.IsValid() && Town->Stage == FBcsTown::EStage::Done)
		{
			++Built;
			Houses += Town->Result->Houses;
		}
	}
	Lines.Add(FString::Printf(TEXT("%d Pflanzen  %d von %d Orten  %d H\u00E4user"), Plants, Built, Towns.Num(), Houses));
	return Lines;
}

void ABcsLivingWorldActor::LogLivingWorld() const
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Living world: %s, world system %s, ship %s, quality %d"), bLivingEnabled ? TEXT("on") : TEXT("off"), *GetNameSafe(Link.Actor.Get()), *GetNameSafe(Ship.Get()), LivingQuality);
	for (const FString& Line : GetStatusLines())
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s"), *Line);
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("  Sea %s, open water upwind %.0f km. Clouds %s, sky %s, rain %s. Sun %.1f lux."), Sea->IsSeaVisible() ? TEXT("drawn") : TEXT("as in the level"), Sea->GetFetch(), CloudMaterial ? TEXT("ok") : TEXT("missing"), SkyDome ? TEXT("ok") : TEXT("missing"), RainMesh ? TEXT("ok") : TEXT("missing"), SunIntensity);
	double Ground = 0.0;
	double Shore = 0.0;
	if (Ship.IsValid() && ReadGround(ShipLocation, Ground, Shore))
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  Ground below the ship %.1f m, shore %.0f m away."), Ground / 100.0, Shore / 100.0);
	}
	else
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  Open sea below the ship."));
	}
	for (const UBcsLivingSystem* System : GetSystems())
	{
		System->LogSystem();
	}
	LogHull(false);
	LogNinja();
	LogWake();
	LogShipFoam();
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		static const TCHAR* const Stages[] = { TEXT("looks for the shore"), TEXT("reads the ground"), TEXT("plans"), TEXT("builds"), TEXT("done"), TEXT("waits for land") };
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s: %.0f people, %s, %s, %.1f km away"), *Town->Name, Town->Input.Population, ANSI_TO_TCHAR(BcsLiving::StyleName(Town->Input.Style)), Stages[static_cast<int32>(Town->Stage)], FVector::Dist2D(Town->Center, ShipLocation) / 100000.0);
	}
	if (MissingAssets.Num() > 0)
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("  %d models or materials are missing: %s"), MissingAssets.Num(), *FString::Join(MissingAssets, TEXT(", ")));
	}
#endif
}

void ABcsLivingWorldActor::LogCost()
{
#if !UE_BUILD_SHIPPING
	double Sum = 0.0;
	Costs.Sort([](const FPartCost& A, const FPartCost& B) { return A.Sum > B.Sum; });
	for (const FPartCost& Cost : Costs)
	{
		Sum += Cost.Sum;
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %-14s %7.3f ms, at most %7.3f ms"), Cost.Name, Cost.Sum * 1000.0 / FMath::Max(CostFrames, 1), Cost.Most * 1000.0);
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Living world: %.3f ms of the game thread on average of %d frames."), Sum * 1000.0 / FMath::Max(CostFrames, 1), CostFrames);
	Costs.Reset();
	CostFrames = 0;
#endif
}

bool ABcsLivingWorldActor::GoToRegion(const FString& Name)
{
	for (const FRegion& Region : GetRegions())
	{
		if (!Name.Equals(Region.Name, ESearchCase::IgnoreCase))
		{
			continue;
		}
		struct
		{
			double Latitude;
			double Longitude;
			bool bReturnValue;
		} Parameters = { Region.Latitude, Region.Longitude, false };
		AActor* Actor = Link.Actor.Get();
		UFunction* Move = Link.Move.Get();
		if (Actor && Move)
		{
			Actor->ProcessEvent(Move, &Parameters);
		}
		if (!Parameters.bReturnValue)
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("The world system did not move the ship to %s."), *Name);
			return false;
		}
		// The hour counts by the sun of the new place
		ShipLatitude = Region.Latitude;
		ShipLongitude = Region.Longitude;
		Sky = BcsLiving::ComputeSky(UnixTime, ShipLatitude, ShipLongitude);
		// Without waiting for the slow sea and weather of the old place
		ClearAnimals();
		Sea->ForgetPlace();
		NextWeather = NextTowns = NextForest = 0.0;
		NextBirds = GetWorld()->GetTimeSeconds() + 12.0;
		NextPod = GetWorld()->GetTimeSeconds() + 40.0;
		return true;
	}
	return false;
}

void ABcsLivingWorldActor::ToggleMenu()
{
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Menu.IsValid())
	{
		if (Viewport)
		{
			Viewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
		}
		Menu.Reset();
		if (Player)
		{
			Player->SetShowMouseCursor(false);
			Player->SetInputMode(FInputModeGameOnly());
		}
		return;
	}
	if (!Viewport)
	{
		return;
	}
	const TWeakObjectPtr<ABcsLivingWorldActor> Self(this);
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 10);
	const FSlateFontInfo Bold = FCoreStyle::GetDefaultFontStyle(FName(TEXT("Bold")), 11);
	const auto Heading = [&Bold](const TCHAR* Text)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(Bold).ColorAndOpacity(FLinearColor(0.75f, 0.86f, 1.f));
	};
	const auto Button = [&Font](const FString& Label, TFunction<void()> Action) -> TSharedRef<SWidget>
	{
		return SNew(SButton)
			.IsFocusable(false)
			.ContentPadding(FMargin(8.f, 3.f))
			.OnClicked_Lambda([Action]()
			{
				Action();
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(FText::FromString(Label)).Font(Font)
			];
	};
	const auto Row = []() { return SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4.0, 4.0)); };

	const TSharedRef<SWrapBox> Speeds = Row();
	struct FSpeed
	{
		const TCHAR* Label;
		double Value;
	};
	const FSpeed SpeedList[] = { { TEXT("Zeit anhalten"), 0.0 }, { TEXT("Echtzeit"), 1.0 }, { TEXT("40-fach"), 40.0 }, { TEXT("400-fach"), 400.0 }, { TEXT("2000-fach"), 2000.0 } };
	for (const FSpeed& Speed : SpeedList)
	{
		const double Value = Speed.Value;
		Speeds->AddSlot()[Button(Speed.Label, [Self, Value]() { if (Self.IsValid()) { Self->TimeSpeed = Value; } })];
	}
	const TSharedRef<SWrapBox> Weathers = Row();
	for (const BcsLivingDebug::FWeatherName& Entry : BcsLivingDebug::WeatherNames)
	{
		const EBcsLivingWeather Kind = Entry.Weather;
		Weathers->AddSlot()[Button(Entry.Label, [Self, Kind]() { if (Self.IsValid()) { Self->SetWeather(Kind); } })];
	}
	const TSharedRef<SWrapBox> Places = Row();
	for (const FRegion& Region : GetRegions())
	{
		const FString Name = Region.Name;
		Places->AddSlot()[Button(Region.Label, [Self, Name]() { if (Self.IsValid()) { Self->GoToRegion(Name); } })];
	}
	const TSharedRef<SWrapBox> Animals = Row();
	Animals->AddSlot()[Button(TEXT("V\u00F6gel"), [Self]() { if (Self.IsValid()) { Self->CallBirds(); } })];
	Animals->AddSlot()[Button(TEXT("Delfine"), [Self]() { if (Self.IsValid()) { Self->CallDolphins(); } })];
	Animals->AddSlot()[Button(TEXT("Wal"), [Self]() { if (Self.IsValid()) { Self->CallWhale(false); } })];
	Animals->AddSlot()[Button(TEXT("Wal mit Sprung"), [Self]() { if (Self.IsValid()) { Self->CallWhale(true); } })];
	Animals->AddSlot()[Button(TEXT("Blitz"), [Self]() { if (Self.IsValid()) { Self->Strike(); } })];
	const TSharedRef<SWrapBox> Qualities = Row();
	const TCHAR* const QualityNames[] = { TEXT("Niedrig"), TEXT("Mittel"), TEXT("Hoch"), TEXT("Sehr hoch") };
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Qualities->AddSlot()[Button(QualityNames[Index], [Self, Index]() { if (Self.IsValid()) { Self->SetLivingQuality(Index); } })];
	}
	Qualities->AddSlot()[Button(TEXT("Alles aus / an"), [Self]() { if (Self.IsValid()) { Self->SetLivingWorldEnabled(!Self->IsLivingWorldEnabled()); } })];
	Qualities->AddSlot()[Button(TEXT("Schlie\u00DFen (F10)"), [Self]() { if (Self.IsValid()) { Self->ToggleMenu(); } })];

	const auto Part = [](const TSharedRef<SVerticalBox>& Box, const TSharedRef<SWidget>& Widget, float Above)
	{
		Box->AddSlot().AutoHeight().Padding(FMargin(0.f, Above, 0.f, 0.f))[Widget];
	};
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	Part(Box, Heading(TEXT("Lebendige Welt")), 0.f);
	Part(Box, SNew(STextBlock).Font(Font).ColorAndOpacity(FLinearColor::White).Text_Lambda([Self]()
	{
		return Self.IsValid() ? FText::FromString(FString::Join(Self->GetStatusLines(), TEXT("\n"))) : FText::GetEmpty();
	}), 4.f);
	Part(Box, Heading(TEXT("Uhrzeit")), 10.f);
	Part(Box, SNew(SSlider).IsFocusable(false).MinValue(0.f).MaxValue(23.99f)
		.Value_Lambda([Self]() { return Self.IsValid() ? static_cast<float>(Self->GetHour()) : 0.f; })
		.OnValueChanged_Lambda([Self](float Value) { if (Self.IsValid()) { Self->SetHour(Value); } }), 4.f);
	Part(Box, Speeds, 4.f);
	Part(Box, Heading(TEXT("Wetter")), 10.f);
	Part(Box, Weathers, 4.f);
	// The systems with a description of their own: what the value does stands at the slider, everything else in its hint
	for (UBcsLivingSystem* System : GetSystems())
	{
		const TWeakObjectPtr<UBcsLivingSystem> Weak(System);
		Part(Box, Heading(*System->GetSystemLabel()), 10.f);
		Part(Box, Button(TEXT("Dieses System aus / an"), [Weak]() { if (Weak.IsValid()) { Weak->SetSystemOn(!Weak->bSystemOn); } }), 4.f);
		for (const FBcsLivingSetting& Setting : System->GetSettings())
		{
			const FBcsLivingSetting* Entry = &Setting;
			const FText Tip = FText::FromString(FString::Printf(TEXT("%s\n\n\u00C4ndert sich mit: %s\nBleibt gleich: %s"), Entry->Text, Entry->Changes, Entry->Same));
			if (Entry->bSwitch)
			{
				Part(Box, Button(FString::Printf(TEXT("%s aus / an"), Entry->Label), [Weak, Entry]() { if (Weak.IsValid()) { Weak->SetNumber(Entry->Name, Weak->GetNumber(Entry->Name) > 0.5 ? 0.0 : 1.0); } }), 4.f);
				continue;
			}
			Part(Box, SNew(STextBlock).Font(Font).ColorAndOpacity(FLinearColor::White).ToolTipText(Tip).Text_Lambda([Weak, Entry]()
			{
				return Weak.IsValid() ? FText::FromString(FString::Printf(TEXT("%s: %.2f %s"), Entry->Label, Weak->GetNumber(Entry->Name), Entry->Unit)) : FText::GetEmpty();
			}), 4.f);
			Part(Box, SNew(SSlider).IsFocusable(false).ToolTipText(Tip).MinValue(static_cast<float>(Entry->Least)).MaxValue(static_cast<float>(Entry->Most))
				.Value_Lambda([Weak, Entry]() { return Weak.IsValid() ? static_cast<float>(Weak->GetNumber(Entry->Name)) : 0.f; })
				.OnValueChanged_Lambda([Weak, Entry](float Value) { if (Weak.IsValid()) { Weak->SetNumber(Entry->Name, Value); } }), 2.f);
		}
		Part(Box, SNew(STextBlock).Font(Font).AutoWrapText(true).ColorAndOpacity(FLinearColor(1.f, 0.75f, 0.35f)).Text_Lambda([Weak]()
		{
			return Weak.IsValid() ? FText::FromString(FString::Join(Weak->GetHints(), TEXT("\n"))) : FText::GetEmpty();
		}), 4.f);
	}
	Part(Box, Heading(TEXT("Schiff im Wasser")), 10.f);
	struct FAmount
	{
		const TCHAR* Label;
		float ABcsLivingWorldActor::* Value;
		float Most;
	};
	const FAmount Amounts[] = {
		{ TEXT("Schiffswellen nach oben"), &ABcsLivingWorldActor::WakeStrength, 3.f },
		{ TEXT("Verdr\u00E4ngung nach unten"), &ABcsLivingWorldActor::WakeDepth, 3.f },
		{ TEXT("Str\u00F6mung von FluidNinja"), &ABcsLivingWorldActor::SimulationStrength, 3.f },
		{ TEXT("Nebel auf dem Wasser"), &ABcsLivingWorldActor::SeaMist, 2.f },
		{ TEXT("Schaum am Rumpf"), &ABcsLivingWorldActor::ShipFoam, 2.f },
		{ TEXT("Schaumspur hinter dem Heck"), &ABcsLivingWorldActor::TrailFoam, 2.f },
		{ TEXT("Wellen zerrei\u00DFen den Schaum"), &ABcsLivingWorldActor::FoamTearing, 2.f },
	};
	for (const FAmount& Amount : Amounts)
	{
		Part(Box, SNew(STextBlock).Font(Font).ColorAndOpacity(FLinearColor::White).Text_Lambda([Self, Amount]()
		{
			return Self.IsValid() ? FText::FromString(FString::Printf(TEXT("%s: %.1f"), Amount.Label, Self.Get()->*Amount.Value)) : FText::GetEmpty();
		}), 4.f);
		Part(Box, SNew(SSlider).IsFocusable(false).MinValue(0.f).MaxValue(Amount.Most)
			.Value_Lambda([Self, Amount]() { return Self.IsValid() ? Self.Get()->*Amount.Value : 0.f; })
			.OnValueChanged_Lambda([Self, Amount](float Value) { if (Self.IsValid()) { Self.Get()->*Amount.Value = Value; } }), 2.f);
	}
	Part(Box, Heading(TEXT("Schiff versetzen")), 10.f);
	Part(Box, Places, 4.f);
	Part(Box, Heading(TEXT("Tiere")), 10.f);
	Part(Box, Animals, 4.f);
	Part(Box, Heading(TEXT("Qualit\u00E4t")), 10.f);
	Part(Box, Qualities, 4.f);

	Menu = SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FMargin(16.f)).Visibility(EVisibility::SelfHitTestInvisible)
	[
		SNew(SBox).WidthOverride(400.f).MaxDesiredHeight(860.f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(FName(TEXT("WhiteBrush")))).BorderBackgroundColor(FLinearColor(0.012f, 0.02f, 0.035f, 0.86f)).Padding(FMargin(14.f))
			[
				SNew(SScrollBox) + SScrollBox::Slot()[Box]
			]
		]
	];
	Viewport->AddViewportWidgetContent(Menu.ToSharedRef(), 200);
	if (Player)
	{
		Player->SetShowMouseCursor(true);
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Player->SetInputMode(Mode);
	}
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarLivingWorldDebug(
	TEXT("bcs.LivingWorld.Debug"),
	0,
	TEXT("1 = show time, weather, sea and towns of the living world on the screen."));

/** Runs an action on every living world of the level whose name contains the last argument. */
static void ForEachLivingWorld(const TArray<FString>& Args, int32 FilterIndex, UWorld* World, TFunctionRef<void(ABcsLivingWorldActor&)> Action)
{
	ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
	if (!Actor || (Args.IsValidIndex(FilterIndex) && !Actor->GetName().Contains(Args[FilterIndex])))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
		return;
	}
	Action(*Actor);
}

static FAutoConsoleCommandWithWorldAndArgs LivingWorldMenuCommand(TEXT("bcs.LivingWorld.Menu"), TEXT("Opens or closes the test panel (also F10). [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 0, World, [](ABcsLivingWorldActor& Actor) { Actor.ToggleMenu(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldTimeCommand(TEXT("bcs.LivingWorld.Time"), TEXT("Sets the hour by the sun: <0-24> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 1, World, [&Args](ABcsLivingWorldActor& Actor)
		{
			if (Args.Num() > 0)
			{
				Actor.SetHour(FCString::Atod(*Args[0]));
			}
			Actor.LogLivingWorld();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldTimeSpeedCommand(TEXT("bcs.LivingWorld.TimeSpeed"), TEXT("Game seconds per second, 0 stops the time: <number> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 1, World, [&Args](ABcsLivingWorldActor& Actor)
		{
			if (Args.Num() > 0)
			{
				Actor.TimeSpeed = FMath::Clamp(FCString::Atod(*Args[0]), 0.0, 20000.0);
			}
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldWeatherCommand(TEXT("bcs.LivingWorld.Weather"), TEXT("Auto, Clear, Fair, Cloudy, Overcast, Drizzle, Rain, Thunder, Storm, Fog, Snow or Dust [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 1, World, [&Args](ABcsLivingWorldActor& Actor)
		{
			for (const BcsLivingDebug::FWeatherName& Entry : BcsLivingDebug::WeatherNames)
			{
				if (Args.Num() > 0 && (Args[0].Equals(Entry.Name, ESearchCase::IgnoreCase) || Args[0].Equals(Entry.Label, ESearchCase::IgnoreCase)))
				{
					Actor.SetWeather(Entry.Weather);
					return;
				}
			}
			UE_LOG(LogBcsLivingWorld, Display, TEXT("bcs.LivingWorld.Weather Auto|Clear|Fair|Cloudy|Overcast|Drizzle|Rain|Thunder|Storm|Fog|Snow|Dust"));
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldRegionCommand(TEXT("bcs.LivingWorld.Region"), TEXT("Moves the ship to a place of the test panel, without a name lists them all: <name> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 1, World, [&Args](ABcsLivingWorldActor& Actor)
		{
			if (Args.Num() == 0 || !Actor.GoToRegion(Args[0]))
			{
				for (const ABcsLivingWorldActor::FRegion& Region : ABcsLivingWorldActor::GetRegions())
				{
					UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s (%.2f, %.2f)"), Region.Name, Region.Latitude, Region.Longitude);
				}
			}
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldBirdsCommand(TEXT("bcs.LivingWorld.Birds"), TEXT("Birds come to the ship. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 0, World, [](ABcsLivingWorldActor& Actor) { Actor.CallBirds(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldDolphinsCommand(TEXT("bcs.LivingWorld.Dolphins"), TEXT("A family of dolphins swims along. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 0, World, [](ABcsLivingWorldActor& Actor) { Actor.CallDolphins(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldWhaleCommand(TEXT("bcs.LivingWorld.Whale"), TEXT("A whale comes up, with 1 it also jumps: [0|1] [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 1, World, [&Args](ABcsLivingWorldActor& Actor) { Actor.CallWhale(Args.Num() > 0 && Args[0] == TEXT("1")); });
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldLightningCommand(TEXT("bcs.LivingWorld.Lightning"), TEXT("Lightning near the ship. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 0, World, [](ABcsLivingWorldActor& Actor) { Actor.Strike(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldQualityCommand(TEXT("bcs.LivingWorld.Quality"), TEXT("0 low, 1 medium, 2 high, 3 very high: <number> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 1, World, [&Args](ABcsLivingWorldActor& Actor)
		{
			if (Args.Num() > 0)
			{
				Actor.SetLivingQuality(FCString::Atoi(*Args[0]));
			}
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldEnableCommand(TEXT("bcs.LivingWorld.Enable"), TEXT("Switches the whole living world, e.g. to compare frame times: <0|1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 1, World, [&Args](ABcsLivingWorldActor& Actor) { Actor.SetLivingWorldEnabled(Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !Actor.IsLivingWorldEnabled()); });
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldShipFoamCommand(TEXT("bcs.LivingWorld.ShipFoam"), TEXT("Foam beside the hull: <0-2>, 0 is off, optional the look of all foam of the ship: width of the rim at the hull and size of the pattern in cm, strength, density, contrast and flow [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		TArray<double> Values;
		while (Args.IsValidIndex(Values.Num()) && Args[Values.Num()].IsNumeric())
		{
			Values.Add(FCString::Atod(*Args[Values.Num()]));
		}
		ForEachLivingWorld(Args, Values.Num(), World, [&Values](ABcsLivingWorldActor& Actor)
		{
			Actor.SetShipFoam(Values);
			Actor.LogShipFoam();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldTrailFoamCommand(TEXT("bcs.LivingWorld.TrailFoam"), TEXT("Foam trail behind the stern: <0-2>, 0 is off, optional how long it can be seen on calm water in seconds, and how much the sea tears it apart (0-2) [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		int32 Numbers = 0;
		while (Args.IsValidIndex(Numbers) && Args[Numbers].IsNumeric())
		{
			++Numbers;
		}
		ForEachLivingWorld(Args, Numbers, World, [&Args, Numbers](ABcsLivingWorldActor& Actor)
		{
			if (Numbers > 0)
			{
				Actor.TrailFoam = FMath::Clamp(FCString::Atof(*Args[0]), 0.f, 2.f);
			}
			if (Numbers > 1)
			{
				Actor.TrailTime = FMath::Clamp(FCString::Atof(*Args[1]), 5.f, 600.f);
			}
			if (Numbers > 2)
			{
				Actor.FoamTearing = FMath::Clamp(FCString::Atof(*Args[2]), 0.f, 2.f);
			}
			Actor.LogShipFoam();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldHullCommand(TEXT("bcs.LivingWorld.Hull"), TEXT("Shows for 15 seconds where the hull meets the water, and writes its widths to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 0, World, [](ABcsLivingWorldActor& Actor) { Actor.LogHull(true); });
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldWakeCommand(TEXT("bcs.LivingWorld.Wake"), TEXT("Waves of the own ship: <0-3> upwards, optional <0-3> how deep the water sinks, 0 is off. One number sets both [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		int32 Numbers = 0;
		while (Args.IsValidIndex(Numbers) && Args[Numbers].IsNumeric())
		{
			++Numbers;
		}
		ForEachLivingWorld(Args, Numbers, World, [&Args, Numbers](ABcsLivingWorldActor& Actor)
		{
			if (Numbers > 0)
			{
				Actor.WakeStrength = FMath::Clamp(FCString::Atof(*Args[0]), 0.f, 3.f);
				Actor.WakeDepth = FMath::Clamp(FCString::Atof(*Args[Numbers > 1 ? 1 : 0]), 0.f, 3.f);
			}
			Actor.LogWake();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldSimulationCommand(TEXT("bcs.LivingWorld.Simulation"), TEXT("FluidNinja LIVE on the sea: strength <0-3>, 0 is off, optional slope, rise and drag [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		// The numbers come first, whatever is left is the filter
		int32 Numbers = 0;
		while (Args.IsValidIndex(Numbers) && Args[Numbers].IsNumeric())
		{
			++Numbers;
		}
		ForEachLivingWorld(Args, Numbers, World, [&Args, Numbers](ABcsLivingWorldActor& Actor)
		{
			double Values[4] = { -1.0, -1.0, -1.0, -1.0 };
			for (int32 Index = 0; Index < FMath::Min(Numbers, 4); ++Index)
			{
				Values[Index] = FCString::Atod(*Args[Index]);
			}
			Actor.SetSimulation(Values[0], Values[1], Values[2], Values[3]);
			Actor.LogNinja();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldRebuildCommand(TEXT("bcs.LivingWorld.Rebuild"), TEXT("Plants forests and builds towns again. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 0, World, [](ABcsLivingWorldActor& Actor) { Actor.RebuildLand(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldCostCommand(TEXT("bcs.LivingWorld.Cost"), TEXT("Writes what every part has cost on the game thread since the last time. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 0, World, [](ABcsLivingWorldActor& Actor) { Actor.LogCost(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingWorldListCommand(TEXT("bcs.LivingWorld.List"), TEXT("Writes the state of the living world to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForEachLivingWorld(Args, 0, World, [](ABcsLivingWorldActor& Actor) { Actor.LogLivingWorld(); });
	}));
#endif

void ABcsLivingWorldActor::DrawLivingDebug() const
{
#if !UE_BUILD_SHIPPING
	if (CVarLivingWorldDebug.GetValueOnGameThread() == 0 || !GEngine)
	{
		return;
	}
	int32 Key = 7430;
	for (const FString& Line : GetStatusLines())
	{
		GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(150, 215, 255), Line);
	}
	for (const TSharedPtr<FBcsTown>& Town : Towns)
	{
		DrawDebugString(GetWorld(), Town->Center + FVector(0.0, 0.0, 15000.0), Town->Name, nullptr, FColor::White, 0.f);
	}
#endif
}
