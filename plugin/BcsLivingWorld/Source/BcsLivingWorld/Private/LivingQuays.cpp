// Quay walls and docks in build zones: along the line between land and water, made of the modules of a building kit. The world system
// takes the beach away below them (SetQuayZone) and knows the line (GetCoastLines), QuayLayout.h says where every part goes.
#include "BcsBuildingKit.h"
#include "BcsLivingTowns.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "BcsQuayGround.h"
#include "DockLayout.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "LivingLandParts.h"
#include "LivingZoneParts.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "QuayLayout.h"

namespace BcsLivingQuayParts
{
	/** One map tile: its piece of the shore and what stands there. */
	struct FQuayTile
	{
		FVector Corner = FVector::ZeroVector;
		/** From the corner of the tile, in cm. */
		std::vector<BcsLiving::FShorePiece> Shore;
		bool bRead = false;
		bool bBuilt = false;
		int32 Pieces = 0;
		/** How often a found wall did not come, and when to try again. */
		int32 Tries = 0;
		double NextTry = 0.0;
		/** Only for a dock: its shore on this tile from the corner, for ships that look for a berth. */
		std::vector<BcsLiving::FShoreLine> Lines;
		int32 Cranes = 0;
		TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Meshes;
		TArray<TWeakObjectPtr<UBcsQuayGround>> Ground;

		void Clear()
		{
			BcsLivingLand::DestroyAll(Meshes);
			BcsLivingLand::DestroyAll(Ground);
		}
	};

	/** The ground lies this far below the upper edge, so it never shows through the paving. */
	constexpr double BelowEdge = 12.0;
	/** Bends of the shore that are smaller disappear, in cm. */
	constexpr double Tolerance = 50.0;
	/** Where the shore leaves the zone for a shorter way than this, the wall goes on. In cm. */
	constexpr double Bridge = 4000.0;
	/** The body of the wall reaches this far down, so no ship gets below the paving. In cm. */
	constexpr double BodyDepth = 3000.0;
	/** A dock whose zone is as large as a circle of this radius gets the big cranes, in cm. */
	constexpr double LargeDock = 30000.0;
	/** A place counts as part of a wall up to this distance from its line, a little more than Tolerance. */
	constexpr double OnLine = 80.0;
	/** Pauses between two steps, in seconds: as long as something is missing, and afterwards. */
	constexpr double Busy = 0.1;
	constexpr double Idle = 1.0;
	/** A found wall that does not come although the map has it is tried so often, with this pause in seconds. */
	constexpr int32 MostTries = 10;
	constexpr double TryAgain = 2.0;
}

struct FBcsQuay
{
	TWeakObjectPtr<UBcsBuildingKit> Kit;
	BcsLiving::FKitRules Rules;
	int32 Style = 0;
	/** By the number of tiles to the north and east. */
	TMap<FIntPoint, BcsLivingQuayParts::FQuayTile> Tiles;
	/** Tiles near the ship that are not built yet. */
	int32 Missing = 0;
	/** Only for a dock: where neither houses nor trees may stand. Stays known when a tile is left behind. */
	TMap<FIntPoint, TArray<FVector>> Free;
	bool bFreeChanged = false;
};

void ABcsLivingWorldActor::StartQuay(FName Zone, FBcsBuiltZone& Built)
{
	using namespace BcsLivingQuayParts;
	if (!KnowsQuays())
	{
		Built.Problem = TEXT("the world system knows no quays yet, generate its class again");
		return;
	}
	const TSharedPtr<FBcsQuay> Quay = MakeShared<FBcsQuay>();
	Quay->Rules = BcsLiving::BuiltInQuay();
	Quay->Style = static_cast<int32>(BcsLivingZoneParts::StyleOf(Biome));
	const FBcsBuiltZone* Same = Built.Use == BcsLivingZoneParts::Dock ? FindQuayOf(Zone, Built) : nullptr;
	const FString Name = GetZoneName(Zone);
	TArray<UBcsBuildingKit*> Kits;
	std::vector<BcsLiving::FKitRules> Rules;
	for (UBcsBuildingKit* Kit : TownSystem->GetBuildingKits())
	{
		if (Kit && (Kit->FitsTown(Name) || Kit->FitsTown(Zone.ToString())))
		{
			Kits.Add(Kit);
			Rules.push_back(Kit->MakeRules());
		}
	}
	const int64 Place = static_cast<int64>(FMath::FloorToDouble(Built.Radius));
	const int32 Chosen = BcsLiving::PickQuayKit(Rules, Quay->Style, BcsLiving::Hash01(Place, Name.Len(), 41));
	if (Same)
	{
		Quay->Kit = Same->Quay->Kit;
		Quay->Rules = Same->Quay->Rules;
	}
	else if (Chosen >= 0)
	{
		Quay->Kit = Kits[Chosen];
		Quay->Rules = Rules[static_cast<size_t>(Chosen)];
	}
	if (!SetQuayZone(Zone, FMath::Max(Quay->Rules.Height - BelowEdge, 1.0)))
	{
		Built.Problem = TEXT("the world system does not find the zone or has no land");
		return;
	}
	Built.Material = MakeMaterial(TEXT("M_LW_Building"));
	Built.Quay = Quay;
	NextQuays = 0.0;
	if (Built.bFound)
	{
		// Many come one after the other, LivingFoundQuays.cpp waits for the last one
		FoundChanges.Add(Built.Center);
	}
	else if (Built.Use == BcsLivingZoneParts::Quay)
	{
		// A harbour that stands there already moves onto this wall
		TownSystem->RenewTowns(Built.Center, Built.Radius * 6.0);
	}
}

bool ABcsLivingWorldActor::AreZonesNear(const FBcsBuiltZone& A, const FBcsBuiltZone& B)
{
	return FVector::Dist2D(A.Center, B.Center) < ReachOf(A) + ReachOf(B);
}

const FBcsBuiltZone* ABcsLivingWorldActor::FindQuayOf(FName Zone, const FBcsBuiltZone& Dock) const
{
	for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		const FBcsBuiltZone& Other = Pair.Value;
		if (Other.Use != BcsLivingZoneParts::Quay || !Other.Quay || !AreZonesNear(Dock, Other))
		{
			continue;
		}
		// Looked for from the smaller one, it lies inside the other more often
		const FBcsBuiltZone& Small = Other.Radius < Dock.Radius ? Other : Dock;
		constexpr int32 Half = 20;
		const double Step = Small.Radius * 3.0 / Half;
		for (int32 North = -Half; North <= Half; ++North)
		{
			for (int32 East = -Half; East <= Half; ++East)
			{
				const FVector Place = Small.Center + FVector(North * Step, East * Step, 0.0);
				if (IsPlaceInZone(Zone, Place) && IsPlaceInZone(Pair.Key, Place))
				{
					return &Other;
				}
			}
		}
	}
	return nullptr;
}

void ABcsLivingWorldActor::UpdateQuays()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextQuays)
	{
		return;
	}
	NextQuays = Now + BcsLivingQuayParts::Idle;
	// A town can have dozens of found quays, they share the time of one frame
	constexpr double Budget = 0.003;
	const double Until = FPlatformTime::Seconds() + Budget;
	TArray<FName> Found;
	for (TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		if (Pair.Value.Quay && Pair.Value.bFound)
		{
			Found.Add(Pair.Key);
		}
		else if (Pair.Value.Quay)
		{
			UpdateQuay(Pair.Key, Pair.Value);
			if (Pair.Value.Quay->Missing > 0)
			{
				NextQuays = Now + BcsLivingQuayParts::Busy;
			}
		}
	}
	// Goes on after the one that came last, otherwise the first ones may take all the time and the others never come
	const int32 First = Found.IndexOfByKey(LastQuay) + 1;
	for (int32 Number = 0; Number < Found.Num(); ++Number)
	{
		if (Number > 0 && FPlatformTime::Seconds() > Until)
		{
			NextQuays = Now + BcsLivingQuayParts::Busy;
			break;
		}
		LastQuay = Found[(First + Number) % Found.Num()];
		FBcsBuiltZone& Built = BuiltZones[LastQuay];
		UpdateQuay(LastQuay, Built);
		if (Built.Quay->Missing > 0)
		{
			NextQuays = Now + BcsLivingQuayParts::Busy;
		}
	}
}

void ABcsLivingWorldActor::UpdateQuay(FName Zone, FBcsBuiltZone& Built)
{
	using namespace BcsLivingQuayParts;
	FBcsQuay& Quay = *Built.Quay;
	Quay.Missing = 0;
	const bool bDock = Built.Use == BcsLivingZoneParts::Dock;
	// Cranes and sheds are seen from as far away as a town
	const double Range = FMath::Max(FMath::Clamp(static_cast<double>(QuayRange), 0.1, 10.0), bDock ? static_cast<double>(TownSystem->TownRange) : 0.0) * 100000.0;

	// What the ship has left behind
	for (auto It = Quay.Tiles.CreateIterator(); It; ++It)
	{
		if (FVector::Dist2D(It.Value().Corner, ShipLocation) > Range * 1.3 + 100000.0)
		{
			It.Value().Clear();
			It.RemoveCurrent();
		}
	}
	// A long and narrow zone reaches farther than a circle of the same size
	if (FVector::Dist2D(Built.Center, ShipLocation) > Range + ReachOf(Built))
	{
		return;
	}

	TArray<FVector> Points;
	FVector Corner = FVector::ZeroVector;
	double Size = 0.0;
	ReadCoastLines(ShipLocation, Points, Corner, Size);
	if (Size <= 0.0)
	{
		return;
	}
	const FIntPoint Middle(FMath::RoundToInt(Corner.X / Size), FMath::RoundToInt(Corner.Y / Size));
	const auto Read = [&](const FIntPoint& Key) -> FQuayTile&
	{
		FQuayTile& Tile = Quay.Tiles.FindOrAdd(Key);
		if (!Tile.bRead)
		{
			double Same = 0.0;
			const FVector Center = Corner + FVector((Key.X - Middle.X - 0.5) * Size, (Key.Y - Middle.Y + 0.5) * Size, 0.0);
			Tile.bRead = ReadCoastLines(Center, Points, Tile.Corner, Same);
			Tile.Shore.clear();
			for (int32 Index = 0; Tile.bRead && Index + 1 < Points.Num(); Index += 2)
			{
				// The world system walks with the land on the left, the layout with the land on the right
				const FVector From = Points[Index + 1] - Tile.Corner;
				const FVector To = Points[Index] - Tile.Corner;
				Tile.Shore.push_back({ { From.X, From.Y }, { To.X, To.Y } });
			}
		}
		return Tile;
	};

	// The nearest tiles first, only a few per step
	TArray<TPair<double, FIntPoint>> Wanted;
	const int32 Steps = FMath::CeilToInt(Range / Size) + 1;
	for (int32 North = -Steps; North <= Steps; ++North)
	{
		for (int32 East = -Steps; East <= Steps; ++East)
		{
			const FVector Center = Corner + FVector((North - 0.5) * Size, (East + 0.5) * Size, 0.0);
			const double Distance = FVector::Dist2D(Center, ShipLocation);
			const FIntPoint Key(Middle.X + North, Middle.Y + East);
			const FQuayTile* Known = Quay.Tiles.Find(Key);
			// The wide range of a dock is only for its own zone, and found quays each have their own tiles
			const bool bFar = Built.bFound ? !IsInFoundField(Zone, Center) : bDock && FVector::Dist2D(Center, Built.Center) > ReachOf(Built) + Size;
			if (Distance <= Range && !bFar && (!Known || !Known->bBuilt))
			{
				Wanted.Emplace(Distance, Key);
			}
		}
	}
	Wanted.Sort([](const TPair<double, FIntPoint>& A, const TPair<double, FIntPoint>& B) { return A.Key < B.Key; });
	Quay.Missing = Wanted.Num();
	constexpr int32 MostBuilt = 2;
	constexpr int32 MostAsked = 24;
	int32 BuiltNow = 0;
	const double Now = GetWorld()->GetTimeSeconds();
	// The map has a wall here, but none came: read it again. Otherwise it stays away for good
	const auto TryLater = [this, Zone, &Built, &Quay, Size, Now](const FIntPoint& Key)
	{
		FQuayTile& Tile = Quay.Tiles[Key];
		if (!Built.bFound || Tile.Pieces > 0 || Tile.Tries >= MostTries || !HasFoundWall(Zone, Tile.Corner, Size))
		{
			return false;
		}
		++Tile.Tries;
		Tile.NextTry = Now + TryAgain;
		if (Tile.Tries == 1 || Tile.Tries == MostTries)
		{
			UE_LOG(LogBcsLivingWorld, Display, TEXT("Quay %s: no wall on map tile %d/%d although the shore has one there, %d pieces of shore, %s"), *Zone.ToString(), Key.X, Key.Y, static_cast<int32>(Tile.Shore.size()), Tile.Tries < MostTries ? TEXT("trying again") : TEXT("giving up"));
		}
		for (int32 Index = 0; Index < 9; ++Index)
		{
			if (FQuayTile* Neighbor = Quay.Tiles.Find(FIntPoint(Key.X + Index % 3 - 1, Key.Y + Index / 3 - 1)))
			{
				Neighbor->bRead = false;
			}
		}
		return true;
	};
	for (int32 Asked = 0; Asked < Wanted.Num() && Asked < MostAsked && BuiltNow < MostBuilt; ++Asked)
	{
		const FIntPoint Key = Wanted[Asked].Value;
		if (const FQuayTile* Known = Quay.Tiles.Find(Key); Known && Known->NextTry > Now)
		{
			continue;
		}
		if (!Read(Key).bRead)
		{
			continue;
		}
		if (Quay.Tiles[Key].Shore.empty())
		{
			// Nothing but land or water
			if (TryLater(Key))
			{
				continue;
			}
			Quay.Tiles[Key].bBuilt = true;
			--Quay.Missing;
			continue;
		}

		const FVector TileCorner = Quay.Tiles[Key].Corner;
		std::vector<BcsLiving::FShorePiece> Around;
		bool bReady = true;
		for (int32 Index = 0; Index < 9; ++Index)
		{
			// Asking loads them, so all of them are asked before giving up
			const FQuayTile& Neighbor = Read(FIntPoint(Key.X + Index % 3 - 1, Key.Y + Index / 3 - 1));
			bReady = bReady && Neighbor.bRead;
			const FVector Way = Neighbor.Corner - TileCorner;
			for (const BcsLiving::FShorePiece& Piece : Neighbor.Shore)
			{
				Around.push_back({ { Piece.A.X + Way.X, Piece.A.Y + Way.Y }, { Piece.B.X + Way.X, Piece.B.Y + Way.Y } });
			}
		}
		if (!bReady)
		{
			continue;
		}

		const auto IsInside = [this, Zone, &Built, &TileCorner](const BcsLiving::FQuayPoint& Place)
		{
			// From one field to the next a found wall goes on
			const FVector Here = TileCorner + FVector(Place.X, Place.Y, 0.0);
			return Built.bFound ? IsPlaceOnFoundQuay(Here) : IsPlaceInZone(Zone, Here);
		};
		const auto IsHere = [Size](const BcsLiving::FQuayPoint& Place) { return Place.X <= 0.0 && Place.X > -Size && Place.Y >= 0.0 && Place.Y < Size; };
		const auto Anywhere = [](const BcsLiving::FQuayPoint&) { return true; };
		const auto Room = [&Around](const BcsLiving::FQuayPoint& From, const BcsLiving::FQuayPoint& Into) { return BcsLiving::LandBehind(Around, From, Into, BcsLiving::QuayReach * 2.0); };
		FQuayTile& Tile = Quay.Tiles[Key];
		TArray<FTransform> Boxes;
		int32 Number = 0;
		const auto AddMeshes = [&](const TMap<FString, TArray<FTransform>>& Parts, const TFunctionRef<bool(const FString&, UStaticMesh*&)>& FindOwn, float Color)
		{
			for (const TPair<FString, TArray<FTransform>>& Part : Parts)
			{
				UStaticMesh* Own = nullptr;
				if (!FindOwn(Part.Key, Own))
				{
					continue;
				}
				TArray<float> Data;
				for (int32 Index = 0; Index < Part.Value.Num(); ++Index)
				{
					Data.Append({ Color, 0.5f, BcsLiving::PackRegion(Quay.Style, 0.4f) });
				}
				if (UInstancedStaticMeshComponent* Mesh = AddInstances(Part.Key, Built.Material.Get(), FVector(TileCorner.X, TileCorner.Y, SeaLevel), Part.Value, &Data, 3, nullptr, Own))
				{
					Mesh->RegisterComponent();
					Tile.Meshes.Add(Mesh);
					Tile.Pieces += Part.Value.Num();
				}
			}
		};
		// Look: the quay whose modules are used, for a dock that may be the one that stands there already
		const auto AddWalls = [&](const FBcsQuay& Look, const std::vector<BcsLiving::FShoreLine>& Lines, const BcsLiving::FQuayPaving& Paving)
		{
			TMap<FString, TArray<FTransform>> Parts;
			for (const BcsLiving::FShoreLine& Line : Lines)
			{
				for (const BcsLiving::FQuayPiece& Piece : BcsLiving::LayoutQuay(Look.Rules, Line, Key.X * 31 + Key.Y * 7 + Number++, Room, Paving))
				{
					if (Piece.Slot == BcsLiving::ESlot::QuayDeck)
					{
						// Carries even if the kit has no paving of its own
						const double Deep = Piece.Depth * Look.Rules.Width;
						const FVector UpperSide(Piece.X - FMath::Cos(Piece.Yaw) * Deep * 0.5, Piece.Y - FMath::Sin(Piece.Yaw) * Deep * 0.5, Look.Rules.Height - 1.0);
						Boxes.Emplace(FRotator(0.0, FMath::RadiansToDegrees(Piece.Yaw), 0.0), UpperSide, FVector(Deep, Piece.Along * Look.Rules.Width, BodyDepth));
					}
					const std::string Module = BcsLiving::PickModule(Look.Rules, Piece.Slot, Piece.Pick);
					if (!Module.empty())
					{
						Parts.FindOrAdd(BcsLivingLand::ToString(Module)).Emplace(FRotator(0.0, FMath::RadiansToDegrees(Piece.Yaw), 0.0), FVector(Piece.X, Piece.Y, Piece.Z), FVector(Piece.Depth, Piece.Along, 1.0));
					}
				}
			}
			AddMeshes(Parts, [&Look](const FString& Name, UStaticMesh*& Own)
			{
				const UBcsBuildingKit* Kit = Look.Kit.Get();
				const TObjectPtr<UStaticMesh>* Known = Kit ? Kit->Modules.Find(FName(*Name)) : nullptr;
				Own = Known ? Known->Get() : nullptr;
				return !Kit || Own;
			}, 0.35f);
		};

		if (!bDock)
		{
			AddWalls(Quay, BcsLiving::CutShore(Around, Quay.Rules.Width, Bridge, Tolerance, IsInside, IsHere), {});
		}
		else
		{
			BcsLiving::FQuayPaving Paving;
			Paving.Depth = [&IsInside](const BcsLiving::FQuayPoint& From, const BcsLiving::FQuayPoint& Into)
			{
				// Behind the zone the ground is not level any more
				double Deep = BcsLiving::DockDepth;
				while (Deep > BcsLiving::QuayDepth && !IsInside({ From.X + Into.X * Deep, From.Y + Into.Y * Deep }))
				{
					Deep -= 200.0;
				}
				return Deep;
			};
			Tile.Lines = BcsLiving::CutShore(Around, Quay.Rules.Width, Bridge, Tolerance, IsInside, IsHere);

			// Where a quay zone has its wall, that one stays. The same question as the quay itself asks, so both decide the same
			std::vector<BcsLiving::FShorePiece> Taken;
			BcsLiving::FQuayPaving Behind = Paving;
			Behind.bOnlyBehind = true;
			std::vector<BcsLiving::FShorePiece> Mine;
			BcsLiving::AppendShore(BcsLiving::CutShore(Around, Quay.Rules.Width, Bridge, Tolerance, IsInside, Anywhere), Mine);
			const auto IsMine = [&Mine](const BcsLiving::FQuayPoint& Place) { return BcsLiving::WayToShore(Mine, Place) < OnLine; };
			for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
			{
				if (Pair.Value.Use != BcsLivingZoneParts::Quay || !Pair.Value.Quay || !AreZonesNear(Built, Pair.Value))
				{
					continue;
				}
				const FBcsQuay& Other = *Pair.Value.Quay;
				const FName OtherZone = Pair.Key;
				const auto IsInOther = [this, OtherZone, &TileCorner](const BcsLiving::FQuayPoint& Place) { return IsPlaceInZone(OtherZone, TileCorner + FVector(Place.X, Place.Y, 0.0)); };
				std::vector<BcsLiving::FShorePiece> Walls;
				BcsLiving::AppendShore(BcsLiving::CutShore(Around, Other.Rules.Width, Bridge, Tolerance, IsInOther, Anywhere), Walls);
				if (Walls.empty())
				{
					continue;
				}
				const auto IsShared = [&](const BcsLiving::FQuayPoint& Place) { return IsMine(Place) && BcsLiving::WayToShore(Walls, Place) < OnLine && BcsLiving::WayToShore(Taken, Place) >= OnLine; };
				AddWalls(Other, BcsLiving::CutShore(Around, Other.Rules.Width, 0.0, Tolerance, IsShared, IsHere), Behind);
				Taken.insert(Taken.end(), Walls.begin(), Walls.end());
			}
			if (Taken.empty())
			{
				AddWalls(Quay, Tile.Lines, Paving);
			}
			else
			{
				const auto IsBare = [&](const BcsLiving::FQuayPoint& Place) { return IsMine(Place) && BcsLiving::WayToShore(Taken, Place) >= OnLine; };
				std::vector<BcsLiving::FShoreLine> Bare = BcsLiving::CutShore(Around, Quay.Rules.Width, 0.0, Tolerance, IsBare, IsHere);
				for (BcsLiving::FShoreLine& Line : Bare)
				{
					// The other wall goes on there, so none runs back into the land
					Line.bEndsAtStart = Line.bEndsAtStart && BcsLiving::WayToShore(Taken, Line.Points.front()) > Quay.Rules.Width;
					Line.bEndsAtEnd = Line.bEndsAtEnd && BcsLiving::WayToShore(Taken, Line.Points.back()) > Quay.Rules.Width;
				}
				AddWalls(Quay, Bare, Paving);
			}

			const FString ZoneName = GetZoneName(Zone);
			const BcsLiving::FShoreTest CanBuild = [&](const BcsLiving::FQuayPoint& Place) { return IsHere(Place) && IsInside(Place); };
			BcsLiving::FDockPlanner Planner(Around, CanBuild, Built.Radius > LargeDock, BcsLiving::DockSeed(static_cast<int64>(Key.X) * 100003 + Key.Y, Built.Arrangement), TownSystem->FindHarbourExtras(Quay.Style, ZoneName));
			TMap<FString, TArray<FTransform>> Parts;
			for (const BcsLiving::FDockPiece& Piece : Planner.Build(Tile.Lines))
			{
				const FString Name = BcsLivingLand::ToString(Piece.Name);
				Tile.Cranes += Name.Contains(TEXT("Crane")) ? 1 : 0;
				Parts.FindOrAdd(Name).Emplace(FRotator(0.0, FMath::RadiansToDegrees(Piece.Yaw), 0.0), FVector(Piece.X, Piece.Y, Quay.Rules.Height));
			}
			for (const TPair<FString, TArray<FTransform>>& Part : Parts)
			{
				for (const TPair<UStaticMesh*, TArray<int32>>& Group : TownSystem->SplitStructures(Part.Key, Quay.Style, ZoneName, Part.Value))
				{
					TMap<FString, TArray<FTransform>> Some;
					for (const int32 Index : Group.Value)
					{
						Some.FindOrAdd(Part.Key).Add(Part.Value[Index]);
					}
					AddMeshes(Some, [&Group](const FString&, UStaticMesh*& Own)
					{
						Own = Group.Key;
						return true;
					}, static_cast<float>(BcsLiving::Hash01(Key.X, Key.Y, 61)));
				}
			}

			if (!Quay.Free.Contains(Key))
			{
				TArray<FVector>& Circles = Quay.Free.FindOrAdd(Key);
				for (const BcsLiving::FShoreLine& Line : Tile.Lines)
				{
					// From the edge to behind the sheds
					constexpr double Step = 3600.0;
					const double Length = BcsLiving::ShoreLength(Line);
					const int32 Count = FMath::Max(1, FMath::CeilToInt(Length / Step));
					for (int32 Index = 0; Index < Count; ++Index)
					{
						const BcsLiving::FQuayPoint From = BcsLiving::PlaceOnShore(Line, Length * Index / Count);
						const BcsLiving::FQuayPoint To = BcsLiving::PlaceOnShore(Line, Length * (Index + 1) / Count);
						const FVector Along = FVector(To.X - From.X, To.Y - From.Y, 0.0).GetSafeNormal();
						Circles.Emplace(TileCorner.X + (From.X + To.X) * 0.5 - Along.Y * 2400.0, TileCorner.Y + (From.Y + To.Y) * 0.5 + Along.X * 2400.0, 3800.0);
					}
				}
				Quay.bFreeChanged = Quay.bFreeChanged || Circles.Num() > 0;
			}
		}
		if (TryLater(Key))
		{
			continue;
		}
		Tile.bBuilt = true;
		--Quay.Missing;
		++BuiltNow;
		if (Boxes.Num() > 0)
		{
			UBcsQuayGround* Ground = NewObject<UBcsQuayGround>(this, NAME_None, RF_Transient);
			Ground->SetBoxes(Boxes);
			Ground->SetupAttachment(GetRootComponent());
			Ground->SetWorldLocation(FVector(TileCorner.X, TileCorner.Y, SeaLevel));
			Ground->RegisterComponent();
			Tile.Ground.Add(Ground);
		}
	}
	if (Quay.bFreeChanged && Quay.Missing == 0)
	{
		// Once for all tiles, because houses and trees around are made again for it
		Quay.bFreeChanged = false;
		TArray<FVector> Circles;
		for (const TPair<FIntPoint, TArray<FVector>>& Pair : Quay.Free)
		{
			Circles.Append(Pair.Value);
		}
		TownSystem->KeepAllFree(BcsLivingZoneParts::SourceOf(Zone), Circles);
	}
}

bool ABcsLivingWorldActor::ReadQuayWalls(const FVector& Location, BcsLiving::FTownWalls& Out) const
{
	using namespace BcsLivingQuayParts;
	constexpr double Reach = 60000.0;
	TArray<FName> Zones;
	for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		if (Pair.Value.Use == BcsLivingZoneParts::Quay && Pair.Value.Quay && FVector::Dist2D(Pair.Value.Center, Location) < ReachOf(Pair.Value) + Reach)
		{
			Zones.Add(Pair.Key);
		}
	}
	if (Zones.Num() == 0)
	{
		return true;
	}
	TArray<FVector> Points;
	FVector Corner = FVector::ZeroVector;
	double Size = 0.0;
	bool bReady = ReadCoastLines(Location, Points, Corner, Size);
	if (Size <= 0.0)
	{
		return false;
	}
	const FVector Middle = Corner + FVector(-0.5 * Size, 0.5 * Size, 0.0);
	const int32 Tiles = FMath::CeilToInt(Reach / Size);
	for (int32 North = -Tiles; North <= Tiles; ++North)
	{
		for (int32 East = -Tiles; East <= Tiles; ++East)
		{
			double Same = 0.0;
			// Asking loads them, so all of them are asked before giving up
			bReady = ReadCoastLines(Middle + FVector(North * Size, East * Size, 0.0), Points, Corner, Same) && bReady;
			for (int32 Index = 0; Index + 1 < Points.Num(); Index += 2)
			{
				Out.Shore.push_back({ { Points[Index + 1].X, Points[Index + 1].Y }, { Points[Index].X, Points[Index].Y } });
			}
		}
	}
	if (!bReady)
	{
		return false;
	}
	bool bAnyFound = false;
	for (const FName Zone : Zones)
	{
		const FBcsQuay& Quay = *BuiltZones[Zone].Quay;
		const bool bFound = BuiltZones[Zone].bFound;
		if (bFound && bAnyFound)
		{
			// The first one has brought all of them, walls go on from one field to the next
			continue;
		}
		bAnyFound = bAnyFound || bFound;
		const auto IsInside = [this, Zone, bFound, &Location](const BcsLiving::FQuayPoint& Place)
		{
			const FVector Here(Place.X, Place.Y, Location.Z);
			return bFound ? IsPlaceOnFoundQuay(Here) : IsPlaceInZone(Zone, Here);
		};
		const std::vector<BcsLiving::FShoreLine> Lines = BcsLiving::CutShore(Out.Shore, Quay.Rules.Width, Bridge, Tolerance, IsInside, [](const BcsLiving::FQuayPoint&) { return true; });
		if (!Lines.empty())
		{
			Out.Height = Quay.Rules.Height;
		}
		Out.Lines.insert(Out.Lines.end(), Lines.begin(), Lines.end());
	}
	return true;
}

bool ABcsLivingWorldActor::FindDockBerth(const FVector& Near, double Heading, double Range, double HalfLength, double HalfWidth, FVector& OutLocation, double& OutYaw) const
{
	double Best = Range;
	bool bFound = false;
	for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		if (Pair.Value.Use != BcsLivingZoneParts::Dock || !Pair.Value.Quay)
		{
			continue;
		}
		for (const TPair<FIntPoint, BcsLivingQuayParts::FQuayTile>& Tile : Pair.Value.Quay->Tiles)
		{
			for (const BcsLiving::FShoreLine& Line : Tile.Value.Lines)
			{
				for (const BcsLiving::FTownPlan& Plan : BcsLiving::DockBerths(Line))
				{
					FVector Place;
					double Yaw = 0.0;
					if (TownSystem->FindBerthAt(Plan, Tile.Value.Corner, Near, Heading, HalfLength, HalfWidth, Place, Yaw) && FVector::Dist2D(Place, Near) < Best)
					{
						Best = FVector::Dist2D(Place, Near);
						bFound = true;
						OutLocation = Place;
						OutYaw = Yaw;
					}
				}
			}
		}
	}
	return bFound;
}

void ABcsLivingWorldActor::ClearQuay(FName Zone, FBcsBuiltZone& Built)
{
	if (!Built.Quay)
	{
		return;
	}
	for (TPair<FIntPoint, BcsLivingQuayParts::FQuayTile>& Tile : Built.Quay->Tiles)
	{
		Tile.Value.Clear();
	}
	Built.Quay.Reset();
	SetQuayZone(Zone, 0.0);
	if (Built.bFound)
	{
		FoundChanges.Add(Built.Center);
	}
	else if (Built.Use == BcsLivingZoneParts::Quay)
	{
		TownSystem->RenewTowns(Built.Center, Built.Radius * 6.0);
	}
}

void ABcsLivingWorldActor::RenewDock(FBcsBuiltZone& Built)
{
	for (TPair<FIntPoint, BcsLivingQuayParts::FQuayTile>& Tile : Built.Quay->Tiles)
	{
		Tile.Value.Clear();
	}
	Built.Quay->Tiles.Reset();
	NextQuays = 0.0;
}

void ABcsLivingWorldActor::RebuildQuays()
{
	TArray<FName> Known;
	for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		// Moles are made of the same structures as harbours
		if (Pair.Value.Quay || Pair.Value.Meshes.Num() > 0)
		{
			Known.Add(Pair.Key);
		}
	}
	for (const FName Zone : Known)
	{
		ClearBuildZone(Zone);
	}
	NextZones = 0.0;
}

FString ABcsLivingWorldActor::DescribeQuay(const FBcsBuiltZone& Built) const
{
	int32 Tiles = 0;
	int32 Pieces = 0;
	int32 Cranes = 0;
	for (const TPair<FIntPoint, BcsLivingQuayParts::FQuayTile>& Tile : Built.Quay->Tiles)
	{
		Tiles += Tile.Value.Pieces > 0 ? 1 : 0;
		Pieces += Tile.Value.Pieces;
		Cranes += Tile.Value.Cranes;
	}
	const FString Kit = Built.Quay->Kit.IsValid() ? Built.Quay->Kit->GetName() : FString(TEXT("built-in parts"));
	const bool bDock = Built.Use == BcsLivingZoneParts::Dock;
	const FString Dock = bDock ? FString::Printf(TEXT(", %d cranes"), Cranes) : FString();
	return FString::Printf(TEXT("%s, %d parts on %d map tiles within %.1f km%s, %d tiles still missing"), *Kit, Pieces, Tiles, bDock ? FMath::Max(QuayRange, static_cast<float>(TownSystem->TownRange)) : QuayRange, *Dock, Built.Quay->Missing);
}
