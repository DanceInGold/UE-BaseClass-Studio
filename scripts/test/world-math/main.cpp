// Rechnet mit BcsWorldMath aus dem Baustein ws_core, was scripts/test/world-cpp.test.mjs auf der Standardeingabe fragt.
#include "unreal-mini.h"
#include "BcsWorldMath.h"
#include "QuayLayout.h"
#include "BcsTerrain.h"
#include "BcsZoneMath.h"
#include "DroneLaunch.h"

/** Zählwerk des Spawners: UpdateAmount aus dem Baustein sp_core, drumherum nur das Nötigste. Jeder Actor findet sofort Platz. */
struct FSpawnerAmount
{
	static constexpr int32 INDEX_NONE = -1;
	int32 MinCount = 0, MaxCount = 0, MaxTotal = 0, Waiting = 0, TotalSpawned = 0, PendingClass = INDEX_NONE;
	bool bRefill = true, bOn = false, bWasSpawning = false, bGroupCame = false, bWasShort = true;
	double RefillPause = 0.0, RefillAt = 0.0, StoppedSince = -1.0;
	TArray<int32> SpawnedActors;
	bool IsSpawning() const { return bOn; }
	int32 GetLevelCount(int32 Count) const { return Count; }
	void UpdateAmount(double Now);
};
#include "SpawnerAmount.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include "ship-pilot.h"

static TArray<uint8> ReadBytes(std::ifstream& File, uint64 Offset, uint64 Size)
{
	TArray<uint8> Bytes;
	Bytes.SetNumUninitialized(static_cast<int32>(Size));
	File.seekg(static_cast<std::streamoff>(Offset));
	File.read(reinterpret_cast<char*>(Bytes.GetData()), static_cast<std::streamsize>(Size));
	return Bytes;
}

static double AreaOf(const FBcsLandTile& Land)
{
	double Area = 0.0;
	for (int32 Index = 0; Index + 2 < Land.Triangles.Num(); Index += 3)
	{
		const FVector2f& A = Land.Points[Land.Triangles[Index]];
		const FVector2f& B = Land.Points[Land.Triangles[Index + 1]];
		const FVector2f& C = Land.Points[Land.Triangles[Index + 2]];
		// Positiv, wenn das Dreieck von oben gegen den Uhrzeigersinn läuft (y zeigt nach Süden)
		Area -= ((static_cast<double>(B.X) - A.X) * (static_cast<double>(C.Y) - A.Y) - (static_cast<double>(B.Y) - A.Y) * (static_cast<double>(C.X) - A.X)) / 2.0;
	}
	return Area;
}

/** Tiefes Wasser für alle folgenden Stücke, Lage zur Nordwestecke des Stücks. */
static TArray<FBcsTerrainBasin> Basins;
static TArray<FBcsTerrainQuay> Quays;

/** Ein Stück Gelände wie im Spiel, mit den Kacheln ringsum. PlanesFile: entpackte Höhen, vom Test abgelegt. */
static FBcsTerrainMesh BuildTerrain(std::ifstream& File, const FBcsMapIndex& Index, const FBcsMapTile& Tile, double Width, double CliffBias, const std::string& PlanesFile, const FBcsMapTile& HeightTile)
{
	FBcsTerrainJob Job;
	Job.Tile = Tile;
	Job.Style.WorldWidth = Width;
	Job.Style.CliffBias = CliffBias;
	Job.bCollision = true;
	Job.Basins = Basins;
	Job.Quays = Quays;
	std::vector<uint64> Used;
	for (int32 Number = 0; Number < 9; ++Number)
	{
		const int32 Column = Tile.Column + Number % 3 - 1;
		FBcsMapTile Neighbor;
		Neighbor.Stage = Tile.Stage;
		Neighbor.Column = BcsWorldMath::WrapColumn(Column, Tile.Stage);
		Neighbor.Row = Tile.Row + Number / 3 - 1;
		const FBcsMapLookup Known = Index.Lookup(Neighbor);
		FBcsTerrainLand Part;
		Part.Source = Neighbor;
		Part.Shift = Column - Neighbor.Column;
		auto Land = std::make_shared<FBcsLandTile>();
		if (Known.bPlain)
		{
			if (!Known.bLand)
			{
				continue;
			}
			BcsWorldMath::FillTile(*Land);
		}
		else
		{
			const FBcsMapEntry* Entry = Known.Path[Known.PathNum - 1];
			const uint64 Same = Entry->Key ^ (static_cast<uint64>(Part.Shift + (1 << 20)) << 40);
			bool bKnown = false;
			for (const uint64 Other : Used)
			{
				bKnown = bKnown || Other == Same;
			}
			if (bKnown)
			{
				continue;
			}
			Used.push_back(Same);
			Part.Source.Stage = static_cast<int32>(Entry->Key >> 32);
			Part.Source.Row = static_cast<int32>((Entry->Key >> 16) & 0xFFFF);
			Part.Source.Column = static_cast<int32>(Entry->Key & 0xFFFF);
			BcsWorldMath::ReadLand(ReadBytes(File, Entry->Offset, Entry->Size), *Land);
			Job.CoastStage = FMath::Min(Job.CoastStage, Part.Source.Stage);
		}
		Part.Land = TSharedPtr<const FBcsLandTile>(Land);
		Job.Lands.Add(Part);
	}
	if (PlanesFile != "-")
	{
		std::ifstream Planes(PlanesFile, std::ios::binary);
		const TArray<uint8> Precision = ReadBytes(Planes, 0, 3);
		auto Heights = std::make_shared<FBcsHeightTile>();
		Heights->Tile = HeightTile;
		BcsTerrain::ReadHeights(ReadBytes(Planes, 3, FBcsHeightTile::Samples * FBcsHeightTile::Samples * 4), Precision.GetData(), *Heights);
		Job.Heights = TSharedPtr<const FBcsHeightTile>(Heights);
	}
	FBcsTerrainMesh Mesh;
	BcsTerrain::Build(Job, Mesh);
	return Mesh;
}

int main(int Count, char** Values)
{
	if (Count < 2)
	{
		return 2;
	}
	std::ifstream File(Values[1], std::ios::binary);
	FBcsMapIndex Index;
	int64 Entries = 0;
	int64 Offset = 0;
	if (!BcsWorldMath::ReadHeader(ReadBytes(File, 0, 64), Index.MaxStage, Entries, Offset))
	{
		return 3;
	}
	BcsWorldMath::ReadEntries(ReadBytes(File, Offset, Entries * 24), Index.Entries);
	std::string Command;
	while (std::cin >> Command)
	{
		double Width = 0.0;
		std::cin >> Width;
		if (Command == "place")
		{
			double Lat = 0.0, Lon = 0.0, OtherLat = 0.0, OtherLon = 0.0, BackLat = 0.0, BackLon = 0.0;
			int32 Stage = 0;
			std::cin >> Lat >> Lon >> OtherLat >> OtherLon >> Stage;
			const FVector A = BcsWorldMath::ToWorld(Lat, Lon, Width);
			const FVector B = BcsWorldMath::ToWorld(OtherLat, OtherLon, Width);
			BcsWorldMath::ToGeo(A, Width, BackLat, BackLon);
			const FBcsMapTile Tile = BcsWorldMath::TileAt(A, Stage, Width);
			const FVector Corner = BcsWorldMath::TileCorner(Tile, A, Width);
			std::printf("%.17g %.17g %.17g %.17g %.17g %.17g %d %d %.17g %.17g|%s|%s\n", A.X, A.Y, BackLat, BackLon, BcsWorldMath::FlatDistance(A, B, Width), BcsWorldMath::Bearing(A, B, Width), Tile.Column, Tile.Row, Corner.X, Corner.Y,
				*BcsWorldMath::FormatAngle(Lat, "N", "S", false), *BcsWorldMath::FormatAngle(Lon, "E", "W", true));
		}
		else if (Command == "circle")
		{
			double North = 0.0, East = 0.0, Radius = 0.0;
			std::cin >> North >> East >> Radius;
			const int32 Stage = BcsWorldMath::StageForRange(Radius, Width);
			TArray<FBcsMapTile> Tiles;
			BcsWorldMath::TilesInCircle(FVector(North, East, 0.0), Radius, Stage, Width, Tiles);
			std::printf("%d", Stage);
			for (const FBcsMapTile& Tile : Tiles)
			{
				std::printf(" %d/%d", Tile.Column, Tile.Row);
			}
			std::printf("\n");
		}
		else if (Command == "land")
		{
			// Land an einem Ort, in der feinsten Stufe, und die Fläche der zerschnittenen Kachel dazu
			double Lat = 0.0, Lon = 0.0;
			int32 Stage = 0;
			std::cin >> Lat >> Lon >> Stage;
			const FVector A = BcsWorldMath::ToWorld(Lat, Lon, Width);
			const FBcsMapTile Tile = BcsWorldMath::TileAt(A, Stage, Width);
			const FBcsMapLookup Known = Index.Lookup(Tile);
			if (Known.bPlain)
			{
				std::printf("%d plain %d\n", Known.bLand ? 1 : 0, Known.PathNum);
				continue;
			}
			const FBcsMapEntry* Entry = Known.Path[Known.PathNum - 1];
			FBcsLandTile Land;
			if (!BcsWorldMath::ReadLand(ReadBytes(File, Entry->Offset, Entry->Size), Land))
			{
				return 4;
			}
			FBcsMapTile Source;
			Source.Stage = static_cast<int32>(Entry->Key >> 32);
			Source.Row = static_cast<int32>((Entry->Key >> 16) & 0xFFFF);
			Source.Column = static_cast<int32>(Entry->Key & 0xFFFF);
			const FVector Corner = BcsWorldMath::TileCorner(Source, A, Width);
			const double Edge = BcsWorldMath::TileEdge(Source.Stage, Width);
			FBcsLandTile Cut;
			BcsWorldMath::CutTile(Source, Land, Tile, Cut);
			const FVector CutCorner = BcsWorldMath::TileCorner(Tile, A, Width);
			const double CutEdge = BcsWorldMath::TileEdge(Tile.Stage, Width);
			std::printf("%d entry %d %.9g %d\n", BcsWorldMath::IsLandInTile(Land, (A.Y - Corner.Y) / Edge, (Corner.X - A.X) / Edge) ? 1 : 0, Source.Stage, AreaOf(Cut),
				BcsWorldMath::IsLandInTile(Cut, (A.Y - CutCorner.Y) / CutEdge, (CutCorner.X - A.X) / CutEdge) ? 1 : 0);
		}
		else if (Command == "zone")
		{
			// Übergang und Ort, dann eine Zone als Quadrat von -100 bis 100 mit Loch von -10 bis 10
			double Blend = 0.0, X = 0.0, Y = 0.0;
			std::cin >> Blend >> X >> Y;
			const auto Square = [](double Half)
			{
				TArray<FVector2D> Ring;
				Ring.Add(FVector2D(-Half, -Half));
				Ring.Add(FVector2D(Half, -Half));
				Ring.Add(FVector2D(Half, Half));
				Ring.Add(FVector2D(-Half, Half));
				return Ring;
			};
			TArray<TArray<TArray<FVector2D>>> Polygons;
			Polygons.SetNum(1);
			Polygons[0].Add(Square(100.0));
			Polygons[0].Add(Square(10.0));
			const double Edge = BcsZoneMath::DistanceToEdge(Polygons, X, Y);
			uint32 State = 7;
			const double First = BcsZoneMath::NextRandom(State);
			std::printf("%.6f %.6f %.9f %.9f\n", Edge, BcsZoneMath::WeightInside(Edge, Blend), First, BcsZoneMath::NextRandom(State));
		}
		else if (Command == "spawner")
		{
			// Min Max Gesamt Auffüllen Pause, dann Ereignisse "Zeit Art" bis "end": on, off, lose. Gibt nach jeder Sekunde die Zahl der Lebenden aus
			FSpawnerAmount Spawner;
			std::cin >> Spawner.MinCount >> Spawner.MaxCount >> Spawner.MaxTotal >> Spawner.bRefill >> Spawner.RefillPause;
			std::vector<std::pair<double, std::string>> Events;
			std::string Kind;
			for (double Time = 0.0; std::cin >> Time >> Kind && Kind != "end";)
			{
				Events.emplace_back(Time, Kind);
			}
			for (int32 Step = 0; Step < 240; ++Step)
			{
				const double Now = Step * 0.25;
				for (const auto& [Time, Name] : Events)
				{
					if (Time == Now)
					{
						Spawner.bOn = Name == "on" || (Spawner.bOn && Name != "off");
						if (Name == "lose")
						{
							Spawner.SpawnedActors.SetNum(Spawner.SpawnedActors.Num() - 1);
						}
					}
				}
				Spawner.UpdateAmount(Now);
				if (Spawner.Waiting > 0)
				{
					Spawner.SpawnedActors.Add(1);
					++Spawner.TotalSpawned;
					--Spawner.Waiting;
				}
				if (Step % 4 == 3)
				{
					std::printf("%d ", Spawner.SpawnedActors.Num());
				}
			}
			std::printf("\n");
		}
		else if (Command == "voyage")
		{
			// Start, Kurs, Fahrt in Anteilen, Ziel, Fahrtstufe, Sekunden. Gibt Abstand zur Küste am Start, den kleinsten unterwegs und am Ende die Entfernung zum Ziel aus, dazu ob rückwärts gefahren wurde
			double Lat = 0.0, Lon = 0.0, Heading = 0.0, Speed = 0.0, OtherLat = 0.0, OtherLon = 0.0, Wanted = 0.0, Seconds = 0.0;
			std::cin >> Lat >> Lon >> Heading >> Speed >> OtherLat >> OtherLon >> Wanted >> Seconds;
			FTestSea Sea(File, Index, Width);
			FTestShip Ship;
			Ship.Place = BcsWorldMath::ToWorld(Lat, Lon, Width);
			Ship.Heading = Heading;
			Ship.Speed = Speed * FTestShip::MaxSpeed;
			Ship.Engine = Speed;
			FBcsPilotOrder Order;
			Order.bGoal = true;
			Order.Goal = Ship.Place + BcsWorldMath::ShortestOffset(Ship.Place, BcsWorldMath::ToWorld(OtherLat, OtherLon, Width), Width);
			Order.Speed = Wanted;
			const TArray<FBcsShipTraffic> Nobody;
			const double Start = Sea.GetShore(Ship.Place);
			double Closest = Start;
			bool bAstern = false;
			for (int32 Step = 0; Step < static_cast<int32>(Seconds * 10.0) && FBcsShipPilot::FlatLength(Ship.Place, Order.Goal) > 50000.0; ++Step)
			{
				if (Step % 5 == 0)
				{
					Ship.Think(Sea, Order, Nobody, Step * 0.1, Width);
					bAstern = bAstern || Ship.Pilot.bAstern;
				}
				if (Step % 50 == 0)
				{
					Closest = FMath::Min(Closest, Sea.GetShore(Ship.Place));
				}
				Ship.Step(0.1);
			}
			std::printf("%.0f %.0f %.0f %d\n", Start, Closest, FBcsShipPilot::FlatLength(Ship.Place, Order.Goal), bAstern ? 1 : 0);
		}
		else if (Command == "ashore")
		{
			// Ort auf See, Abstand zum Land voraus in cm, Fahrt in Anteilen: fährt genau auf das nächste Land zu, Ziel dahinter.
			// Gibt den kleinsten Abstand zur Küste aus und ob rückwärts gefahren wurde, "none" ohne Land in 20 km
			double Lat = 0.0, Lon = 0.0, Ahead = 0.0, Speed = 0.0;
			std::cin >> Lat >> Lon >> Ahead >> Speed;
			FTestSea Sea(File, Index, Width);
			const FVector From = BcsWorldMath::ToWorld(Lat, Lon, Width);
			double Heading = -1.0;
			FVector Beach = From;
			for (double Way = 0.0; Way < 2000000.0 && Heading < 0.0; Way += 5000.0)
			{
				for (double Side = 0.0; Side < 360.0 && Heading < 0.0; Side += 15.0)
				{
					const FVector Place = From + FBcsShipPilot::Direction(Side) * Way;
					if (Sea.GetShore(Place) < 0.0)
					{
						Heading = Side;
						Beach = Place;
					}
				}
			}
			FTestShip Ship;
			Ship.Place = Beach - FBcsShipPilot::Direction(Heading) * Ahead;
			Ship.Heading = Heading;
			Ship.Speed = Speed * FTestShip::MaxSpeed;
			Ship.Engine = Speed;
			double Closest = Sea.GetShore(Ship.Place);
			if (Heading < 0.0 || Closest < Ahead * 0.5)
			{
				std::printf("none\n");
				continue;
			}
			FBcsPilotOrder Order;
			Order.bGoal = true;
			Order.Goal = Beach + FBcsShipPilot::Direction(Heading) * 200000.0;
			Order.Speed = 1.0;
			const TArray<FBcsShipTraffic> Nobody;
			bool bAstern = false;
			for (int32 Step = 0; Step < 6000; ++Step)
			{
				if (Step % 5 == 0)
				{
					Ship.Think(Sea, Order, Nobody, Step * 0.1, Width);
					bAstern = bAstern || Ship.Pilot.bAstern;
				}
				if (Step % 10 == 0)
				{
					Closest = FMath::Min(Closest, Sea.GetShore(Ship.Place));
				}
				Ship.Step(0.1);
			}
			std::printf("%.0f %d\n", Closest, bAstern ? 1 : 0);
		}
		else if (Command == "fleet")
		{
			// Schiffe rund um ein Ziel, das nach Osten fährt: Ort, Fahrt des Ziels in cm/s, Anzahl, Kampfabstand, Sekunden.
			// Gibt den kleinsten Abstand zweier Schiffe, die mittlere Entfernung zum Ziel in der zweiten Hälfte den kleinsten zur Küste
			// und den Anteil der Zeit aus, in dem das Ziel in Reichweite eines Turms ist, für den der Kampfabstand gilt
			double Lat = 0.0, Lon = 0.0, TargetSpeed = 0.0, Distance = 0.0, Seconds = 0.0;
			int32 Number = 0;
			std::cin >> Lat >> Lon >> TargetSpeed >> Number >> Distance >> Seconds;
			FTestSea Sea(File, Index, Width);
			FVector Target = BcsWorldMath::ToWorld(Lat, Lon, Width);
			std::vector<FTestShip> Ships(Number);
			for (int32 Which = 0; Which < Number; ++Which)
			{
				Ships[Which].Place = Target + FBcsShipPilot::Direction(360.0 * Which / Number + 20.0) * 400000.0;
				Ships[Which].Heading = 97.0 * Which;
			}
			double Together = 1.0e12;
			double Shore = 1.0e12;
			double Sum = 0.0;
			int32 Samples = 0;
			int32 Inside = 0;
			for (int32 Step = 0; Step < static_cast<int32>(Seconds * 10.0); ++Step)
			{
				const FVector TargetWay(0.0, TargetSpeed, 0.0);
				for (int32 Which = 0; Which < Number; ++Which)
				{
					FTestShip& Ship = Ships[Which];
					const double Away = FBcsShipPilot::FlatLength(Ship.Place, Target);
					if (Step % 5 == Which % 5)
					{
						TArray<FBcsShipTraffic> Others;
						for (int32 Other = 0; Other <= Number; ++Other)
						{
							if (Other != Which)
							{
								FBcsShipTraffic Traffic;
								Traffic.Location = Other < Number ? Ships[Other].Place : Target;
								Traffic.Velocity = Other < Number ? Ships[Other].GetVelocity() : TargetWay;
								Traffic.Room = 30000.0;
								Others.Add(Traffic);
							}
						}
						FBcsPilotOrder Order;
						Order.bGoal = Away > Distance * 1.5;
						Order.Goal = Target;
						Order.Course = FBcsShipPilot::CircleCourse(Ship.Place, Target, Distance, 1.0);
						Order.Speed = Order.bGoal ? 1.0 : 0.7;
						Ship.Think(Sea, Order, Others, Step * 0.1, Width);
					}
					Ship.Step(0.1);
					if (Step % 10 == 0)
					{
						Together = FMath::Min(Together, Away);
						for (int32 Other = 0; Other < Which; ++Other)
						{
							Together = FMath::Min(Together, FBcsShipPilot::FlatLength(Ship.Place, Ships[Other].Place));
						}
						if (Step > Seconds * 5.0)
						{
							Sum += Away;
							++Samples;
							// GetFightDistance liegt bei drei Vierteln der Reichweite des Turms
							Inside += Away * 0.75 < Distance ? 1 : 0;
						}
					}
					if (Step % 100 == 0)
					{
						Shore = FMath::Min(Shore, Sea.GetShore(Ship.Place));
					}
				}
				Target = Target + TargetWay * 0.1;
			}
			std::printf("%.0f %.0f %.0f %.2f\n", Together, Sum / Samples, Shore, static_cast<double>(Inside) / Samples);
		}
		else if (Command == "sea")
		{
			// Wie CheckLandAlong im Baustein ws_tiles, nur ohne Warten auf Kacheln: 1 frei, 0 Land im Weg, dazu die Zahl der Kacheln
			double Lat = 0.0, Lon = 0.0, OtherLat = 0.0, OtherLon = 0.0, Clearance = 0.0;
			std::cin >> Lat >> Lon >> OtherLat >> OtherLon >> Clearance;
			const FVector From = BcsWorldMath::ToWorld(Lat, Lon, Width);
			const FVector Way = BcsWorldMath::ShortestOffset(From, BcsWorldMath::ToWorld(OtherLat, OtherLon, Width), Width);
			TArray<FBcsMapTile> Tiles;
			BcsWorldMath::TilesAlongWay(From, From + Way, Clearance, Width, Tiles);
			bool bFree = true;
			for (const FBcsMapTile& Tile : Tiles)
			{
				const FBcsMapLookup Known = Index.Lookup(Tile);
				FBcsMapTile Source = Tile;
				FBcsLandTile Land;
				if (!Known.bPlain)
				{
					const FBcsMapEntry* Entry = Known.Path[Known.PathNum - 1];
					Source.Stage = static_cast<int32>(Entry->Key >> 32);
					Source.Row = static_cast<int32>((Entry->Key >> 16) & 0xFFFF);
					Source.Column = static_cast<int32>(Entry->Key & 0xFFFF);
					BcsWorldMath::ReadLand(ReadBytes(File, Entry->Offset, Entry->Size), Land);
				}
				else if (Known.bLand)
				{
					BcsWorldMath::FillTile(Land);
				}
				const double Edge = BcsWorldMath::TileEdge(Source.Stage, Width);
				const FVector Corner = BcsWorldMath::TileCorner(Source, From + Way * 0.5, Width);
				const double X = (From.Y - Corner.Y) / Edge;
				const double Y = (Corner.X - From.X) / Edge;
				bFree = bFree && BcsWorldMath::IsWayFreeInTile(Land, X, Y, X + Way.Y / Edge, Y - Way.X / Edge, Clearance / Edge);
			}
			std::printf("%d %d\n", bFree ? 1 : 0, Tiles.Num());
		}
		else if (Command == "clip")
		{
			float Points[6] = {};
			for (float& Value : Points)
			{
				std::cin >> Value;
			}
			TArray<FVector2f> Polygon;
			TArray<FVector2f> Swap;
			BcsWorldMath::ClipToCircle(FVector2f(Points[0], Points[1]), FVector2f(Points[2], Points[3]), FVector2f(Points[4], Points[5]), Polygon, Swap);
			double Area = 0.0;
			double Far = 0.0;
			for (int32 Corner = 0; Corner < Polygon.Num(); ++Corner)
			{
				const FVector2f& A = Polygon[Corner];
				const FVector2f& B = Polygon[(Corner + 1) % Polygon.Num()];
				Area += (static_cast<double>(A.X) * B.Y - static_cast<double>(B.X) * A.Y) / 2.0;
				Far = FMath::Max(Far, FMath::Sqrt(A.X * A.X + A.Y * A.Y));
			}
			std::printf("%d %.9g %.9g\n", Polygon.Num(), Area, Far);
		}
		else if (Command == "heights")
		{
			// Entpackte Höhen wie im Spiel, dazu ein Wert zwischen den Punkten
			std::string Name;
			std::cin >> Name;
			std::ifstream Planes(Name, std::ios::binary);
			const TArray<uint8> Precision = ReadBytes(Planes, 0, 3);
			FBcsHeightTile Heights;
			const bool bRead = BcsTerrain::ReadHeights(ReadBytes(Planes, 3, FBcsHeightTile::Samples * FBcsHeightTile::Samples * 4), Precision.GetData(), Heights);
			std::printf("%d", bRead ? 1 : 0);
			for (int32 Sample = 0; bRead && Sample < Heights.Height.Num(); Sample += 7)
			{
				std::printf(" %.9g %.9g %.9g", Heights.Height[Sample], Heights.Relief[Sample], Heights.Cliff[Sample]);
			}
			std::printf(" %.9g\n", bRead ? BcsTerrain::SampleHeights(Heights, 10.0, 20.0).Height : 0.0);
		}
		else if (Command == "basin")
		{
			FBcsTerrainBasin Basin;
			std::cin >> Basin.North >> Basin.East >> Basin.Yaw >> Basin.HalfLength >> Basin.HalfWidth >> Basin.Depth;
			Basins.Add(Basin);
			std::printf("ok\n");
		}
		else if (Command == "quay")
		{
			// Ein Viereck um die Mitte des Stücks, gemessen von seiner Nordwestecke. Höhe 0: keine Kaimauer mehr
			double North = 0.0;
			double East = 0.0;
			double Half = 0.0;
			FBcsTerrainQuay Quay;
			std::cin >> North >> East >> Half >> Quay.Top;
			Quay.Min = FVector2D(North - Half, East - Half);
			Quay.Max = FVector2D(North + Half, East + Half);
			TArray<FVector2D> Ring;
			Ring.Add(Quay.Min);
			Ring.Add(FVector2D(Quay.Max.X, Quay.Min.Y));
			Ring.Add(Quay.Max);
			Ring.Add(FVector2D(Quay.Min.X, Quay.Max.Y));
			TArray<TArray<FVector2D>> Rings;
			Rings.Add(Ring);
			Quay.Polygons.Add(Rings);
			Quays = TArray<FBcsTerrainQuay>();
			if (Quay.Top > 0.0)
			{
				Quays.Add(Quay);
			}
			std::printf("ok\n");
		}
		else if (Command == "banks")
		{
			// Liegt an jedem Stück Küste das Land links? Darauf verlassen sich die Kaimauern
			FBcsMapTile Tile;
			std::cin >> Tile.Stage >> Tile.Column >> Tile.Row;
			const FBcsMapLookup Known = Index.Lookup(Tile);
			int32 Right = 0;
			int32 Wrong = 0;
			if (!Known.bPlain)
			{
				const FBcsMapEntry* Entry = Known.Path[Known.PathNum - 1];
				FBcsLandTile Land;
				BcsWorldMath::ReadLand(ReadBytes(File, Entry->Offset, Entry->Size), Land);
				for (int32 Piece = 0; Piece + 1 < Land.Coast.Num(); Piece += 2)
				{
					const FVector2f& A = Land.Points[Land.Coast[Piece]];
					const FVector2f& B = Land.Points[Land.Coast[Piece + 1]];
					const double X = B.X - A.X, Y = B.Y - A.Y;
					const double Length = std::sqrt(X * X + Y * Y);
					if (Length < 0.002)
					{
						continue;
					}
					// Osten X, Süden Y: links vom Weg liegt (Y, -X)
					const double Step = 0.0002 / Length;
					const bool bLeft = BcsWorldMath::IsLandInTile(Land, (A.X + B.X) * 0.5 + Y * Step, (A.Y + B.Y) * 0.5 - X * Step);
					const bool bRight = BcsWorldMath::IsLandInTile(Land, (A.X + B.X) * 0.5 - Y * Step, (A.Y + B.Y) * 0.5 + X * Step);
					Right += bLeft && !bRight ? 1 : 0;
					Wrong += !bLeft && bRight ? 1 : 0;
				}
			}
			std::printf("%d %d\n", Right, Wrong);
		}
		else if (Command == "walls")
		{
			// Kaimauern an echter Küste, so gedreht wie in LivingQuays.cpp: Steht vor jeder Mauer Wasser und dahinter Land?
			FBcsMapTile Tile;
			std::cin >> Tile.Stage >> Tile.Column >> Tile.Row;
			const FBcsMapLookup Known = Index.Lookup(Tile);
			int32 Good = 0;
			int32 Bad = 0;
			if (!Known.bPlain)
			{
				const FBcsMapEntry* Entry = Known.Path[Known.PathNum - 1];
				FBcsLandTile Land;
				BcsWorldMath::ReadLand(ReadBytes(File, Entry->Offset, Entry->Size), Land);
				const double Size = BcsWorldMath::TileEdge(static_cast<int32>(Entry->Key >> 32), Width);
				const auto Place = [&Land, Size](int32 Point) { return BcsLiving::FQuayPoint{ -Land.Points[Point].Y * Size, Land.Points[Point].X * Size }; };
				std::vector<BcsLiving::FShorePiece> Shore;
				for (int32 Piece = 0; Piece + 1 < Land.Coast.Num(); Piece += 2)
				{
					Shore.push_back({ Place(Land.Coast[Piece + 1]), Place(Land.Coast[Piece]) });
				}
				const BcsLiving::FKitRules Kit = BcsLiving::BuiltInQuay();
				for (const BcsLiving::FShoreLine& Line : BcsLiving::ChainShore(Shore, 50.0))
				{
					for (const BcsLiving::FQuayPiece& Piece : BcsLiving::LayoutQuay(Kit, Line, 1, [](const BcsLiving::FQuayPoint&, const BcsLiving::FQuayPoint&) { return 3200.0; }))
					{
						if (Piece.Slot != BcsLiving::ESlot::QuayWall && Piece.Slot != BcsLiving::ESlot::QuayWallB)
						{
							continue;
						}
						const auto IsLandAt = [&](double Front)
						{
							return BcsWorldMath::IsLandInTile(Land, (Piece.Y + std::sin(Piece.Yaw) * Front) / Size, -(Piece.X + std::cos(Piece.Yaw) * Front) / Size);
						};
						(!IsLandAt(300.0) && IsLandAt(-300.0) ? Good : Bad) += 1;
					}
				}
			}
			std::printf("%d %d\n", Good, Bad);
		}
		else if (Command == "paving")
		{
			// Pflaster an echter Küste: Wie viele Punkte Land dicht hinter der Mauer sind gepflastert, wie viele offen, wie viel Pflaster liegt über Wasser?
			FBcsMapTile Tile;
			std::cin >> Tile.Stage >> Tile.Column >> Tile.Row;
			std::vector<BcsLiving::FShorePiece> Shore;
			FBcsLandTile Land;
			double Size = 0.0;
			for (int32 Near = 0; Near < 9; ++Near)
			{
				FBcsMapTile Other = Tile;
				Other.Column += Near % 3 - 1;
				Other.Row += Near / 3 - 1;
				const FBcsMapLookup Known = Index.Lookup(Other);
				if (Known.bPlain)
				{
					continue;
				}
				const FBcsMapEntry* Entry = Known.Path[Known.PathNum - 1];
				FBcsLandTile Read;
				BcsWorldMath::ReadLand(ReadBytes(File, Entry->Offset, Entry->Size), Read);
				Size = BcsWorldMath::TileEdge(static_cast<int32>(Entry->Key >> 32), Width);
				const auto Place = [&](int32 Point) { return BcsLiving::FQuayPoint{ (Tile.Row - Other.Row - Read.Points[Point].Y) * Size, (Other.Column - Tile.Column + Read.Points[Point].X) * Size }; };
				for (int32 Piece = 0; Piece + 1 < Read.Coast.Num(); Piece += 2)
				{
					Shore.push_back({ Place(Read.Coast[Piece + 1]), Place(Read.Coast[Piece]) });
				}
				if (Near == 4)
				{
					Land = Read;
				}
			}
			const BcsLiving::FKitRules Kit = BcsLiving::BuiltInQuay();
			const auto Room = [&Shore](const BcsLiving::FQuayPoint& From, const BcsLiving::FQuayPoint& Into) { return BcsLiving::LandBehind(Shore, From, Into, BcsLiving::QuayReach * 2.0); };
			constexpr int32 Side = 1400;
			std::vector<char> Paved(Side * Side, 0);
			const double Cell = Size / Side;
			const auto IsLandAt = [&Land, Size](double X, double Y) { return BcsWorldMath::IsLandInTile(Land, Y / Size, -X / Size); };
			for (const BcsLiving::FShoreLine& Line : BcsLiving::CutShore(Shore, Kit.Width, 0.0, 50.0, [](const BcsLiving::FQuayPoint&) { return true; }, [](const BcsLiving::FQuayPoint&) { return true; }))
			{
				for (const BcsLiving::FQuayPiece& Piece : BcsLiving::LayoutQuay(Kit, Line, 1, Room))
				{
					if (Piece.Slot != BcsLiving::ESlot::QuayDeck)
					{
						continue;
					}
					const double C = std::cos(Piece.Yaw), S = std::sin(Piece.Yaw), Deep = Piece.Depth * Kit.Width, Wide = Piece.Along * Kit.Width;
					// Nur Punkte, die wirklich darunter liegen, sonst fallen kleine Löcher nicht auf
					const double MiddleX = Piece.X - C * Deep * 0.5, MiddleY = Piece.Y - S * Deep * 0.5, Around = (Deep + Wide) * 0.5;
					for (int32 Row = std::max(0, static_cast<int32>((-MiddleX - Around) / Cell)); Row < Side && Row * Cell < -MiddleX + Around; ++Row)
					{
						for (int32 Column = std::max(0, static_cast<int32>((MiddleY - Around) / Cell)); Column < Side && Column * Cell < MiddleY + Around; ++Column)
						{
							const double X = -(Row + 0.5) * Cell - Piece.X, Y = (Column + 0.5) * Cell - Piece.Y;
							const double Front = X * C + Y * S, Aside = Y * C - X * S;
							if (Front <= 1.0 && Front >= -Deep - 1.0 && std::fabs(Aside) <= Wide * 0.5 + 1.0)
							{
								Paved[static_cast<size_t>(Row * Side + Column)] = 1;
							}
						}
					}
				}
			}
			int32 Over = 0;
			// Abstand zum Ufer, nur so weit wie nötig
			std::vector<double> Ways(Side * Side, 1.0e9);
			for (const BcsLiving::FShorePiece& Piece : Shore)
			{
				if (BcsLiving::QuayWay(Piece.A, Piece.B) < 1.0)
				{
					// Punkte an der Ecke einer Kachel, dort ist kein Ufer
					continue;
				}
				const auto Cells = [Cell](double A, double B) { return std::pair<int32, int32>{ std::max(0, static_cast<int32>((std::min(A, B) - 1500.0) / Cell)), std::min(Side - 1, static_cast<int32>((std::max(A, B) + 1500.0) / Cell)) }; };
				const auto [Top, Bottom] = Cells(-Piece.A.X, -Piece.B.X);
				const auto [Left, Right] = Cells(Piece.A.Y, Piece.B.Y);
				const double DX = Piece.B.X - Piece.A.X, DY = Piece.B.Y - Piece.A.Y;
				for (int32 Row = Top; Row <= Bottom; ++Row)
				{
					for (int32 Column = Left; Column <= Right; ++Column)
					{
						const double X = -(Row + 0.5) * Cell - Piece.A.X, Y = (Column + 0.5) * Cell - Piece.A.Y;
						const double Part = std::clamp((X * DX + Y * DY) / std::max(DX * DX + DY * DY, 1.0e-9), 0.0, 1.0);
						double& Way = Ways[static_cast<size_t>(Row * Side + Column)];
						Way = std::min(Way, std::hypot(X - DX * Part, Y - DY * Part));
					}
				}
			}
			int32 Good = 0;
			int32 Open = 0;
			for (int32 Row = 0; Row < Side; ++Row)
			{
				for (int32 Column = 0; Column < Side; ++Column)
				{
					const double X = -(Row + 0.5) * Cell, Y = (Column + 0.5) * Cell;
					const double Way = Ways[static_cast<size_t>(Row * Side + Column)];
					if (Way > 1500.0)
					{
						continue;
					}
					const bool bPaved = Paved[static_cast<size_t>(Row * Side + Column)] != 0;
					const bool bLand = IsLandAt(X, Y);
					Over += bPaved && !bLand && Way > 100.0 ? 1 : 0;
					if (bLand && Way > 100.0 && Way < 1400.0)
					{
						(bPaved ? Good : Open) += 1;
					}
				}
			}
			std::printf("%d %d %d\n", Good, Open, Over);
		}
		else if (Command == "terrain")
		{
			// Alles, was der Test über ein Stück Gelände wissen will, als JSON
			FBcsMapTile Tile;
			FBcsMapTile HeightTile;
			double CliffBias = 0.0;
			std::string Planes;
			std::cin >> Tile.Stage >> Tile.Column >> Tile.Row >> CliffBias >> Planes >> HeightTile.Stage >> HeightTile.Column >> HeightTile.Row;
			const FBcsTerrainMesh Mesh = BuildTerrain(File, Index, Tile, Width, CliffBias, Planes, HeightTile);
			int32 WrongWay = 0;
			int32 BadIndex = 0;
			for (int32 Corner = 0; Corner + 2 < Mesh.Triangles.Num(); Corner += 3)
			{
				if (Mesh.Triangles[Corner] >= Mesh.Vertices.Num() || Mesh.Triangles[Corner + 1] >= Mesh.Vertices.Num() || Mesh.Triangles[Corner + 2] >= Mesh.Vertices.Num())
				{
					++BadIndex;
					continue;
				}
				const FVector& A = Mesh.Vertices[Mesh.Triangles[Corner]];
				const FVector& B = Mesh.Vertices[Mesh.Triangles[Corner + 1]];
				const FVector& C = Mesh.Vertices[Mesh.Triangles[Corner + 2]];
				// Von oben gegen den Uhrzeigersinn, Norden (X) oben, Osten (Y) rechts. Schürzen stehen senkrecht und haben 0
				WrongWay += (B.Y - A.Y) * (C.X - A.X) - (B.X - A.X) * (C.Y - A.Y) < -1.0 ? 1 : 0;
			}
			int32 BadNormals = 0;
			for (const FVector& Normal : Mesh.Normals)
			{
				BadNormals += Normal.Z > 0.0 && FMath::Abs(Normal.X * Normal.X + Normal.Y * Normal.Y + Normal.Z * Normal.Z - 1.0) < 1.0e-9 ? 0 : 1;
			}
			int32 BadBlocks = 0;
			for (const TArray<FVector>& Block : Mesh.Blocks)
			{
				bool bGood = Block.Num() == 8;
				for (int32 Corner = 0; bGood && Corner < 8; Corner += 2)
				{
					bGood = Block[Corner].Z >= Block[Corner + 1].Z + 50.0;
				}
				BadBlocks += bGood ? 0 : 1;
			}
			// Der höchste Block, der ins tiefe Wasser reicht: Ein Schiff darf dort nicht hängen bleiben
			double BasinTop = -1.0e9;
			for (const TArray<FVector>& Block : Mesh.Blocks)
			{
				for (const FBcsTerrainBasin& Basin : Basins)
				{
					bool bInside = false;
					double Top = -1.0e9;
					for (int32 Corner = 0; Corner < Block.Num(); Corner += 2)
					{
						const double North = Block[Corner].X - Basin.North;
						const double East = Block[Corner].Y - Basin.East;
						const double Along = FMath::Abs(North * FMath::Cos(Basin.Yaw) + East * FMath::Sin(Basin.Yaw));
						const double Across = FMath::Abs(East * FMath::Cos(Basin.Yaw) - North * FMath::Sin(Basin.Yaw));
						bInside = bInside || (Along < Basin.HalfLength - 1500.0 && Across < Basin.HalfWidth - 1500.0);
						Top = FMath::Max(Top, Block[Corner].Z);
					}
					BasinTop = bInside && Top < 0.0 ? FMath::Max(BasinTop, Top) : BasinTop;
				}
			}
			std::printf("{\"basinTop\":%.9g,", BasinTop);
			std::printf("\"vertices\":%d,\"triangles\":%d,\"wrongWay\":%d,\"badIndex\":%d,\"badNormals\":%d,\"blocks\":%d,\"badBlocks\":%d,\"maxHeight\":%.9g,\"coast\":%d", Mesh.Vertices.Num(), Mesh.Triangles.Num() / 3, WrongWay, BadIndex, BadNormals, Mesh.Blocks.Num(), BadBlocks, Mesh.MaxHeight, Mesh.Coast.Num() / 2);
			const auto PrintList = [](const char* Name, const TArray<float>& Points)
			{
				std::printf(",\"%s\":[", Name);
				for (int32 Entry = 0; Entry < Points.Num(); ++Entry)
				{
					std::printf(Entry > 0 ? ",%.6g" : "%.6g", Points[Entry]);
				}
				std::printf("]");
			};
			PrintList("height", Mesh.GroundHeight);
			PrintList("shore", Mesh.GroundShore);
			PrintList("cliff", Mesh.GroundCliff);
			std::printf("}\n");
		}
		else if (Command == "launch")
		{
			double North = 0.0;
			double East = 0.0;
			float Ease = 0.f;
			std::cin >> North >> East >> Ease;
			const FVector Start(North, East, 1500.0);
			const FVector Way = LaunchCurve(Start, Start + FVector(-8000.0, 900.0, 4000.0), Ease) - Start;
			std::printf("%.12g %.12g %.12g\n", Way.X, Way.Y, Way.Z);
		}
		else if (Command == "ice")
		{
			double East = 0.0;
			std::cin >> East;
			std::printf("%.12g %.12g %.12g\n", BcsWorldMath::IceShape(East, Width), BcsWorldMath::IceShape(East + Width, Width), BcsWorldMath::IceShape(East + 100.0, Width));
		}
	}
	return 0;
}
