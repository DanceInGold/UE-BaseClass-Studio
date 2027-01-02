// Zones of the world map: weather zones bring their weather, build zones get a town, a harbour, a dock, a mole or a quay
#include "BcsLivingTowns.h"
#include "BcsLivingWeather.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "LivingLandParts.h"
#include "LivingZoneParts.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TownPlanner.h"

namespace BcsLivingZoneParts
{
	const FName Town(TEXT("Town"));
	constexpr int32 MostArrangements = 999999;
}

bool ABcsLivingWorldActor::IsArranged(FName Use)
{
	return Use == BcsLivingZoneParts::Harbour || Use == BcsLivingZoneParts::Dock;
}

void ABcsLivingWorldActor::SetZoneArrangement(FName Zone, int32 Arrangement)
{
	if (Arrangement < 0)
	{
		Arrangements.Remove(Zone);
	}
	else
	{
		Arrangements.FindOrAdd(Zone) = FMath::Min(Arrangement, BcsLivingZoneParts::MostArrangements);
	}
	// The next look at the zones moves everything
	NextZones = 0.0;
}

int32 ABcsLivingWorldActor::ShuffleZone(FName Zone)
{
	int32 Last = -1;
	for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		if (IsArranged(Pair.Value.Use) && (Zone.IsNone() || Zone == Pair.Key))
		{
			Last = FMath::RandRange(1, BcsLivingZoneParts::MostArrangements);
			SetZoneArrangement(Pair.Key, Last);
		}
	}
	return Last;
}

void ABcsLivingWorldActor::UpdateZones()
{
	UpdateFoundQuays();
	UpdateQuays();
	UpdateHarbours();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextZones)
	{
		return;
	}
	NextZones = Now + 1.0;
	UpdateWeatherZones();
	UpdateBuildZones();
	for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		if (UMaterialInstanceDynamic* Material = Pair.Value.Material.Get())
		{
			DrawWeatherOn(*Material);
		}
	}
}

void ABcsLivingWorldActor::UpdateWeatherZones()
{
	TArray<FName> Zones;
	TArray<FName> Kinds;
	TArray<double> Weights;
	if (bUseZones)
	{
		ReadWeatherZones(ShipLocation, Zones, Kinds, Weights);
	}
	TArray<FName> Before = MoveTemp(WeatherZones);
	WeatherZones.Reset();
	for (int32 Index = 0; Index < Zones.Num() && Index < Kinds.Num() && Index < Weights.Num(); ++Index)
	{
		FBcsWeatherOverride Override;
		Override.Weight = Weights[Index];
		// The largest comes first, so a smaller one inside has the last word
		Override.Priority = Index;
		bool bKnown = false;
		for (const UBcsLivingWeather::FWeatherName& Entry : UBcsLivingWeather::GetWeatherNames())
		{
			if (Kinds[Index] == FName(Entry.Name))
			{
				Override.Weather = Entry.Weather;
				bKnown = true;
			}
		}
		if (bKnown)
		{
			const FName Source = BcsLivingZoneParts::SourceOf(Zones[Index]);
			WeatherSystem->SetWeatherOverride(Source, Override);
			WeatherZones.Add(Source);
			Before.Remove(Source);
		}
	}
	for (const FName Source : Before)
	{
		WeatherSystem->ClearWeatherOverride(Source);
	}
}

void ABcsLivingWorldActor::UpdateBuildZones()
{
	TArray<FName> Zones;
	TArray<FName> Uses;
	TArray<FVector> Centers;
	TArray<double> Radii;
	if (bUseZones && TownSystem->IsSystemOn())
	{
		ReadBuildZones(ShipLocation, TownSystem->TownRange * 150000.0, Zones, Uses, Centers, Radii);
		AddFoundZones(Zones, Uses, Centers, Radii);
	}
	const int32 Count = FMath::Min(FMath::Min(Zones.Num(), Uses.Num()), FMath::Min(Centers.Num(), Radii.Num()));
	// What is gone or was changed first, afterwards only new ones are left to do
	TArray<FName> Known;
	BuiltZones.GetKeys(Known);
	// Quays that came, went or moved: a dock on the same shore leaves out its wall there
	TArray<FBcsBuiltZone> Quays;
	const auto IsQuay = [](FName Use) { return Use == BcsLivingZoneParts::Quay; };
	for (const FName Zone : Known)
	{
		const int32 Index = Zones.IndexOfByKey(Zone);
		const FBcsBuiltZone& Built = BuiltZones[Zone];
		if (Index == INDEX_NONE || Index >= Count || Uses[Index] != Built.Use || Radii[Index] != Built.Radius || !Centers[Index].Equals(Built.Center, 100.0))
		{
			if (IsQuay(Built.Use))
			{
				Quays.Add(Built);
			}
			ClearBuildZone(Zone);
		}
		else if (IsArranged(Built.Use) && Built.bDone && Built.Arrangement != GetZoneArrangement(Zone))
		{
			if (Built.Quay)
			{
				BuiltZones[Zone].Arrangement = GetZoneArrangement(Zone);
				RenewDock(BuiltZones[Zone]);
			}
			else if (HasHarbours(Built))
			{
				// The harbours stay where they are, only what stands on them moves
				FBcsBuiltZone& Same = BuiltZones[Zone];
				Same.Arrangement = GetZoneArrangement(Zone);
				OrderHarbours(Zone, Same, MakeTownOrder(Zone, Same), false);
			}
			else
			{
				ClearBuildZone(Zone);
			}
		}
	}
	// Harbours leave out the shore of docks and moles, so they are looked for again when one comes
	TArray<FName> Crowded;
	for (const bool bDocks : { false, true })
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			if ((Uses[Index] == BcsLivingZoneParts::Dock) != bDocks)
			{
				continue;
			}
			if (const FBcsBuiltZone* Old = bDocks ? BuiltZones.Find(Zones[Index]) : nullptr)
			{
				if (Old->Quay && Quays.ContainsByPredicate([Old](const FBcsBuiltZone& Quay) { return AreZonesNear(*Old, Quay); }))
				{
					ClearBuildZone(Zones[Index]);
				}
			}
			const bool bNew = !BuiltZones.Contains(Zones[Index]);
			FBcsBuiltZone& Built = BuiltZones.FindOrAdd(Zones[Index]);
			Built.Use = Uses[Index];
			Built.Center = Centers[Index];
			Built.Radius = Radii[Index];
			Built.bFound = FoundZones.Contains(Zones[Index]);
			if (Built.bFound)
			{
				// The houses come from the list of towns, or from UpdateFoundTowns
				Built.People = 0.0;
			}
			if (bNew && (bDocks || Built.Use == BcsLivingZoneParts::Pier))
			{
				for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
				{
					if (AreHarboursLookedFor(Pair.Value) && AreZonesNear(Pair.Value, Built))
					{
						Crowded.AddUnique(Pair.Key);
					}
				}
			}
			if (!Built.bDone)
			{
				FillBuildZone(Zones[Index], Built);
				if (IsQuay(Built.Use))
				{
					Quays.Add(Built);
				}
			}
		}
	}
	for (const FName Zone : Crowded)
	{
		ClearBuildZone(Zone);
	}
}

bool ABcsLivingWorldActor::FindZoneShore(const FBcsBuiltZone& Zone, FVector& OutShore, FVector& OutToSea) const
{
	// From the middle outwards, so the place stays the same however the ship arrives
	constexpr int32 Rings = 24;
	double Best = 1.0e18;
	for (int32 Ring = 0; Ring <= Rings; ++Ring)
	{
		const int32 Steps = Ring == 0 ? 1 : 8 + Ring * 2;
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			const double Angle = 2.0 * UE_DOUBLE_PI * Step / Steps;
			const double Way = Zone.Radius * Ring / Rings;
			const FVector Place = Zone.Center + FVector(FMath::Cos(Angle) * Way, FMath::Sin(Angle) * Way, 0.0);
			double Height = 0.0;
			double Shore = 0.0;
			if (ReadGround(Place, Height, Shore) && FMath::Abs(Shore) < Best)
			{
				Best = FMath::Abs(Shore);
				OutShore = Place;
			}
		}
	}
	if (Best > Zone.Radius)
	{
		return false;
	}
	// Down the distance to the shore until it is reached
	for (int32 Step = 0; Step < 12; ++Step)
	{
		constexpr double Probe = 600.0;
		double Height = 0.0;
		double Here = 0.0;
		double North = 0.0;
		double East = 0.0;
		if (!ReadGround(OutShore, Height, Here) || !ReadGround(OutShore + FVector(Probe, 0.0, 0.0), Height, North) || !ReadGround(OutShore + FVector(0.0, Probe, 0.0), Height, East))
		{
			return false;
		}
		OutToSea = FVector(Here - North, Here - East, 0.0).GetSafeNormal();
		if (OutToSea.IsNearlyZero())
		{
			return false;
		}
		if (FMath::Abs(Here) < 150.0)
		{
			return true;
		}
		OutShore += OutToSea * Here;
	}
	return false;
}

void ABcsLivingWorldActor::FillBuildZone(FName Zone, FBcsBuiltZone& Built)
{
	using namespace BcsLivingZoneParts;
	Built.Arrangement = IsArranged(Built.Use) ? GetZoneArrangement(Zone) : 0;
	if (Built.Use == Quay)
	{
		StartQuay(Zone, Built);
		Built.bDone = true;
		return;
	}
	const bool bTown = Built.Use == Town;
	if (!bTown && Built.Use != Harbour && Built.Use != Dock && Built.Use != Pier)
	{
		// Custom: somebody else builds there
		Built.bDone = true;
		return;
	}
	if (Built.Use == Harbour && KnowsQuays())
	{
		if (!FindHarbours(Built))
		{
			// Still reading the shore of the zone
			return;
		}
		if (HasHarbours(Built))
		{
			Built.bDone = true;
			OrderHarbours(Zone, Built, MakeTownOrder(Zone, Built), true);
			return;
		}
		if (Built.bFound)
		{
			Built.bDone = true;
			Built.Problem = TEXT("nowhere a straight quay with open water, no harbour");
			return;
		}
		// Nowhere a straight shore with open water: one small harbour where it fits best
	}
	FVector Shore = Built.Center;
	FVector ToSea = FVector::ZeroVector;
	if (!bTown && !FindZoneShore(Built, Shore, ToSea))
	{
		// The land may still be on its way, the next step looks again
		return;
	}
	Built.bDone = true;
	if (Built.Use == Pier)
	{
		BuildMole(Zone, Built, Shore, ToSea);
		return;
	}
	const bool bDock = Built.Use == Dock && KnowsQuays();
	if (bDock)
	{
		// Wall, cranes and sheds along the whole shore of the zone, LivingQuays.cpp
		StartQuay(Zone, Built);
		if (!Built.Quay)
		{
			return;
		}
	}
	FBcsTownOrder Order = MakeTownOrder(Zone, Built);
	Order.Location = Shore;
	// The town only digs the way out to sea for a dock, small enough that it never counts as a city
	Order.bOnlyWater = bDock;
	if (Built.Use == Dock)
	{
		// With an older world system a dock is the smallest town there is: a short quay, a crane and a few houses
		Order.Population = bDock ? PeopleFor(FMath::Min(Built.Radius, 25000.0)) : 60.0;
	}
	TownSystem->BuildTown(SourceOf(Zone), Order);
}

FBcsTownOrder ABcsLivingWorldActor::MakeTownOrder(FName Zone, const FBcsBuiltZone& Built) const
{
	FBcsTownOrder Order;
	Order.Name = Zone.ToString();
	Order.Location = Built.Center;
	Order.Style = BcsLivingZoneParts::StyleOf(Biome);
	Order.bPort = Built.Use != BcsLivingZoneParts::Town;
	Order.Arrangement = Built.Arrangement;
	Order.Population = Built.People > 0.0 ? Built.People : BcsLivingZoneParts::PeopleFor(Built.Radius);
	Order.bOnlyHarbour = Built.People == 0.0 && Built.Use == BcsLivingZoneParts::Harbour;
	return Order;
}

void ABcsLivingWorldActor::BuildMole(FName Zone, FBcsBuiltZone& Built, const FVector& Shore, const FVector& ToSea)
{
	// Pieces of the quay on both sides, narrower than in a harbour. The model is 12 m wide and 26 m deep, its front looks to +X
	constexpr double Piece = 1200.0;
	constexpr double Narrow = 0.6;
	constexpr double HalfWidth = 2600.0 * Narrow;
	constexpr double Top = 320.0;
	const FVector Right(-ToSea.Y, ToSea.X, 0.0);
	const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(ToSea.Y, ToSea.X));
	const int32 Most = FMath::Clamp(static_cast<int32>(Built.Radius / Piece), 5, 40);
	int32 Pieces = 0;
	while (Pieces < Most)
	{
		// Not into the land on the other side
		const FVector Next = Shore + ToSea * ((Pieces + 4) * Piece);
		if (IsLand(Next) || IsLand(Next + Right * (HalfWidth * 2.0)) || IsLand(Next - Right * (HalfWidth * 2.0)))
		{
			break;
		}
		++Pieces;
	}
	if (Pieces < 3)
	{
		Built.Problem = TEXT("no room for a mole, land lies too near on the other side");
		return;
	}
	UMaterialInstanceDynamic* Material = MakeMaterial(TEXT("M_LW_Building"));
	TArray<FTransform> Quays;
	TArray<FTransform> Lamps;
	for (int32 Index = -3; Index < Pieces; ++Index)
	{
		const FVector Along = ToSea * ((Index + 0.5) * Piece) + FVector(0.0, 0.0, Top);
		Quays.Add(FTransform(FRotator(0.0, Yaw + 90.0, 0.0), Along + Right * HalfWidth, FVector(Narrow, 1.0, 1.0)));
		Quays.Add(FTransform(FRotator(0.0, Yaw - 90.0, 0.0), Along - Right * HalfWidth, FVector(Narrow, 1.0, 1.0)));
		if (Index >= 0 && Index % 3 == 1)
		{
			Lamps.Add(FTransform(FRotator(0.0, Yaw + 90.0, 0.0), Along));
		}
	}
	// The head closes the end. Two centimeters lower, so that both tops do not flicker
	const double Wide = HalfWidth / Piece;
	for (const double Side : { -0.5, 0.5 })
	{
		Quays.Add(FTransform(FRotator(0.0, Yaw, 0.0), ToSea * (Pieces * Piece) + Right * (Side * HalfWidth) + FVector(0.0, 0.0, Top - 2.0), FVector(Narrow, Wide, 1.0)));
	}
	const FVector Corner(Shore.X, Shore.Y, SeaLevel);
	TownSystem->GetBuildingKits();
	const int32 Style = static_cast<int32>(BcsLivingZoneParts::StyleOf(Biome));
	const FString Place = GetZoneName(Zone);
	const auto Add = [this, &Built, Material, &Corner, Style, &Place](const TCHAR* Name, const TArray<FTransform>& Transforms)
	{
		for (const TPair<UStaticMesh*, TArray<int32>>& Group : TownSystem->SplitStructures(Name, Style, Place, Transforms))
		{
			TArray<FTransform> Some;
			for (const int32 Index : Group.Value)
			{
				Some.Add(Transforms[Index]);
			}
			TArray<float> Data;
			Data.Init(0.5f, Some.Num() * 3);
			if (UInstancedStaticMeshComponent* Mesh = AddInstances(Name, Material, Corner, Some, &Data, 3, nullptr, Group.Key))
			{
				Mesh->ComponentTags.Add(SolidTag);
				Mesh->RegisterComponent();
				Built.Meshes.Add(Mesh);
			}
		}
	};
	Add(TEXT("SM_LW_Quay"), Quays);
	Add(TEXT("SM_LW_Lamp"), Lamps);
	Built.Material = Material;

	const FName Source = BcsLivingZoneParts::SourceOf(Zone);
	// No trees and houses where it starts
	TownSystem->KeepFree(Source, Shore - ToSea * Piece, HalfWidth + 1500.0);
	if (CanDig())
	{
		// Deep enough for the ship on both sides, and out to where the sea is that deep by itself
		const double Depth = FMath::Max(TownSystem->HarbourDepth * 100.0, ShipDraft + 200.0);
		const double Length = Pieces * Piece;
		double Out = Length + 8000.0;
		double Height = 0.0;
		double Distance = 0.0;
		while (Out < 60000.0 && ReadGround(Shore + ToSea * Out, Height, Distance) && Distance > -BcsLiving::DeepFromShore(Depth))
		{
			Out += 2000.0;
		}
		constexpr double From = 2400.0;
		SetDeepWater(Source, Corner + ToSea * ((From + Out) * 0.5), Yaw, (Out - From) * 0.5, HalfWidth + FMath::Max(8000.0, ShipHalfWidth * 8.0), Depth);
	}
}

void ABcsLivingWorldActor::ClearBuildZone(FName Zone)
{
	const FName Source = BcsLivingZoneParts::SourceOf(Zone);
	if (FBcsBuiltZone* Built = BuiltZones.Find(Zone))
	{
		if (Built->Quay)
		{
			ClearQuay(Zone, *Built);
			if (Built->Use == BcsLivingZoneParts::Dock)
			{
				TownSystem->RemoveTown(Source);
				TownSystem->KeepAllFree(Source, {});
			}
		}
		else if (Built->Use == BcsLivingZoneParts::Quay)
		{
			// Never came about
		}
		else if (Built->Use == BcsLivingZoneParts::Pier)
		{
			if (Built->Meshes.Num() > 0)
			{
				BcsLivingLand::DestroyAll(Built->Meshes);
				TownSystem->ReleaseArea(Source);
				RemoveDeepWater(Source);
			}
		}
		else if (Built->bDone)
		{
			ClearHarbours(Zone, *Built);
			TownSystem->RemoveTown(Source);
		}
	}
	BuiltZones.Remove(Zone);
}

void ABcsLivingWorldActor::ClearZones()
{
	TArray<FName> Known;
	BuiltZones.GetKeys(Known);
	for (const FName Zone : Known)
	{
		ClearBuildZone(Zone);
	}
	for (const FName Source : WeatherZones)
	{
		WeatherSystem->ClearWeatherOverride(Source);
	}
	WeatherZones.Reset();
	ClearFoundQuays();
	NextZones = 0.0;
}

void ABcsLivingWorldActor::SetUseZones(bool bUse)
{
	bUseZones = bUse;
	NextZones = 0.0;
}

#if !UE_BUILD_SHIPPING
void ABcsLivingWorldActor::ShuffleFromConsole(FName Zone, const FString& Number)
{
	int32 Count = 0;
	TArray<FName> Known;
	BuiltZones.GetKeys(Known);
	for (const FName Id : Known)
	{
		if (!IsArranged(BuiltZones[Id].Use) || (!Zone.IsNone() && Id != Zone))
		{
			continue;
		}
		if (Number.IsEmpty())
		{
			ShuffleZone(Id);
		}
		else
		{
			SetZoneArrangement(Id, Number == TEXT("app") ? -1 : FMath::Max(FCString::Atoi(*Number), 0));
		}
		++Count;
		UE_LOG(LogBcsLivingWorld, Display, TEXT("Zone %s: arrangement %d. Enter this number in the world map of the app to keep it."), *Id.ToString(), GetZoneArrangement(Id));
		LogHarbours(Id);
	}
	if (Count == 0)
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No harbour or dock zone%s%s around the ship, bcs.LivingWorld.Zones lists them."), Zone.IsNone() ? TEXT("") : TEXT(" "), Zone.IsNone() ? TEXT("") : *Zone.ToString());
	}
}
#endif

void ABcsLivingWorldActor::LogZones() const
{
#if !UE_BUILD_SHIPPING
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Zones of the world map: %s, %s"), bUseZones ? TEXT("on") : TEXT("off"), KnowsZones() ? TEXT("the world system knows weather and build zones") : TEXT("NO world system with weather and build zones, generate its class again"));
	TArray<FName> Zones;
	TArray<FName> Kinds;
	TArray<double> Weights;
	if (bUseZones)
	{
		ReadWeatherZones(ShipLocation, Zones, Kinds, Weights);
	}
	for (int32 Index = 0; Index < Zones.Num() && Index < Kinds.Num() && Index < Weights.Num(); ++Index)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  weather %s: %s, %.0f %%"), *Zones[Index].ToString(), *Kinds[Index].ToString(), Weights[Index] * 100.0);
	}
	for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		const FBcsBuiltZone& Built = Pair.Value;
		const bool bOrdered = Built.Use == BcsLivingZoneParts::Town || Built.Use == BcsLivingZoneParts::Harbour || (Built.Use == BcsLivingZoneParts::Dock && !Built.Quay);
		const FString Places = Built.Harbours ? TEXT(", ") + DescribeHarbours(Built) : FString();
		const FString Done = bOrdered ? FString::Printf(TEXT("ordered, appears within %.0f km of the shore%s"), TownSystem->TownRange, *Places) : Built.Quay ? DescribeQuay(Built) : FString(TEXT("done"));
		const FString Arranged = IsArranged(Built.Use) ? FString::Printf(TEXT(", arrangement %d"), Built.Arrangement) : FString();
		const FString State = !Built.Problem.IsEmpty() ? Built.Problem : Built.bDone ? Done : Built.Harbours && !HasHarbours(Built) ? DescribeHarbours(Built) : FString(TEXT("no shore found in the zone yet, the land there may still be missing"));
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  build %s: %s, %.1f km away, radius %.0f m%s, %s"), *Pair.Key.ToString(), *Built.Use.ToString(), FVector::Dist2D(Built.Center, ShipLocation) / 100000.0, Built.Radius / 100.0, *Arranged, *State);
	}
#endif
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs LivingZonesCommand(TEXT("bcs.LivingWorld.Zones"), TEXT("Weather and build zones of the world map around the ship. 0 or 1 switches them off or on, rebuild makes them again. [0|1|rebuild] [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
		if (!Actor || (Args.Num() > 1 && !Actor->GetName().Contains(Args[1])))
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
			return;
		}
		if (Args.Num() > 0 && Args[0] == TEXT("rebuild"))
		{
			Actor->ClearZones();
		}
		else if (Args.Num() > 0)
		{
			Actor->SetUseZones(FCString::Atoi(*Args[0]) != 0);
		}
		Actor->LogZones();
	}));

static FAutoConsoleCommandWithWorldAndArgs LivingShuffleCommand(TEXT("bcs.LivingWorld.Shuffle"), TEXT("Arranges cranes, sheds and containers of harbour and dock zones around the ship anew. A number brings a certain arrangement, app the one from the app. [zone id|all] [number|app] [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
		if (!Actor || (Args.Num() > 2 && !Actor->GetName().Contains(Args[2])))
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
			return;
		}
		Actor->ShuffleFromConsole(Args.Num() > 0 && Args[0] != TEXT("all") ? FName(*Args[0]) : FName(), Args.Num() > 1 ? Args[1] : FString());
	}));
#endif
