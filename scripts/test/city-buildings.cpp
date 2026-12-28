// Compiled by city-buildings.test.mjs: a tile of the made up city becomes walls, roofs and modules. With "mesh" as the third
// argument it writes everything as lines, for a picture.
#include "RealHouses.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>

using namespace BcsLiving;

static int Problems = 0;
#define CHECK(Condition, ...) do { if (!(Condition)) { ++Problems; std::printf("Zeile %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (false)

static std::vector<uint8_t> Load(const char* Path)
{
	std::ifstream File(Path, std::ios::binary);
	return { std::istreambuf_iterator<char>(File), {} };
}

static FKitRules MakeKit()
{
	FKitRules Kit;
	Kit.Name = "Eigen";
	Kit.Width = 400.0;
	Kit.Height = 350.0;
	Kit.MaxFloors = 9;
	for (const ESlot Slot : { ESlot::Wall, ESlot::Window, ESlot::Door, ESlot::Foot, ESlot::Corner, ESlot::Roof2, ESlot::Roof3, ESlot::RoofEnd2, ESlot::RoofEnd3 })
	{
		Kit.Modules[static_cast<size_t>(Slot)] = { SlotName(Slot) };
	}
	return Kit;
}

/** Same surface from the engine's view: the normals look to the side from which the triangle is seen. */
static void CheckShell(const FShell& Shell, const char* Name)
{
	const size_t Count = Shell.Points.size();
	CHECK(Shell.Normals.size() == Count && Shell.Uv.size() == Count && Shell.Info.size() == Count && Shell.Part.size() == Count && Shell.Panel.size() == Count && Shell.Data.size() == Count, "%s: Listen verschieden lang", Name);
	for (size_t At = 0; At < Shell.Triangles.size(); At += 3)
	{
		const FVec3 &A = Shell.Points[Shell.Triangles[At]], &B = Shell.Points[Shell.Triangles[At + 1]], &C = Shell.Points[Shell.Triangles[At + 2]], &N = Shell.Normals[Shell.Triangles[At]];
		const double UX = B.X - A.X, UY = B.Y - A.Y, UZ = B.Z - A.Z, VX = C.X - A.X, VY = C.Y - A.Y, VZ = C.Z - A.Z;
		CHECK((UY * VZ - UZ * VY) * N.X + (UZ * VX - UX * VZ) * N.Y + (UX * VY - UY * VX) * N.Z <= 1e-6, "%s: Dreieck %zu schaut nach innen", Name, At / 3);
	}
}

int main(int Count, char** Values)
{
	if (Count < 3)
	{
		return 2;
	}
	const std::vector<uint8_t> Packed = Load(Values[1]);
	FCityFile City;
	CHECK(City.Read(Packed.data(), Packed.size()), "Kopf nicht lesbar");
	for (size_t Short = 0; Short < 64; ++Short)
	{
		FCityFile Broken;
		CHECK(!Broken.Read(Packed.data(), Short), "abgeschnittener Kopf angenommen");
	}
	if (City.Tiles.empty())
	{
		return 1;
	}
	const FCityTile Tile = City.Tiles[0];
	std::vector<uint8_t> Raw = Load(Values[2]);
	std::vector<FRealHouse> Houses;
	CHECK(Raw.size() == Tile.Raw && ReadCityTile(Raw.data(), Raw.size(), Tile.Houses, Houses), "Kachel nicht lesbar");
	std::vector<FRealHouse> Broken;
	CHECK(!ReadCityTile(Raw.data(), Raw.size() - 5, Tile.Houses, Broken), "abgeschnittene Kachel angenommen");
	CHECK(City.Covers((Tile.North + 0.5) * City.TileSize, (Tile.East + 0.5) * City.TileSize) && !City.Covers((Tile.North + 9.5) * City.TileSize, Tile.East * City.TileSize), "Gebiet falsch");

	constexpr double Stretch = 1.68;
	FGroundGrid Ground;
	Ground.Reset(21000.0, 21000.0, 60000.0, 2000.0);
	// Rises 2 m on 100 m to the north
	for (int Index = 0; Index < Ground.CountX * Ground.CountY; ++Index)
	{
		Ground.Height[Index] = static_cast<float>(800.0 + (Ground.MinX + Index % Ground.CountX * Ground.Step) * 0.02);
		Ground.Shore[Index] = 30000.f;
	}
	FRealInput Input;
	Input.Houses = &Houses;
	Input.Stretch = Stretch;
	Input.Ground = &Ground;
	const FRealPlan Far = FRealBuilder(Input).Build();
	Input.bDetail = true;
	const FRealPlan Plan = FRealBuilder(Input).Build();

	if (Count > 3)
	{
		const bool bNear = std::string(Values[3]) == "near";
		const FShell& Shell = bNear ? Plan.Shell : Far.Shell;
		for (size_t At = 0; At < Shell.Points.size(); ++At)
		{
			std::printf("v %.1f %.1f %.1f %.0f %.3f %.3f\n", Shell.Points[At].X, Shell.Points[At].Y, Shell.Points[At].Z, Shell.Info[At][0], Shell.Panel[At][0], Shell.Panel[At][1]);
		}
		for (size_t At = 0; At < Shell.Triangles.size(); At += 3)
		{
			std::printf("f %d %d %d\n", Shell.Triangles[At], Shell.Triangles[At + 1], Shell.Triangles[At + 2]);
		}
		for (const FPart& Part : Plan.Modules.Parts)
		{
			if (bNear)
			{
				std::printf("p %s %.1f %.1f %.1f %.5f %.4f %.4f %.4f\n", Plan.Modules.Names[Part.Name].c_str(), Part.X, Part.Y, Part.Z, Part.Yaw, Part.Scale, Part.Scale * Part.ScaleY, Part.Scale * Part.ScaleZ);
			}
		}
		return 0;
	}

	CHECK(Plan.Houses.size() == Houses.size() && Plan.Modules.Houses == static_cast<int>(Houses.size()), "%zu von %zu Häusern", Plan.Houses.size(), Houses.size());
	CheckShell(Far.Shell, "Ferne");
	CheckShell(Plan.Shell, "Nähe");
	CHECK(!Plan.Modules.Parts.empty() && Far.Modules.Parts.empty() && Far.Houses.size() == Houses.size(), "Module fehlen in der Nähe oder stehen in der Ferne");
	for (const FPart& Part : Plan.Modules.Parts)
	{
		const double Y = Part.Scale * Part.ScaleY, Z = Part.Scale * Part.ScaleZ;
		CHECK(Y > 0.55 && Y < 1.6 && Z > 0.6 && Z < 1.6, "%s gestaucht auf %.2f x %.2f", Plan.Modules.Names[Part.Name].c_str(), Y, Z);
		// One step out of the wall leaves the house
		const double X0 = (Part.X + std::cos(Part.Yaw) * 60.0) / Stretch, Y0 = (Part.Y + std::sin(Part.Yaw) * 60.0) / Stretch;
		const double X1 = (Part.X - std::cos(Part.Yaw) * 60.0) / Stretch, Y1 = (Part.Y - std::sin(Part.Yaw) * 60.0) / Stretch;
		bool bOut = true, bIn = false;
		for (const FRealHouse& House : Houses)
		{
			bOut = bOut && !House.Contains(X0, Y0);
			bIn = bIn || House.Contains(X1, Y1);
		}
		const bool bCorner = Plan.Modules.Names[Part.Name].find("Corner") != std::string::npos;
		CHECK(bCorner || (bOut && bIn), "%s steht nicht an einer Außenwand", Plan.Modules.Names[Part.Name].c_str());
	}
	std::map<std::string, int> Doors;
	for (const FPart& Part : Plan.Modules.Parts)
	{
		Doors[Plan.Modules.Names[Part.Name]]++;
	}
	CHECK(Doors["SM_LW_North_Door"] >= 2 && Doors["SM_LW_Modern_Edge"] > 0, "Türen oder Dachrand fehlen");

	// Taller houses, more floors. Nothing else moves
	FRealInput High = Input;
	High.Height = 2.0;
	CHECK(FRealBuilder(High).Build().Modules.Parts.size() > Plan.Modules.Parts.size() * 3 / 2, "doppelte Höhe ohne mehr Geschosse");

	// Own modules, with their own roof where a gable is plain and with their material elsewhere
	FRealInput Own = Input;
	Own.Kits = { MakeKit() };
	Own.OwnRoofs = { true };
	const FRealPlan WithKit = FRealBuilder(Own).Build();
	int KitParts = 0, KitRoofs = 0;
	for (const FPart& Part : WithKit.Modules.Parts)
	{
		const std::string& Name = WithKit.Modules.Names[Part.Name];
		KitParts += Name.rfind("Kit/Eigen/", 0) == 0;
		KitRoofs += Name.find("/Roof") != std::string::npos;
	}
	CHECK(KitParts == static_cast<int>(WithKit.Modules.Parts.size()) && KitRoofs > 0, "%d eigene Teile, %d eigene Dächer", KitParts, KitRoofs);
	CHECK(!WithKit.Roofs[0].Points.empty(), "eigenes Dachmaterial kommt nicht an");
	CheckShell(WithKit.Roofs[0], "Dach");

	// An own model stands instead of one house, nothing of the old one is left
	FRealInput Changed = Input;
	Changed.Replaced = { Houses[0].Id };
	const FRealPlan Without = FRealBuilder(Changed).Build();
	CHECK(Without.Houses.size() == Houses.size() && Without.Houses[0].bReplaced && Without.Modules.Houses == static_cast<int>(Houses.size()) - 1 && Without.Modules.Parts.size() < Plan.Modules.Parts.size(), "ersetztes Haus steht noch");

	// A shop below the roof of another house goes away together with it, and only chosen houses are built
	std::vector<FRealHouse> Nested = Houses;
	FRealHouse Inner = Houses[0];
	Inner.Id = "INNER";
	const double MiddleX = (Inner.Low.X + Inner.High.X) * 0.5, MiddleY = (Inner.Low.Y + Inner.High.Y) * 0.5;
	Inner.Low = { 1e12, 1e12, 0.0 };
	Inner.High = { -1e12, -1e12, Inner.High.Z };
	for (FVec3& Point : Inner.Points)
	{
		Point.X = MiddleX + (Point.X - MiddleX) * 0.5;
		Point.Y = MiddleY + (Point.Y - MiddleY) * 0.5;
		Inner.Low = { std::min(Inner.Low.X, Point.X), std::min(Inner.Low.Y, Point.Y), 0.0 };
		Inner.High = { std::max(Inner.High.X, Point.X), std::max(Inner.High.Y, Point.Y), Inner.High.Z };
	}
	Nested.push_back(Inner);
	CHECK(StandsIn(Inner, Houses[0]) && !StandsIn(Houses[0], Inner) && !StandsIn(Houses[1], Houses[0]), "Haus im Haus nicht erkannt");
	Changed.Houses = &Nested;
	CHECK(FRealBuilder(Changed).Build().Houses.size() == Houses.size(), "Haus unter dem ersetzten steht noch");
	FRealInput Chosen = Input;
	Chosen.bOnly = true;
	Chosen.Only = { Houses[1].Id };
	CHECK(FRealBuilder(Chosen).Build().Houses.size() == 1, "nicht nur das eine Haus gebaut");

	// A roof without walls: open below, on posts
	std::vector<FRealHouse> Open(Houses.begin(), Houses.begin() + 1);
	Open[0].Kind = ERealKind::Roof;
	FRealInput Canopy = Input;
	Canopy.Houses = &Open;
	const FRealPlan Posts = FRealBuilder(Canopy).Build();
	CheckShell(Posts.Shell, "Vordach");
	int Below = 0;
	double Lowest = 1e9;
	for (size_t At = 0; At < Posts.Shell.Points.size(); ++At)
	{
		Below += Posts.Shell.Normals[At].Z < -0.99;
		Lowest = std::min(Lowest, Posts.Shell.Points[At].Z);
	}
	CHECK(Posts.Modules.Parts.empty() && Below == static_cast<int>(Open[0].Roof.size()) && Lowest < Posts.Houses[0].Z - 100.0, "Vordach: %d Ecken unten, Pfosten bis %.0f", Below, Lowest);

	// Places for a base, harbours and open water
	FRealInput Free = Input;
	Free.KeepFree = { { Plan.Houses[0].X, Plan.Houses[0].Y, 300.0 } };
	CHECK(FRealBuilder(Free).Build().Houses.size() == Houses.size() - 1, "freier Platz bebaut");
	FRealInput Taken = Input;
	Taken.IsTaken = [](double, double) { return true; };
	CHECK(FRealBuilder(Taken).Build().Houses.empty(), "Hafen bebaut");
	FGroundGrid Sea = Ground;
	Sea.Shore.assign(Sea.Shore.size(), -9000.f);
	FRealInput Wet = Input;
	Wet.Ground = &Sea;
	CHECK(FRealBuilder(Wet).Build().Houses.empty(), "Häuser im Meer");
	std::printf("%zu Häuser, %zu Module, fern %zu und nah %zu Dreiecke, %d Probleme\n", Plan.Houses.size(), Plan.Modules.Parts.size(), Far.Shell.Triangles.size() / 3, Plan.Shell.Triangles.size() / 3, Problems);
	return Problems ? 1 : 0;
}
