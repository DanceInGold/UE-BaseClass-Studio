// Rechnet mit BcsWorldMath aus dem Baustein ws_core, was scripts/test/world-cpp.test.mjs auf der Standardeingabe fragt.
#include "unreal-mini.h"
#include "BcsWorldMath.h"
#include <fstream>
#include <iostream>
#include <iterator>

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
		else if (Command == "ice")
		{
			double East = 0.0;
			std::cin >> East;
			std::printf("%.12g %.12g %.12g\n", BcsWorldMath::IceShape(East, Width), BcsWorldMath::IceShape(East + Width, Width), BcsWorldMath::IceShape(East + 100.0, Width));
		}
	}
	return 0;
}
