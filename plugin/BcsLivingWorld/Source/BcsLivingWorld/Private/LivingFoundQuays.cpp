// Quays and harbours in towns that nobody has drawn: reads the shore around the ship field by field, QuayFinder.h says what people have built
// there. Every field with a quay becomes two build zones, one for the walls and one for the harbours on them, and from then on they are
// treated like those of the app. Zones of the app come first.
#include "BcsLivingTowns.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Interfaces/IPluginManager.h"
#include "LivingZoneParts.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "QuayFinder.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace BcsLivingFoundParts
{
	/** A field is this many map tiles wide, and this many more are read on every side, so neighbors judge the same shore alike. */
	constexpr int32 Tiles = 4;
	constexpr int32 Border = 3;
	/** Time for reading in one frame, in seconds. */
	constexpr double Budget = 0.001;
	/** So long the land may take to load, afterwards what is known has to do. In seconds. */
	constexpr double MostWait = 30.0;
	/** Higher land than this right behind the shore is no quay, in cm. */
	constexpr double MostHeight = 1000.0;
	constexpr double LookBehind = 4000.0;
	/** A harbour zone reaches this far around the walls, in cm. */
	constexpr double PortReach = 10000.0;
	/** Size of a harbour zone in cm: says how many harbours a field gets, two. */
	constexpr double PortRadius = 75000.0;
	/** The zones of the app this near a field are looked at, in cm. */
	constexpr double ZonesAround = 2000000.0;
	constexpr double EarthWidth = 4007501668.0;

	struct FTownAtWater
	{
		FString Name;
		double Latitude = 0.0;
		double Longitude = 0.0;
		double Population = 0.0;
	};

	/** The list is read once, when the first ship comes near land. */
	const TArray<FTownAtWater>& GetTowns()
	{
		static TArray<FTownAtWater> Towns;
		static bool bRead = false;
		if (bRead)
		{
			return Towns;
		}
		bRead = true;
		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BcsLivingWorld"));
		FString Text;
		TSharedPtr<FJsonObject> Root;
		const TArray<TSharedPtr<FJsonValue>>* Places = nullptr;
		if (Plugin.IsValid() && FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetBaseDir(), TEXT("Resources"), TEXT("coast-towns.json"))))
		{
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
			if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
			{
				Root->TryGetArrayField(TEXT("orte"), Places);
			}
		}
		if (!Places)
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("The list of towns at the water is missing or cannot be read, no quays are found by themselves."));
			return Towns;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Places)
		{
			const TArray<TSharedPtr<FJsonValue>>& Fields = Value->AsArray();
			if (Fields.Num() >= 4)
			{
				FTownAtWater Town;
				Town.Name = Fields[0]->AsString();
				Town.Latitude = Fields[1]->AsNumber();
				Town.Longitude = Fields[2]->AsNumber();
				Town.Population = Fields[3]->AsNumber();
				Towns.Add(Town);
			}
		}
		return Towns;
	}

	/** Whether a zone of the app may touch a field. Long and narrow ones reach farther than a circle of the same size. */
	bool ReachesField(const FVector& Center, double Radius, const FVector& Middle)
	{
		return FVector::Dist2D(Center, Middle) < Radius * 6.0 + 250000.0;
	}

	FName TownName(int32 Index)
	{
		return FName(*FString::Printf(TEXT("AutoTown_%d"), Index));
	}
}

struct FBcsFoundShore
{
	struct FNearTown
	{
		int32 Index = 0;
		FVector Middle = FVector::ZeroVector;
		double Reach = 0.0;
	};
	FIntPoint Key = FIntPoint(0, 0);
	FName Quay;
	FName Port;
	/** Southwest corner and width in cm. All shore below counts from there. */
	FVector Corner = FVector::ZeroVector;
	double Size = 0.0;
	double TileSize = 0.0;
	/** How much larger the map is here than the ground. */
	double Stretch = 1.0;
	TArray<FNearTown> Towns;
	/** The nearest of them. */
	int32 Town = INDEX_NONE;
	/** Middles of map tiles that are still to be read. */
	TArray<FVector> Waiting;
	std::vector<BcsLiving::FShorePiece> Shore;
	/** What looks like a quay inside the field, with and without the parts that belong to zones of the app. */
	std::vector<BcsLiving::FShorePiece> Found;
	std::vector<BcsLiving::FShorePiece> Walls;
	TArray<FVector> Ground;
	uint32 Zones = 0;
	double GiveUpAt = 0.0;
	double NextTry = 0.0;
	double Length = 0.0;
	bool bDone = false;

	/** So near the line of a wall a place is part of it, a little more than the bends that were left out. In cm. */
	static constexpr double OnEdge = 120.0;
	FVector Middle() const { return Corner + FVector(Size * 0.5, Size * 0.5, 0.0); }
	BcsLiving::FQuayPoint ToLocal(const FVector& Place) const { return { Place.X - Corner.X, Place.Y - Corner.Y }; }
	FVector ToWorld(const BcsLiving::FQuayPoint& Place) const { return FVector(Corner.X + Place.X, Corner.Y + Place.Y, Corner.Z); }
	bool IsNear(const BcsLiving::FQuayPoint& Place, double Way) const { return Place.X > -Way && Place.Y > -Way && Place.X < Size + Way && Place.Y < Size + Way; }
};

uint32 ABcsLivingWorldActor::HashZonesAt(const FVector& Location) const
{
	TArray<FName> Zones;
	TArray<FName> Uses;
	TArray<FVector> Centers;
	TArray<double> Radii;
	uint32 Hash = 0;
	ReadBuildZones(Location, BcsLivingFoundParts::ZonesAround, Zones, Uses, Centers, Radii);
	for (int32 Index = 0; Index < Zones.Num() && Index < Uses.Num() && Index < Centers.Num() && Index < Radii.Num(); ++Index)
	{
		if (!BcsLivingFoundParts::ReachesField(Centers[Index], Radii[Index], Location))
		{
			continue;
		}
		Hash = HashCombine(Hash, HashCombine(GetTypeHash(Zones[Index]), GetTypeHash(Uses[Index])));
		Hash = HashCombine(Hash, HashCombine(GetTypeHash(FMath::RoundToInt64((Centers[Index].X + Centers[Index].Y) / 100.0)), GetTypeHash(FMath::RoundToInt64(Radii[Index]))));
	}
	return Hash;
}

void ABcsLivingWorldActor::CollectFoundShores()
{
	using namespace BcsLivingFoundParts;
	TArray<FVector> Points;
	FVector Corner = FVector::ZeroVector;
	double TileSize = 0.0;
	ReadCoastLines(ShipLocation, Points, Corner, TileSize);
	if (TileSize <= 0.0 || WorldWidth <= 0.0)
	{
		return;
	}
	const double Size = TileSize * Tiles;
	const double Range = FMath::Max(static_cast<double>(TownSystem->TownRange), static_cast<double>(QuayRange)) * 100000.0;
	for (auto It = FoundShores.CreateIterator(); It; ++It)
	{
		if (FVector::Dist2D(It.Value()->Middle(), ShipLocation) > Range * 1.3 + Size)
		{
			FoundZones.Remove(It.Value()->Quay);
			FoundZones.Remove(It.Value()->Port);
			It.RemoveCurrent();
		}
	}

	// Towns whose houses may reach a field
	const double Shrink = FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(ShipLatitude)));
	const double Stretch = WorldWidth / EarthWidth / Shrink;
	TArray<FBcsFoundShore::FNearTown> Near;
	const TArray<FTownAtWater>& Towns = GetTowns();
	for (int32 Index = 0; Index < Towns.Num(); ++Index)
	{
		const FTownAtWater& Town = Towns[Index];
		const double Reach = BcsLiving::TownReach(Town.Population) * Stretch;
		const double Degrees = (Range + Size * 2.0 + Reach) / (WorldWidth / 360.0);
		if (FMath::Abs(std::remainder(Town.Longitude - ShipLongitude, 360.0)) > Degrees || FMath::Abs(Town.Latitude - ShipLatitude) > Degrees)
		{
			continue;
		}
		FBcsFoundShore::FNearTown Found;
		Found.Index = Index;
		Found.Reach = Reach;
		if (ToWorld(Town.Latitude, Town.Longitude, Found.Middle))
		{
			Found.Middle = ToNearest(Found.Middle);
			Near.Add(Found);
		}
	}
	if (Near.Num() == 0)
	{
		return;
	}

	// The corner is the northwest one of a tile, a field counts from the southwest
	const FIntPoint Here(FMath::FloorToInt(FMath::RoundToDouble(Corner.X / TileSize - 1.0) / Tiles), FMath::FloorToInt(FMath::RoundToDouble(Corner.Y / TileSize) / Tiles));
	const FVector Origin = Corner - FVector(TileSize * (FMath::RoundToDouble(Corner.X / TileSize) - static_cast<double>(Here.X) * Tiles), TileSize * (FMath::RoundToDouble(Corner.Y / TileSize) - static_cast<double>(Here.Y) * Tiles), 0.0);
	const int32 Steps = FMath::CeilToInt(Range / Size) + 1;
	for (int32 North = -Steps; North <= Steps; ++North)
	{
		for (int32 East = -Steps; East <= Steps; ++East)
		{
			const FIntPoint Key(Here.X + North, Here.Y + East);
			const FVector FieldCorner = Origin + FVector(North * Size, East * Size, 0.0);
			const FVector Middle = FieldCorner + FVector(Size * 0.5, Size * 0.5, 0.0);
			if (FoundShores.Contains(Key) || FVector::Dist2D(Middle, ShipLocation) > Range + Size * 0.5)
			{
				continue;
			}
			const TSharedPtr<FBcsFoundShore> Shore = MakeShared<FBcsFoundShore>();
			for (const FBcsFoundShore::FNearTown& Town : Near)
			{
				if (FVector::Dist2D(Town.Middle, Middle) < Town.Reach + Size * 0.75)
				{
					Shore->Towns.Add(Town);
				}
			}
			if (Shore->Towns.Num() == 0)
			{
				continue;
			}
			Shore->Key = Key;
			Shore->Quay = FName(*FString::Printf(TEXT("AutoQuay_%d_%d"), Key.X, Key.Y));
			Shore->Port = FName(*FString::Printf(TEXT("AutoPort_%d_%d"), Key.X, Key.Y));
			Shore->Corner = FVector(FieldCorner.X, FieldCorner.Y, SeaLevel);
			Shore->Size = Size;
			Shore->TileSize = TileSize;
			Shore->Stretch = Stretch;
			for (int32 X = -Border; X < Tiles + Border; ++X)
			{
				for (int32 Y = -Border; Y < Tiles + Border; ++Y)
				{
					Shore->Waiting.Add(Shore->Corner + FVector((X + 0.5) * TileSize, (Y + 0.5) * TileSize, 0.0));
				}
			}
			FoundShores.Add(Key, Shore);
		}
	}
}

bool ABcsLivingWorldActor::StepFoundShore(FBcsFoundShore& Shore, double Until)
{
	using namespace BcsLivingFoundParts;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < Shore.NextTry)
	{
		return false;
	}
	if (Shore.GiveUpAt <= 0.0)
	{
		Shore.GiveUpAt = Now + MostWait;
	}
	TArray<FVector> Points;
	for (int32 Index = Shore.Waiting.Num() - 1; Index >= 0; --Index)
	{
		FVector Corner = FVector::ZeroVector;
		double Same = 0.0;
		// Asking loads them
		if (ReadCoastLines(Shore.Waiting[Index], Points, Corner, Same))
		{
			for (int32 Point = 0; Point + 1 < Points.Num(); Point += 2)
			{
				// The world system walks with the land on the left, the finder with the land on the right
				Shore.Shore.push_back({ Shore.ToLocal(Points[Point + 1]), Shore.ToLocal(Points[Point]) });
			}
			Shore.Waiting.RemoveAtSwap(Index);
		}
		if (FPlatformTime::Seconds() > Until)
		{
			break;
		}
	}
	if (Shore.Waiting.Num() > 0)
	{
		// Without the map nothing can be said, so there is no giving up here. Others may go on meanwhile
		Shore.NextTry = Now + 0.1;
		return false;
	}

	bool bKnown = true;
	const auto Fits = [this, &Shore, &bKnown](const BcsLiving::FQuayPoint& Place)
	{
		const FVector Here = Shore.ToWorld(Place);
		if (!Shore.Towns.ContainsByPredicate([&Here](const FBcsFoundShore::FNearTown& Town) { return FVector::Dist2D(Town.Middle, Here) < Town.Reach; }))
		{
			return false;
		}
		// The highest ground a little behind the shore in any direction: at a cliff one of them is already on top of it
		double Most = 0.0;
		for (int32 Index = 0; Index < 8; ++Index)
		{
			const double Angle = UE_DOUBLE_PI * 0.25 * Index;
			double Height = 0.0;
			double ToShore = 0.0;
			if (!ReadGround(Here + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * LookBehind, Height, ToShore))
			{
				bKnown = bKnown && !Shore.IsNear(Place, 0.0);
				return true;
			}
			Most = FMath::Max(Most, Height);
		}
		return Most < MostHeight;
	};
	const std::vector<BcsLiving::FShoreLine> Lines = BcsLiving::FindQuays(Shore.Shore, Shore.Stretch, Fits);
	if (!bKnown && Now < Shore.GiveUpAt)
	{
		// The land there is still being built
		Shore.NextTry = Now + 1.0;
		return false;
	}
	Shore.Found = BcsLiving::ShoreAlong(Lines, Shore.Shore, Shore.Stretch);
	std::erase_if(Shore.Found, [&Shore](BcsLiving::FShorePiece& Edge) { return !BcsLiving::ClipToSquare(Edge, { 0.0, 0.0 }, Shore.Size); });
	if (!Shore.Found.empty())
	{
		double Nearest = 1.0e18;
		for (const FBcsFoundShore::FNearTown& Town : Shore.Towns)
		{
			// A large town reaches farther than a small one
			const double Way = FVector::Dist2D(Town.Middle, Shore.ToWorld(Shore.Found.front().A)) / Town.Reach;
			if (Way < Nearest)
			{
				Nearest = Way;
				Shore.Town = Town.Index;
			}
		}
	}
	CutFoundShore(Shore);
	Shore.bDone = true;
	return true;
}

void ABcsLivingWorldActor::CutFoundShore(FBcsFoundShore& Shore)
{
	using namespace BcsLivingFoundParts;
	Shore.Zones = HashZonesAt(Shore.Middle());
	Shore.Walls.clear();
	Shore.Ground.Reset();
	Shore.Length = 0.0;
	FoundZones.Remove(Shore.Quay);
	FoundZones.Remove(Shore.Port);
	if (Shore.Found.empty())
	{
		return;
	}
	TArray<FName> Zones;
	TArray<FName> Uses;
	TArray<FVector> Centers;
	TArray<double> Radii;
	ReadBuildZones(Shore.Middle(), ZonesAround, Zones, Uses, Centers, Radii);
	// A harbour or a town of the app may stand on a found quay, everything else brings its own shore or wants none
	TArray<FName> Others;
	for (int32 Index = 0; Index < Zones.Num() && Index < Uses.Num(); ++Index)
	{
		const bool bNear = Index < Centers.Num() && Index < Radii.Num() && ReachesField(Centers[Index], Radii[Index], Shore.Middle());
		if (bNear && Uses[Index] != BcsLivingZoneParts::Harbour && Uses[Index] != FName(TEXT("Town")))
		{
			Others.Add(Zones[Index]);
		}
	}
	for (const BcsLiving::FShorePiece& Edge : Shore.Found)
	{
		const int32 Count = Others.Num() > 0 ? FMath::Max(1, FMath::CeilToInt(BcsLiving::QuayWay(Edge.A, Edge.B) / BcsLiving::DockSlot)) : 1;
		const auto At = [&Edge, Count](int32 Number) { return BcsLiving::FQuayPoint{ Edge.A.X + (Edge.B.X - Edge.A.X) * Number / Count, Edge.A.Y + (Edge.B.Y - Edge.A.Y) * Number / Count }; };
		int32 First = 0;
		for (int32 Number = 0; Number <= Count; ++Number)
		{
			const BcsLiving::FQuayPoint A = At(Number);
			const BcsLiving::FQuayPoint B = At(Number + 1);
			const FVector Middle = Shore.ToWorld({ (A.X + B.X) * 0.5, (A.Y + B.Y) * 0.5 });
			const bool bFree = Number < Count && !Others.ContainsByPredicate([this, &Middle](FName Other) { return IsPlaceInZone(Other, Middle); });
			if (!bFree)
			{
				if (Number > First)
				{
					Shore.Walls.push_back({ At(First), A });
				}
				First = Number + 1;
			}
		}
	}
	for (const BcsLiving::FShorePiece& Wall : Shore.Walls)
	{
		Shore.Length += BcsLiving::QuayWay(Wall.A, Wall.B);
		for (const BcsLiving::FQuayPoint& Corner : BcsLiving::QuayGround(Wall, Shore.Shore))
		{
			Shore.Ground.Add(Shore.ToWorld(Corner));
		}
	}
	if (!Shore.Walls.empty())
	{
		const TSharedPtr<FBcsFoundShore> Known = FoundShores.FindRef(Shore.Key);
		FoundZones.Add(Shore.Quay, Known);
		FoundZones.Add(Shore.Port, Known);
	}
}

void ABcsLivingWorldActor::UpdateFoundQuays()
{
	using namespace BcsLivingFoundParts;
	if (!bFindQuays || !bUseZones || !CanFindQuays() || !TownSystem->IsSystemOn())
	{
		if (FoundShores.Num() > 0 || FoundTowns.Num() > 0)
		{
			ClearFoundQuays();
			NextZones = 0.0;
			return;
		}
		RenewFoundTowns();
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextFound)
	{
		NextFound = Now + 1.0;
		CollectFoundShores();
		for (const TPair<FIntPoint, TSharedPtr<FBcsFoundShore>>& Pair : FoundShores)
		{
			FBcsFoundShore& Shore = *Pair.Value;
			if (Shore.bDone && !Shore.Found.empty() && Shore.Zones != HashZonesAt(Shore.Middle()))
			{
				// The app has changed a zone around. What stands here goes first, UpdateBuildZones brings it back in its new shape
				ClearBuildZone(Shore.Port);
				ClearBuildZone(Shore.Quay);
				CutFoundShore(Shore);
				NextZones = 0.0;
			}
		}
		UpdateFoundTowns();
	}
	TArray<FBcsFoundShore*> Open;
	for (const TPair<FIntPoint, TSharedPtr<FBcsFoundShore>>& Pair : FoundShores)
	{
		if (!Pair.Value->bDone)
		{
			Open.Add(Pair.Value.Get());
		}
	}
	if (Open.Num() == 0)
	{
		RenewFoundTowns();
		return;
	}
	Open.Sort([this](const FBcsFoundShore& A, const FBcsFoundShore& B) { return FVector::DistSquared2D(A.Middle(), ShipLocation) < FVector::DistSquared2D(B.Middle(), ShipLocation); });
	const double Until = FPlatformTime::Seconds() + Budget;
	for (FBcsFoundShore* Shore : Open)
	{
		if (StepFoundShore(*Shore, Until) && !Shore->Walls.empty())
		{
			NextZones = 0.0;
		}
		if (FPlatformTime::Seconds() > Until)
		{
			break;
		}
	}
}

void ABcsLivingWorldActor::RenewFoundTowns()
{
	for (const TPair<FName, TSharedPtr<FBcsFoundShore>>& Pair : FoundZones)
	{
		if (FoundChanges.Num() == 0 || !BuiltZones.Contains(Pair.Key))
		{
			return;
		}
	}
	// All at once: planning a large town anew takes a while
	for (const FVector& Place : FoundChanges)
	{
		TownSystem->RenewTownsAt(Place, 250000.0);
	}
	FoundChanges.Reset();
}

void ABcsLivingWorldActor::UpdateFoundTowns()
{
	using namespace BcsLivingFoundParts;
	TSet<int32> Wanted;
	for (const TPair<FName, TSharedPtr<FBcsFoundShore>>& Pair : FoundZones)
	{
		Wanted.Add(Pair.Value->Town);
	}
	TSet<FName> Gone = FoundTowns;
	for (const int32 Index : Wanted)
	{
		if (!GetTowns().IsValidIndex(Index))
		{
			continue;
		}
		const FTownAtWater& Town = GetTowns()[Index];
		const FName Source = TownName(Index);
		FVector Location = FVector::ZeroVector;
		int32 Style = 0;
		// The list of settlements has most large towns already
		const double Way = TownSystem->FindSettlement(Town.Latitude, Town.Longitude, Style);
		if (Way < FMath::Max(3.0, BcsLiving::TownReach(Town.Population) / 200000.0) || !ToWorld(Town.Latitude, Town.Longitude, Location))
		{
			continue;
		}
		Location = ToNearest(Location);
		TArray<FName> Zones;
		TArray<FName> Uses;
		TArray<FVector> Centers;
		TArray<double> Radii;
		ReadBuildZones(Location, 300000.0, Zones, Uses, Centers, Radii);
		if (Uses.Contains(BcsLivingZoneParts::Harbour) || Uses.Contains(FName(TEXT("Town"))))
		{
			// The app has a town here
			continue;
		}
		Gone.Remove(Source);
		if (!FoundTowns.Contains(Source))
		{
			FBcsTownOrder Order;
			Order.Name = Town.Name;
			Order.Location = Location;
			Order.Population = Town.Population;
			Order.Style = static_cast<EBcsTownStyle>(Style);
			Order.bPort = true;
			TownSystem->BuildTown(Source, Order);
			FoundTowns.Add(Source);
		}
	}
	for (const FName Source : Gone)
	{
		TownSystem->RemoveTown(Source);
		FoundTowns.Remove(Source);
	}
}

void ABcsLivingWorldActor::AddFoundZones(TArray<FName>& Zones, TArray<FName>& Uses, TArray<FVector>& Centers, TArray<double>& Radii) const
{
	// Both lists are read side by side, so they have to be equally long
	const int32 Count = FMath::Min(FMath::Min(Zones.Num(), Uses.Num()), FMath::Min(Centers.Num(), Radii.Num()));
	Zones.SetNum(Count);
	Uses.SetNum(Count);
	Centers.SetNum(Count);
	Radii.SetNum(Count);
	// All walls before the harbours that stand on them
	for (const bool bPorts : { false, true })
	{
		for (const TPair<FName, TSharedPtr<FBcsFoundShore>>& Pair : FoundZones)
		{
			const FBcsFoundShore& Shore = *Pair.Value;
			if ((Pair.Key == Shore.Port) != bPorts)
			{
				continue;
			}
			Zones.Add(Pair.Key);
			Uses.Add(bPorts ? BcsLivingZoneParts::Harbour : BcsLivingZoneParts::Quay);
			Centers.Add(Shore.Middle());
			Radii.Add(bPorts ? BcsLivingFoundParts::PortRadius : Shore.Size * 0.5);
		}
	}
}

TOptional<bool> ABcsLivingWorldActor::IsPlaceInFound(FName Zone, const FVector& Location) const
{
	using namespace BcsLivingFoundParts;
	const TSharedPtr<FBcsFoundShore>* Known = FoundZones.Find(Zone);
	if (!Known)
	{
		return TOptional<bool>();
	}
	const FBcsFoundShore& Shore = **Known;
	const BcsLiving::FQuayPoint Place = Shore.ToLocal(Location);
	if (Zone == Shore.Quay)
	{
		return Shore.IsNear(Place, FBcsFoundShore::OnEdge) && BcsLiving::WayToShore(Shore.Walls, Place) < FBcsFoundShore::OnEdge;
	}
	if (!Shore.IsNear(Place, 0.0) || BcsLiving::WayToShore(Shore.Walls, Place) > PortReach)
	{
		return false;
	}
	// Where the app has a harbour or a town, that one fills the quay
	for (const TPair<FName, FBcsBuiltZone>& Pair : BuiltZones)
	{
		if (!Pair.Value.bFound && IsPlaceInZone(Pair.Key, Location))
		{
			return false;
		}
	}
	return true;
}

bool ABcsLivingWorldActor::IsPlaceOnFoundQuay(const FVector& Location) const
{
	for (const TPair<FName, TSharedPtr<FBcsFoundShore>>& Pair : FoundZones)
	{
		const FBcsFoundShore& Shore = *Pair.Value;
		const BcsLiving::FQuayPoint Place = Shore.ToLocal(Location);
		if (Pair.Key == Shore.Quay && Shore.IsNear(Place, FBcsFoundShore::OnEdge) && BcsLiving::WayToShore(Shore.Walls, Place) < FBcsFoundShore::OnEdge)
		{
			return true;
		}
	}
	return false;
}

bool ABcsLivingWorldActor::IsInFoundField(FName Zone, const FVector& Location) const
{
	const TSharedPtr<FBcsFoundShore>* Known = FoundZones.Find(Zone);
	return Known && (*Known)->IsNear((*Known)->ToLocal(Location), 0.0);
}

bool ABcsLivingWorldActor::HasFoundWall(FName Zone, const FVector& Corner, double Size) const
{
	const TSharedPtr<FBcsFoundShore>* Known = FoundZones.Find(Zone);
	if (!Known)
	{
		return false;
	}
	// A short piece may end up on the next tile
	constexpr double Least = 3000.0;
	const BcsLiving::FQuayPoint Low = (*Known)->ToLocal(Corner - FVector(Size, 0.0, 0.0));
	double Length = 0.0;
	for (BcsLiving::FShorePiece Wall : (*Known)->Walls)
	{
		Length += BcsLiving::ClipToSquare(Wall, Low, Size) ? BcsLiving::QuayWay(Wall.A, Wall.B) : 0.0;
	}
	return Length > Least;
}

bool ABcsLivingWorldActor::SetFoundQuay(FName Zone, double Top) const
{
	const TSharedPtr<FBcsFoundShore>* Known = FoundZones.Find(Zone);
	return SetQuayPlaces(Zone, Known ? (*Known)->Ground : TArray<FVector>(), Known ? Top : 0.0);
}

FString ABcsLivingWorldActor::GetFoundName(FName Zone) const
{
	const TSharedPtr<FBcsFoundShore>* Known = FoundZones.Find(Zone);
	const TArray<BcsLivingFoundParts::FTownAtWater>& Towns = BcsLivingFoundParts::GetTowns();
	return Known && Towns.IsValidIndex((*Known)->Town) ? Towns[(*Known)->Town].Name : FString();
}

void ABcsLivingWorldActor::ClearFoundQuays()
{
	for (const FName Source : FoundTowns)
	{
		TownSystem->RemoveTown(Source);
	}
	FoundTowns.Reset();
	FoundShores.Reset();
	FoundZones.Reset();
	NextFound = 0.0;
}

void ABcsLivingWorldActor::SetFindQuays(bool bFind)
{
	bFindQuays = bFind;
	NextZones = 0.0;
}

void ABcsLivingWorldActor::RebuildFoundQuays()
{
	TArray<FName> Known;
	FoundZones.GetKeys(Known);
	for (const FName Zone : Known)
	{
		ClearBuildZone(Zone);
	}
	ClearFoundQuays();
	NextZones = 0.0;
}

void ABcsLivingWorldActor::LogFoundQuays() const
{
#if !UE_BUILD_SHIPPING
	int32 Open = 0;
	for (const TPair<FIntPoint, TSharedPtr<FBcsFoundShore>>& Pair : FoundShores)
	{
		Open += Pair.Value->bDone ? 0 : 1;
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Quays in towns: %s, %s, %d fields around the ship, %d still to be read, %d towns ordered"), bFindQuays ? TEXT("on") : TEXT("off"), CanFindQuays() ? TEXT("the world system can prepare the ground") : TEXT("the world system is too old, generate its class again"), FoundShores.Num(), Open, FoundTowns.Num());
	for (const TPair<FName, TSharedPtr<FBcsFoundShore>>& Pair : FoundZones)
	{
		const FBcsFoundShore& Shore = *Pair.Value;
		if (Pair.Key != Shore.Quay)
		{
			continue;
		}
		const BcsLiving::FShorePiece& Wall = Shore.Walls.front();
		double Latitude = 0.0;
		double Longitude = 0.0;
		ToLatLon(Shore.ToWorld({ (Wall.A.X + Wall.B.X) * 0.5, (Wall.A.Y + Wall.B.Y) * 0.5 }), Latitude, Longitude);
		const FBcsBuiltZone* Port = BuiltZones.Find(Shore.Port);
		const FString Harbours = !Port ? FString(TEXT("no harbours yet")) : Port->Problem.IsEmpty() ? DescribeHarbours(*Port) : Port->Problem;
		UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s, %s: %.0f m of quay, %.1f km away at %.5f %.5f, %s"), *GetFoundName(Shore.Quay), *Shore.Quay.ToString(), Shore.Length / 100.0, FVector::Dist2D(Shore.Middle(), ShipLocation) / 100000.0, Latitude, Longitude, *Harbours);
	}
#endif
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs LivingFindQuaysCommand(TEXT("bcs.LivingWorld.FindQuays"), TEXT("Quays and harbours in towns that were found without a zone. 0 or 1 switches the search off or on, rebuild searches again. [0|1|rebuild] [ActorFilter]"),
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
			Actor->RebuildFoundQuays();
		}
		else if (Args.Num() > 0)
		{
			Actor->SetFindQuays(FCString::Atoi(*Args[0]) != 0);
		}
		Actor->LogFoundQuays();
	}));
#endif
