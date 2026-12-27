// The own ship in the water as a system: switch, values, what others may add at the bow, console and debug. The work itself is done in
// LivingHull.cpp (shape of the hull), LivingWake.cpp (waves), LivingFoam.cpp (foam) and LivingNinja.cpp (current of FluidNinja LIVE).
#include "BcsLivingShipWater.h"

#include "BcsLivingSea.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "LivingSettingTexts.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"

void UBcsLivingShipWater::StartShipWater()
{
	LookAtShip();
	LoadNinja();
}

void UBcsLivingShipWater::StopShipWater()
{
	if (!Sea)
	{
		return;
	}
	StopNinja();
	StopWake();
	StopFoam();
	if (Sea->GetMaterial())
	{
		// The shape of the hull stays, or the sea would show inside of the ship
		Sea->GetMaterial()->SetVectorParameterValue(TEXT("LaceShare"), FLinearColor(0.f, 512.f, 0.f, 0.f));
	}
}

void UBcsLivingShipWater::ApplySwitch()
{
	if (!IsSystemOn())
	{
		StopShipWater();
	}
}

void UBcsLivingShipWater::LookAtShip()
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	if (!Living)
	{
		return;
	}
	const FBcsShipView View = Living->GetShipView();
	Ship = View.Ship;
	ShipLocation = View.Location;
	ShipVelocity = View.Velocity;
	ShipHalfLength = View.HalfLength;
	ShipHalfWidth = View.HalfWidth;
	SeaLevel = Living->GetSeaLevel();
	LivingQuality = Living->GetLivingQuality();
	Sea = Living->GetSea();
}

void UBcsLivingShipWater::SetBowPush(FName Source, const FBcsBowPush& Push)
{
	FBcsBowPush Valid;
	Valid.RiseLeft = FMath::Clamp(Push.RiseLeft, 0.0, 300.0);
	Valid.RiseRight = FMath::Clamp(Push.RiseRight, 0.0, 300.0);
	Valid.FoamLeft = FMath::Clamp(Push.FoamLeft, 0.0, 1.0);
	Valid.FoamRight = FMath::Clamp(Push.FoamRight, 0.0, 1.0);
	for (FNamedPush& Known : Pushes)
	{
		if (Known.Source == Source)
		{
			Known.Push = Valid;
			return;
		}
	}
	FNamedPush& Added = Pushes.AddDefaulted_GetRef();
	Added.Source = Source;
	Added.Push = Valid;
}

void UBcsLivingShipWater::ClearBowPush(FName Source)
{
	Pushes.RemoveAll([Source](const FNamedPush& Known) { return Known.Source == Source; });
}

FBcsBowPush UBcsLivingShipWater::GetBowPush() const
{
	FBcsBowPush Sum;
	for (const FNamedPush& Known : Pushes)
	{
		Sum.RiseLeft = FMath::Max(Sum.RiseLeft, Known.Push.RiseLeft);
		Sum.RiseRight = FMath::Max(Sum.RiseRight, Known.Push.RiseRight);
		Sum.FoamLeft = FMath::Max(Sum.FoamLeft, Known.Push.FoamLeft);
		Sum.FoamRight = FMath::Max(Sum.FoamRight, Known.Push.FoamRight);
	}
	return Sum;
}

TConstArrayView<FBcsLivingSetting> UBcsLivingShipWater::GetSettings() const
{
	return MakeArrayView(BcsLivingSettings::ShipWater);
}

FString UBcsLivingShipWater::GetSystemLabel() const
{
	return TEXT("Schiff im Wasser");
}

double UBcsLivingShipWater::GetNumber(const FString& Name) const
{
	if (Name == TEXT("Speed"))
	{
		return GetShipSpeed();
	}
	if (Name == TEXT("Rough"))
	{
		const ABcsLivingWorldActor* Living = GetLivingWorld();
		return Living && Sea ? BcsLiving::Tearing(Sea->GetWaveHeight(), Sea->GetSeaWind(), Living->GetWeather().Rain) : 0.0;
	}
	if (Name == TEXT("Ninja"))
	{
		return NinjaSim ? 1.0 : 0.0;
	}
	return Super::GetNumber(Name);
}

TArray<FString> UBcsLivingShipWater::GetSystemLines() const
{
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("%s, %.1f m/s (%.0f kn), Rumpf %s"), Ship.IsValid() ? *Ship->GetName() : TEXT("Kein Schiff"), GetShipSpeed(), GetShipSpeed() * 1.944, bHullReady ? *FString::Printf(TEXT("%.0f m lang"), (HullBow - HullStern) / 100.0) : TEXT("noch nicht gemessen")));
	Lines.Add(FString::Printf(TEXT("Wellenfeld %s, Schaumbilder %s, FluidNinja %s"), WakeNow ? *FString::Printf(TEXT("%.0f m"), WakeSide / 100.0) : TEXT("aus"), SideFoam.Now || TrailPicture.Now ? TEXT("an") : TEXT("aus"), NinjaSim ? *FString::Printf(TEXT("%.0f m"), NinjaSize) : TEXT("aus")));
	for (const FNamedPush& Known : Pushes)
	{
		Lines.Add(FString::Printf(TEXT("Am Bug von %s: links %.0f cm, rechts %.0f cm, Schaum %.2f und %.2f"), *Known.Source.ToString(), Known.Push.RiseLeft, Known.Push.RiseRight, Known.Push.FoamLeft, Known.Push.FoamRight));
	}
	return Lines;
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarShipWaterDebug(
	TEXT("bcs.ShipWater.Debug"),
	0,
	TEXT("1 = show speed, hull, waves and hints of the ship in the water on the screen, and a frame around the hull at the water."));

/** Runs an action on the ship water of the living world whose name contains the last argument. */
static void ForShipWater(const TArray<FString>& Args, int32 FilterIndex, UWorld* World, TFunctionRef<void(UBcsLivingShipWater&)> Action)
{
	ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
	if (!Actor || (Args.IsValidIndex(FilterIndex) && !Actor->GetName().Contains(Args[FilterIndex])))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
		return;
	}
	Action(*Actor->GetShipWater());
}

/** The numbers come first, whatever is left is the filter. */
static TArray<double> TakeShipWaterNumbers(const TArray<FString>& Args)
{
	TArray<double> Values;
	while (Args.IsValidIndex(Values.Num()) && Args[Values.Num()].IsNumeric())
	{
		Values.Add(FCString::Atod(*Args[Values.Num()]));
	}
	return Values;
}

static FAutoConsoleCommandWithWorldAndArgs ShipWaterEnableCommand(TEXT("bcs.ShipWater.Enable"), TEXT("Switches only waves, foam and current of the ship: <0|1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForShipWater(Args, 1, World, [&Args](UBcsLivingShipWater& ShipWater)
		{
			ShipWater.SetSystemOn(Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !ShipWater.bSystemOn);
			ShipWater.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs ShipWaterWavesCommand(TEXT("bcs.ShipWater.Waves"), TEXT("Waves of the ship: <0-3> upwards, optional <0-3> how deep the water sinks, 0 is off. One number sets both [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const TArray<double> Values = TakeShipWaterNumbers(Args);
		ForShipWater(Args, Values.Num(), World, [&Values](UBcsLivingShipWater& ShipWater)
		{
			if (Values.Num() > 0)
			{
				ShipWater.SetNumber(TEXT("WakeStrength"), Values[0]);
				ShipWater.SetNumber(TEXT("WakeDepth"), Values.Num() > 1 ? Values[1] : Values[0]);
			}
			ShipWater.LogWake();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs ShipWaterFoamCommand(TEXT("bcs.ShipWater.Foam"), TEXT("Foam beside the hull: <0-2>, 0 is off, optional the look of all foam of the ship: width of the rim at the hull and size of the pattern in cm, strength, density, contrast and flow [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const TArray<double> Values = TakeShipWaterNumbers(Args);
		ForShipWater(Args, Values.Num(), World, [&Values](UBcsLivingShipWater& ShipWater)
		{
			ShipWater.SetShipFoam(Values);
			ShipWater.LogShipFoam();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs ShipWaterTrailCommand(TEXT("bcs.ShipWater.Trail"), TEXT("Foam trail behind the stern: <0-2>, 0 is off, optional how long it can be seen on calm water in seconds, and how much the sea tears it apart (0-2) [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const TArray<double> Values = TakeShipWaterNumbers(Args);
		ForShipWater(Args, Values.Num(), World, [&Values](UBcsLivingShipWater& ShipWater)
		{
			const TCHAR* const Names[] = { TEXT("TrailFoam"), TEXT("TrailTime"), TEXT("FoamTearing") };
			for (int32 Index = 0; Index < FMath::Min(Values.Num(), 3); ++Index)
			{
				ShipWater.SetNumber(Names[Index], Values[Index]);
			}
			ShipWater.LogShipFoam();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs ShipWaterSimulationCommand(TEXT("bcs.ShipWater.Simulation"), TEXT("Current of FluidNinja LIVE: strength <0-3>, 0 is off, optional slope, rise and drag [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const TArray<double> Values = TakeShipWaterNumbers(Args);
		ForShipWater(Args, Values.Num(), World, [&Values](UBcsLivingShipWater& ShipWater)
		{
			const auto Value = [&Values](int32 Index) { return Values.IsValidIndex(Index) ? Values[Index] : -1.0; };
			ShipWater.SetSimulation(Value(0), Value(1), Value(2), Value(3));
			ShipWater.LogNinja();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs ShipWaterBowCommand(TEXT("bcs.ShipWater.Bow"), TEXT("Tries what another system would add at the bow: water left and right <0-300> in cm, optional foam left and right <0-1>. Without numbers it ends [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const TArray<double> Values = TakeShipWaterNumbers(Args);
		ForShipWater(Args, Values.Num(), World, [&Values](UBcsLivingShipWater& ShipWater)
		{
			const FName Source(TEXT("Console"));
			if (Values.Num() < 2)
			{
				ShipWater.ClearBowPush(Source);
			}
			else
			{
				FBcsBowPush Push;
				Push.RiseLeft = Values[0];
				Push.RiseRight = Values[1];
				Push.FoamLeft = Values.Num() > 2 ? Values[2] : 0.0;
				Push.FoamRight = Values.Num() > 3 ? Values[3] : Push.FoamLeft;
				ShipWater.SetBowPush(Source, Push);
			}
			ShipWater.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs ShipWaterHullCommand(TEXT("bcs.ShipWater.Hull"), TEXT("Shows for 15 seconds where the hull meets the water, and writes its widths to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForShipWater(Args, 0, World, [](UBcsLivingShipWater& ShipWater) { ShipWater.LogHull(true); });
	}));

static FAutoConsoleCommandWithWorldAndArgs ShipWaterListCommand(TEXT("bcs.ShipWater.List"), TEXT("Writes the state of the ship in the water, its values and why they may have no effect to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForShipWater(Args, 0, World, [](UBcsLivingShipWater& ShipWater)
		{
			ShipWater.LogSystem();
			ShipWater.LogHull(false);
			ShipWater.LogNinja();
			ShipWater.LogWake();
			ShipWater.LogShipFoam();
		});
	}));
#endif

void UBcsLivingShipWater::DrawShipWaterDebug() const
{
#if !UE_BUILD_SHIPPING
	if (CVarShipWaterDebug.GetValueOnGameThread() == 0 || !GEngine)
	{
		return;
	}
	int32 Key = 7500;
	for (const FString& Line : GetSystemLines())
	{
		GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(150, 200, 255), Line);
	}
	for (const FString& Hint : GetHints())
	{
		GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(255, 190, 90), Hint);
	}
	if (!Ship.IsValid() || !bHullReady)
	{
		return;
	}
	const FTransform Space(Ship->GetActorQuat(), Ship->GetActorLocation());
	const double Shoulder = HullBow * 0.6 + HullStern * 0.4;
	const FVector Corners[] = { FVector(HullBow, 0.0, 0.0), FVector(Shoulder, ShipHalfWidth, 0.0), FVector(HullStern, ShipHalfWidth, 0.0), FVector(HullStern, -ShipHalfWidth, 0.0), FVector(Shoulder, -ShipHalfWidth, 0.0) };
	const int32 Count = UE_ARRAY_COUNT(Corners);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FVector From = Space.TransformPosition(Corners[Index]);
		FVector To = Space.TransformPosition(Corners[(Index + 1) % Count]);
		From.Z = To.Z = SeaLevel + 30.0;
		DrawDebugLine(GetWorld(), From, To, FColor(150, 200, 255), false, 0.f, 0, 6.f);
	}
#endif
}
