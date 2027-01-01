// Several harbours in one harbour zone: reads the shore of the whole zone tile by tile from the world system, HarbourSites.h says where
// harbours fit, and the towns build one at each place. The first one brings the houses of the town.
#include "Async/Async.h"
#include "BcsLivingTowns.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "HarbourSites.h"
#include "LivingZoneParts.h"

namespace BcsLivingHarbourParts
{
	/** So long the map may take to load a zone, in seconds. Afterwards the harbours stand where the shore is known. */
	constexpr double MostWait = 60.0;
	/** Time for reading the shore in one frame, in seconds. */
	constexpr double Budget = 0.001;
	/** The other bank counts up to this far outside of the zone, in cm. */
	constexpr double Around = 12000.0;
	/** Shorter quays that were found without a zone get no harbour, in cm. */
	constexpr double LeastFound = 25000.0;
	/** A long and narrow zone reaches this much farther than a circle of the same size. */
	constexpr double Farthest = 6.0;

	FName OrderName(FName Zone, int32 Index)
	{
		const FName Source = BcsLivingZoneParts::SourceOf(Zone);
		return Index == 0 ? Source : FName(*FString::Printf(TEXT("%s_Harbour%d"), *Source.ToString(), Index + 1));
	}

	/** What the harbours cover, the first one under its own name because the houses of its town keep away only from the others. Other towns leave out their harbour there. */
	FName AreaName(FName Zone, bool bFirst)
	{
		return FName(*(BcsLivingZoneParts::SourceOf(Zone).ToString() + (bFirst ? TEXT("_FirstArea") : TEXT("_Areas"))));
	}
}

struct FBcsHarbours
{
	bool bStarted = false;
	bool bFound = false;
	/** Rings of map tiles from the middle outwards, and the next tile on this one. */
	int32 Ring = 0;
	int32 Next = 0;
	int32 EmptyRings = 0;
	bool bAnyHere = false;
	bool bAny = false;
	bool bAllAsked = false;
	double Size = 0.0;
	double GiveUpAt = 0.0;
	/** Middle of the tile in the middle. */
	FVector Middle = FVector::ZeroVector;
	/** Tiles whose map still loads. */
	TArray<FVector> Waiting;
	/** Shore inside the zone, and all shore around. From the middle of the zone. */
	std::vector<BcsLiving::FShorePiece> Mine;
	std::vector<BcsLiving::FShorePiece> All;
	TFuture<std::vector<BcsLiving::FHarbourSite>> Work;
	std::vector<BcsLiving::FHarbourSite> Sites;
};

bool ABcsLivingWorldActor::FindHarbours(FBcsBuiltZone& Built)
{
	if (!Built.Harbours)
	{
		Built.Harbours = MakeShared<FBcsHarbours>();
	}
	return Built.Harbours->bFound;
}

bool ABcsLivingWorldActor::HasHarbours(const FBcsBuiltZone& Built)
{
	return Built.Harbours && Built.Harbours->bFound && !Built.Harbours->Sites.empty();
}

bool ABcsLivingWorldActor::AreHarboursLookedFor(const FBcsBuiltZone& Built)
{
	return Built.Harbours && Built.Harbours->bStarted;
}

void ABcsLivingWorldActor::UpdateHarbours()
{
	for (TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		if (Pair.Value.Harbours && !Pair.Value.Harbours->bFound)
		{
			StepHarbours(Pair.Key, Pair.Value);
			// One zone at a time
			return;
		}
	}
}

void ABcsLivingWorldActor::StepHarbours(FName Zone, FBcsBuiltZone& Built)
{
	using namespace BcsLivingHarbourParts;
	FBcsHarbours& Search = *Built.Harbours;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Search.Work.IsValid())
	{
		if (Search.Work.IsReady())
		{
			Search.Sites = Search.Work.Get();
			Search.Work = TFuture<std::vector<BcsLiving::FHarbourSite>>();
			Search.Mine.clear();
			Search.All.clear();
			Search.bFound = true;
			NextZones = 0.0;
		}
		return;
	}
	TArray<FVector> Points;
	FVector Corner = FVector::ZeroVector;
	if (!Search.bStarted)
	{
		ReadCoastLines(Built.Center, Points, Corner, Search.Size);
		Search.bStarted = true;
		if (Search.Size <= 0.0)
		{
			// The world system does not answer, FillBuildZone takes the nearest shore then
			Search.bFound = true;
			NextZones = 0.0;
			return;
		}
		Search.Middle = Corner + FVector(-0.5 * Search.Size, 0.5 * Search.Size, 0.0);
		Search.GiveUpAt = Now + MostWait;
	}

	// Docks, moles and everything else with a place of its own stay without a harbour
	TArray<FName> Others;
	for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		if ((Pair.Value.Use == BcsLivingZoneParts::Dock || Pair.Value.Use == BcsLivingZoneParts::Pier) && AreZonesNear(Built, Pair.Value))
		{
			Others.Add(Pair.Key);
		}
	}
	const auto IsFree = [this, Zone, &Others](const FVector& Place)
	{
		return IsPlaceInZone(Zone, Place) && !Others.ContainsByPredicate([this, &Place](FName Other) { return IsPlaceInZone(Other, Place); });
	};
	const auto Read = [this, &Search, &Built, &Points, &Corner, &IsFree](const FVector& Tile)
	{
		double Same = 0.0;
		if (!ReadCoastLines(Tile, Points, Corner, Same))
		{
			return false;
		}
		for (int32 Index = 0; Index + 1 < Points.Num(); Index += 2)
		{
			// The world system walks with the land on the left, the layout with the land on the right
			const FVector From = Points[Index + 1];
			const FVector Way = Points[Index] - From;
			const int32 Count = FMath::Max(1, FMath::CeilToInt(Way.Size2D() / BcsLiving::DockSlot));
			for (int32 Part = 0; Part < Count; ++Part)
			{
				const FVector A = From + Way * (static_cast<double>(Part) / Count);
				const FVector B = From + Way * (static_cast<double>(Part + 1) / Count);
				const BcsLiving::FShorePiece Piece{ { A.X - Built.Center.X, A.Y - Built.Center.Y }, { B.X - Built.Center.X, B.Y - Built.Center.Y } };
				Search.All.push_back(Piece);
				if (IsFree((A + B) * 0.5))
				{
					Search.Mine.push_back(Piece);
				}
			}
		}
		return true;
	};
	const auto TouchesZone = [this, Zone, &Search](const FVector& Tile)
	{
		constexpr int32 Half = 3;
		const double Step = (Search.Size * 0.5 + Around) / Half;
		for (int32 North = -Half; North <= Half; ++North)
		{
			for (int32 East = -Half; East <= Half; ++East)
			{
				if (IsPlaceInZone(Zone, Tile + FVector(North * Step, East * Step, 0.0)))
				{
					return true;
				}
			}
		}
		return false;
	};

	const double Until = FPlatformTime::Seconds() + Budget;
	while (!Search.bAllAsked && FPlatformTime::Seconds() < Until)
	{
		// Along the four sides of the ring
		const int32 Side = Search.Ring * 2;
		const int32 Count = FMath::Max(1, Side * 4);
		const int32 Way = Side > 0 ? Search.Next % Side - Search.Ring : 0;
		const int32 Which = Side > 0 ? Search.Next / Side : 0;
		const FIntPoint At = Which == 0 ? FIntPoint(-Search.Ring, Way) : Which == 1 ? FIntPoint(Way, Search.Ring) : Which == 2 ? FIntPoint(Search.Ring, -Way) : FIntPoint(-Way, -Search.Ring);
		const FVector Tile = Search.Middle + FVector(At.X * Search.Size, At.Y * Search.Size, 0.0);
		if (TouchesZone(Tile))
		{
			Search.bAnyHere = true;
			if (!Read(Tile))
			{
				Search.Waiting.Add(Tile);
			}
		}
		if (++Search.Next >= Count)
		{
			Search.bAny = Search.bAny || Search.bAnyHere;
			Search.EmptyRings = Search.bAnyHere ? 0 : Search.EmptyRings + 1;
			Search.bAnyHere = false;
			Search.Next = 0;
			++Search.Ring;
			const double Reached = Search.Ring * Search.Size;
			Search.bAllAsked = Reached > Built.Radius * Farthest + Search.Size || (Search.bAny && Search.EmptyRings >= 2 && Reached > Built.Radius);
		}
	}
	for (int32 Index = Search.Waiting.Num() - 1; Index >= 0 && FPlatformTime::Seconds() < Until; --Index)
	{
		if (Read(Search.Waiting[Index]))
		{
			Search.Waiting.RemoveAtSwap(Index);
		}
	}
	if (!Search.bAllAsked || (Search.Waiting.Num() > 0 && Now < Search.GiveUpAt))
	{
		return;
	}

	BcsLiving::FHarbourRules Rules;
	Rules.Radius = Built.Radius;
	Rules.Most = BcsLiving::HarboursFor(Built.Radius);
	Rules.MostLength = FMath::Clamp(Built.Radius * 0.6, 15000.0, 40000.0);
	if (Built.bFound)
	{
		// Nobody has asked for this one: a short quay, for example at the foot of a mole beside a beach, stays without cranes
		Rules.LeastLength = LeastFound;
	}
	Search.Work = Async(EAsyncExecution::ThreadPool, [Mine = Search.Mine, All = Search.All, Rules]() { return BcsLiving::FindHarbourSites(Mine, All, Rules); });
}

void ABcsLivingWorldActor::OrderHarbours(FName Zone, const FBcsBuiltZone& Built, const FBcsTownOrder& First, bool bKeepFree)
{
	using namespace BcsLivingHarbourParts;
	const std::vector<BcsLiving::FHarbourSite>& Sites = Built.Harbours->Sites;
	if (bKeepFree)
	{
		TArray<FVector> Circles[2];
		for (size_t Index = 0; Index < Sites.size(); ++Index)
		{
			const BcsLiving::FHarbourSite& Site = Sites[Index];
			const FVector Out(FMath::Cos(Site.Yaw), FMath::Sin(Site.Yaw), 0.0);
			const FVector Along(-Out.Y, Out.X, 0.0);
			constexpr double Step = 3600.0;
			const int32 Count = FMath::CeilToInt(Site.Length / Step);
			for (int32 Number = 0; Number <= Count; ++Number)
			{
				const FVector Place = Built.Center + FVector(Site.X, Site.Y, 0.0) + Along * (Site.Length * (static_cast<double>(Number) / Count - 0.5)) - Out * 2400.0;
				Circles[Index == 0 ? 0 : 1].Emplace(Place.X, Place.Y, 3800.0);
			}
		}
		TownSystem->KeepAllFree(AreaName(Zone, true), Circles[0], true);
		TownSystem->KeepAllFree(AreaName(Zone, false), Circles[1], true);
	}
	for (size_t Index = 0; Index < Sites.size(); ++Index)
	{
		const BcsLiving::FHarbourSite& Site = Sites[Index];
		FBcsTownOrder Order = First;
		Order.Location = FVector(Built.Center.X + Site.X, Built.Center.Y + Site.Y, SeaLevel);
		Order.QuayLength = Site.Length;
		Order.bOnlyHarbour = First.bOnlyHarbour || Index > 0;
		Order.OwnArea = AreaName(Zone, Index == 0);
		if (Order.bOnlyHarbour)
		{
			// Only says how much ground around it is looked at, the quay reaches half of its length to both sides
			Order.Population = BcsLivingZoneParts::PeopleFor(FMath::Max(Site.Length * 0.6, 9000.0));
		}
		TownSystem->BuildTown(OrderName(Zone, static_cast<int32>(Index)), Order);
	}
}

void ABcsLivingWorldActor::ClearHarbours(FName Zone, const FBcsBuiltZone& Built)
{
	if (!HasHarbours(Built))
	{
		return;
	}
	for (int32 Index = 1; Index < static_cast<int32>(Built.Harbours->Sites.size()); ++Index)
	{
		TownSystem->RemoveTown(BcsLivingHarbourParts::OrderName(Zone, Index));
	}
	TownSystem->KeepAllFree(BcsLivingHarbourParts::AreaName(Zone, true), {});
	TownSystem->KeepAllFree(BcsLivingHarbourParts::AreaName(Zone, false), {});
}

FString ABcsLivingWorldActor::DescribeHarbours(const FBcsBuiltZone& Built) const
{
	if (!Built.Harbours)
	{
		return FString();
	}
	if (!Built.Harbours->bFound)
	{
		return FString::Printf(TEXT("looking for harbour places, %d map tiles still loading"), Built.Harbours->Waiting.Num());
	}
	return FString::Printf(TEXT("%d harbours"), FMath::Max(1, static_cast<int32>(Built.Harbours->Sites.size())));
}

void ABcsLivingWorldActor::LogHarbours(FName Zone) const
{
#if !UE_BUILD_SHIPPING
	for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		const FBcsBuiltZone& Built = Pair.Value;
		if (!Built.Harbours || (!Zone.IsNone() && Zone != Pair.Key))
		{
			continue;
		}
		UE_LOG(LogBcsLivingWorld, Display, TEXT("Zone %s: %s"), *Pair.Key.ToString(), *DescribeHarbours(Built));
		for (size_t Index = 0; Index < Built.Harbours->Sites.size(); ++Index)
		{
			const BcsLiving::FHarbourSite& Site = Built.Harbours->Sites[Index];
			// The ship goes into the middle of the water before it, so that its bow does not touch the quay
			const double Out = FMath::Clamp(Site.Water * 0.5, 6000.0, 15000.0);
			const FVector Place = Built.Center + FVector(Site.X + FMath::Cos(Site.Yaw) * Out, Site.Y + FMath::Sin(Site.Yaw) * Out, 0.0);
			double Latitude = 0.0;
			double Longitude = 0.0;
			ToLatLon(Place, Latitude, Longitude);
			UE_LOG(LogBcsLivingWorld, Display, TEXT("  harbour %d: quay %.0f m, open water %.0f m, %.1f km away, bcs.WorldSystem.Goto %.5f %.5f"), static_cast<int32>(Index) + 1, Site.Length / 100.0, Site.Water / 100.0, FVector::Dist2D(Place, ShipLocation) / 100000.0, Latitude, Longitude);
		}
	}
#endif
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs LivingHarboursCommand(TEXT("bcs.LivingWorld.Harbours"), TEXT("The harbours of the harbour zones around the ship: where each one stands and the command that brings the ship there. [zone id|all] [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
		if (!Actor || (Args.Num() > 1 && !Actor->GetName().Contains(Args[1])))
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
			return;
		}
		Actor->LogHarbours(Args.Num() > 0 && Args[0] != TEXT("all") ? FName(*Args[0]) : FName());
	}));
#endif
