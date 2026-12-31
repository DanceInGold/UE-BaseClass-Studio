// Quay walls in build zones: along the line between land and water, made of the modules of a building kit. The world system
// takes the beach away below them (SetQuayZone) and knows the line (GetCoastLines), QuayLayout.h says where every part goes.
#include "BcsBuildingKit.h"
#include "BcsLivingTowns.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "BcsQuayGround.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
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
	/** Pauses between two steps, in seconds: as long as something is missing, and afterwards. */
	constexpr double Busy = 0.1;
	constexpr double Idle = 1.0;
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
	if (Chosen >= 0)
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
}

void ABcsLivingWorldActor::UpdateQuays()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextQuays)
	{
		return;
	}
	NextQuays = Now + BcsLivingQuayParts::Idle;
	for (TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		if (Pair.Value.Quay)
		{
			UpdateQuay(Pair.Key, Pair.Value);
			if (Pair.Value.Quay->Missing > 0)
			{
				NextQuays = Now + BcsLivingQuayParts::Busy;
			}
		}
	}
}

void ABcsLivingWorldActor::UpdateQuay(FName Zone, FBcsBuiltZone& Built)
{
	using namespace BcsLivingQuayParts;
	FBcsQuay& Quay = *Built.Quay;
	Quay.Missing = 0;
	const double Range = FMath::Clamp(static_cast<double>(QuayRange), 0.1, 10.0) * 100000.0;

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
	if (FVector::Dist2D(Built.Center, ShipLocation) > Range + Built.Radius * 6.0)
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
			if (Distance <= Range && (!Known || !Known->bBuilt))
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
	for (int32 Asked = 0; Asked < Wanted.Num() && Asked < MostAsked && BuiltNow < MostBuilt; ++Asked)
	{
		const FIntPoint Key = Wanted[Asked].Value;
		if (!Read(Key).bRead)
		{
			continue;
		}
		if (Quay.Tiles[Key].Shore.empty())
		{
			// Nothing but land or water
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

		const auto IsInside = [this, Zone, &TileCorner](const BcsLiving::FQuayPoint& Place) { return IsPlaceInZone(Zone, TileCorner + FVector(Place.X, Place.Y, 0.0)); };
		const auto IsHere = [Size](const BcsLiving::FQuayPoint& Place) { return Place.X <= 0.0 && Place.X > -Size && Place.Y >= 0.0 && Place.Y < Size; };
		TMap<FString, TArray<FTransform>> Parts;
		TArray<FTransform> Boxes;
		int32 Number = 0;
		for (const BcsLiving::FShoreLine& Line : BcsLiving::CutShore(Around, Quay.Rules.Width, Bridge, Tolerance, IsInside, IsHere))
		{
			const auto Room = [&Around](const BcsLiving::FQuayPoint& From, const BcsLiving::FQuayPoint& Into) { return BcsLiving::LandBehind(Around, From, Into, BcsLiving::QuayReach * 2.0); };
			for (const BcsLiving::FQuayPiece& Piece : BcsLiving::LayoutQuay(Quay.Rules, Line, Key.X * 31 + Key.Y * 7 + Number++, Room))
			{
				if (Piece.Slot == BcsLiving::ESlot::QuayDeck)
				{
					// Carries even if the kit has no paving of its own
					const double Deep = Piece.Depth * Quay.Rules.Width;
					const FVector UpperSide(Piece.X - FMath::Cos(Piece.Yaw) * Deep * 0.5, Piece.Y - FMath::Sin(Piece.Yaw) * Deep * 0.5, Quay.Rules.Height - 1.0);
					Boxes.Emplace(FRotator(0.0, FMath::RadiansToDegrees(Piece.Yaw), 0.0), UpperSide, FVector(Deep, Piece.Along * Quay.Rules.Width, BodyDepth));
				}
				const std::string Module = BcsLiving::PickModule(Quay.Rules, Piece.Slot, Piece.Pick);
				if (!Module.empty())
				{
					Parts.FindOrAdd(BcsLivingLand::ToString(Module)).Emplace(FRotator(0.0, FMath::RadiansToDegrees(Piece.Yaw), 0.0), FVector(Piece.X, Piece.Y, Piece.Z), FVector(Piece.Depth, Piece.Along, 1.0));
				}
			}
		}
		FQuayTile& Tile = Quay.Tiles[Key];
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
		for (const TPair<FString, TArray<FTransform>>& Part : Parts)
		{
			UStaticMesh* Own = nullptr;
			if (const UBcsBuildingKit* Kit = Quay.Kit.Get())
			{
				const TObjectPtr<UStaticMesh>* Known = Kit->Modules.Find(FName(*Part.Key));
				Own = Known ? Known->Get() : nullptr;
				if (!Own)
				{
					continue;
				}
			}
			TArray<float> Data;
			for (int32 Index = 0; Index < Part.Value.Num(); ++Index)
			{
				Data.Append({ 0.35f, 0.5f, BcsLiving::PackRegion(Quay.Style, 0.4f) });
			}
			if (UInstancedStaticMeshComponent* Mesh = AddInstances(Part.Key, Built.Material.Get(), FVector(TileCorner.X, TileCorner.Y, SeaLevel), Part.Value, &Data, 3, nullptr, Own))
			{
				Mesh->RegisterComponent();
				Tile.Meshes.Add(Mesh);
				Tile.Pieces += Part.Value.Num();
			}
		}
	}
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
	for (const TPair<FIntPoint, BcsLivingQuayParts::FQuayTile>& Tile : Built.Quay->Tiles)
	{
		Tiles += Tile.Value.Pieces > 0 ? 1 : 0;
		Pieces += Tile.Value.Pieces;
	}
	const FString Kit = Built.Quay->Kit.IsValid() ? Built.Quay->Kit->GetName() : FString(TEXT("built-in parts"));
	return FString::Printf(TEXT("%s, %d parts on %d map tiles within %.1f km, %d tiles still missing"), *Kit, Pieces, Tiles, QuayRange, Built.Quay->Missing);
}
