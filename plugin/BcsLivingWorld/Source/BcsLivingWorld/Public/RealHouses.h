// Real houses of a city: reads the file of scripts/world-buildings.mjs and turns a tile of it into walls, roofs and modules. Plain C++
// without engine types, scripts/test/city-buildings.test.mjs compiles it natively.
#pragma once

#include "HouseLayout.h"
#include "LivingMath.h"
#include "TownPlanner.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace BcsLiving
{
/** What a real house is for, the numbers of HOUSE in scripts/lib/city-buildings.mjs. */
enum class ERealKind : int
{
	Home,
	Shop,
	Warehouse,
	Office,
	Church,
	/** Garage or shed. */
	Small,
	/** Tower, chimney or tank. */
	Tower,
	/** Only a roof. */
	Roof,
	Count
};

inline const char* RealKindName(ERealKind Kind)
{
	static const char* const Names[] = { "Home", "Shop", "Warehouse", "Office", "Church", "Small", "Tower", "Roof" };
	return Names[std::clamp(static_cast<int>(Kind), 0, static_cast<int>(ERealKind::Count) - 1)];
}

/** Outer: windows and modules. Inner: step between two roofs of one house. Party: another house stands there. Glass: the upright side of a saw-tooth roof, only in made up cities. */
enum class ERealWall : int
{
	Outer,
	Inner,
	Party,
	Glass
};

/** Modules that a house of a made up city is built from, SETS in scripts/living-world/buildings.mjs. */
enum class EPartSet : int
{
	/** Those of the region. */
	Style,
	Works,
	Hall,
	Flats
};
struct FPartSet
{
	const char* Name;
	double Height;
	/** Surface of its walls, the same number as in buildings.mjs. */
	int Wall;
	EHouseKind Kind;
};
inline const FPartSet& PartSet(EPartSet Set)
{
	static const FPartSet Sets[] = { { "", 0.0, 0, EHouseKind::Home }, { "Works", 500.0, 1, EHouseKind::Factory }, { "Hall", 450.0, 9, EHouseKind::Hall }, { "Flats", 290.0, 0, EHouseKind::Flats } };
	return Sets[std::clamp(static_cast<int>(Set), 0, 3)];
}

struct FRealWall
{
	ERealWall Kind = ERealWall::Outer;
	/** Points along the upper edge, seen from outside from left to right. */
	std::vector<uint16_t> Top;
};

/** A house as in the data. Lengths in cm, X to the north and Y to the east, relative to the corner of its tile. Heights above its ground. */
struct FRealHouse
{
	std::string Id;
	std::string Name;
	ERealKind Kind = ERealKind::Home;
	/** Roof of the land register divided by 100, 10 is flat and 31 a gable. */
	int RoofType = 10;
	int Storeys = 0;
	/** Only in made up cities: other modules, surfaces that differ from the usual ones (-1: the usual), and where a glass wall begins. */
	EPartSet Set = EPartSet::Style;
	int WallKind = -1;
	int RoofKind = -1;
	double GlassFrom = 0.0;
	std::vector<FVec3> Points;
	std::vector<FRealWall> Walls;
	/** Three points for every triangle, seen from above from X towards Y. */
	std::vector<uint16_t> Roof;
	FVec3 Low;
	FVec3 High;

	/** Is a place below this house? */
	bool Contains(double X, double Y) const
	{
		if (X < Low.X || Y < Low.Y || X > High.X || Y > High.Y)
		{
			return false;
		}
		bool bIn = false;
		for (const FRealWall& Wall : Walls)
		{
			const FVec3& A = Points[Wall.Top.front()];
			const FVec3& B = Points[Wall.Top.back()];
			if (Wall.Kind != ERealWall::Inner && Wall.Kind != ERealWall::Glass && (A.Y > Y) != (B.Y > Y) && X < (B.X - A.X) * (Y - A.Y) / (B.Y - A.Y) + A.X)
			{
				bIn = !bIn;
			}
		}
		return bIn;
	}
};

/** Does a house stand below or inside of another one, e.g. a shop below a free roof? The land register knows them as two houses. */
inline bool StandsIn(const FRealHouse& House, const FRealHouse& Other)
{
	if (House.Low.X < Other.Low.X - 50.0 || House.Low.Y < Other.Low.Y - 50.0 || House.High.X > Other.High.X + 50.0 || House.High.Y > Other.High.Y + 50.0)
	{
		return false;
	}
	int Own = 0, Shared = 0;
	for (int I = 0; I < 12; ++I)
	{
		for (int J = 0; J < 12; ++J)
		{
			const double X = Mix(House.Low.X, House.High.X, (I + 0.5) / 12.0), Y = Mix(House.Low.Y, House.High.Y, (J + 0.5) / 12.0);
			if (House.Contains(X, Y))
			{
				++Own;
				Shared += Other.Contains(X, Y) ? 1 : 0;
			}
		}
	}
	if (Shared * 2 > Own)
	{
		return true;
	}
	// The other one leaves a hole for it: every wall touches a neighbour, and the middle has the other one on all sides
	if (House.Walls.empty() || std::any_of(House.Walls.begin(), House.Walls.end(), [](const FRealWall& Wall) { return Wall.Kind == ERealWall::Outer; }))
	{
		return false;
	}
	const double X = (House.Low.X + House.High.X) * 0.5, Y = (House.Low.Y + House.High.Y) * 0.5;
	const double Far = std::hypot(Other.High.X - Other.Low.X, Other.High.Y - Other.Low.Y);
	for (int Way = 0; Way < 8; ++Way)
	{
		const double Angle = Way * Pi * 0.25 + 0.1;
		bool bHit = false;
		for (double Step = 50.0; Step < Far && !bHit; Step += 50.0)
		{
			bHit = Other.Contains(X + std::cos(Angle) * Step, Y + std::sin(Angle) * Step);
		}
		if (!bHit)
		{
			return false;
		}
	}
	return true;
}

struct FCityTile
{
	int North = 0;
	int East = 0;
	uint32_t Offset = 0;
	uint32_t Packed = 0;
	uint32_t Raw = 0;
	uint32_t Houses = 0;
};

/** Reads numbers one after the other and never beyond the end. */
class FByteReader
{
public:
	FByteReader(const uint8_t* InData, size_t InSize) : Data(InData), Size(InSize) {}

	template <typename Type>
	Type Read()
	{
		Type Value{};
		if (Size - At < sizeof(Type))
		{
			bOk = false;
			At = Size;
			return Value;
		}
		std::memcpy(&Value, Data + At, sizeof(Type));
		At += sizeof(Type);
		return Value;
	}
	std::string Text(size_t Length)
	{
		if (Size - At < Length)
		{
			bOk = false;
			At = Size;
			return {};
		}
		const std::string Out(reinterpret_cast<const char*>(Data + At), Length);
		At += Length;
		return Out;
	}
	bool Ok() const { return bOk; }

private:
	const uint8_t* Data;
	size_t Size;
	size_t At = 0;
	bool bOk = true;
};

/** Head and list of a city file. The houses of a tile are unpacked when a ship comes near. */
struct FCityFile
{
	static constexpr uint32_t Version = 1;
	/** Length of the equator in the units of the file. */
	double Equator = 1.0;
	double TileSize = 25000.0;
	/** Source and licence. */
	std::string Note;
	std::vector<FCityTile> Tiles;
	std::unordered_map<uint64_t, int> Index;

	static uint64_t Key(int North, int East) { return (static_cast<uint64_t>(static_cast<uint32_t>(North)) << 32) | static_cast<uint32_t>(East); }

	bool Read(const uint8_t* Data, size_t Size)
	{
		FByteReader In(Data, Size);
		if (In.Text(4) != "BCSC" || In.Read<uint32_t>() != Version)
		{
			return false;
		}
		Equator = In.Read<double>();
		TileSize = In.Read<double>();
		const uint32_t Count = In.Read<uint32_t>();
		Note = In.Text(In.Read<uint32_t>());
		if (!In.Ok() || !(Equator > 1.0) || !(TileSize > 1.0) || Count > Size / 24)
		{
			return false;
		}
		Tiles.resize(Count);
		for (FCityTile& Tile : Tiles)
		{
			Tile.North = In.Read<int32_t>();
			Tile.East = In.Read<int32_t>();
			Tile.Offset = In.Read<uint32_t>();
			Tile.Packed = In.Read<uint32_t>();
			Tile.Raw = In.Read<uint32_t>();
			Tile.Houses = In.Read<uint32_t>();
			if (!In.Ok() || Tile.Offset > Size || Tile.Packed > Size - Tile.Offset || Tile.Raw > 64000000u)
			{
				return false;
			}
			Index.emplace(Key(Tile.North, Tile.East), static_cast<int>(&Tile - Tiles.data()));
		}
		return true;
	}

	/** Does the city go on here, although no house stands at this place? Position in the units of the file. */
	bool Covers(double North, double East) const
	{
		const int N = static_cast<int>(std::floor(North / TileSize)), E = static_cast<int>(std::floor(East / TileSize));
		for (int I = -2; I <= 2; ++I)
		{
			for (int J = -2; J <= 2; ++J)
			{
				if (Index.count(Key(N + I, E + J)))
				{
					return true;
				}
			}
		}
		return false;
	}
};

/** The houses of an unpacked tile. False: the data is damaged. */
inline bool ReadCityTile(const uint8_t* Data, size_t Size, uint32_t Count, std::vector<FRealHouse>& Out)
{
	FByteReader In(Data, Size);
	Out.clear();
	for (uint32_t Number = 0; Number < Count && In.Ok(); ++Number)
	{
		FRealHouse House;
		House.Id = In.Text(In.Read<uint8_t>());
		House.Name = In.Text(In.Read<uint8_t>());
		House.Kind = static_cast<ERealKind>(std::min(static_cast<int>(In.Read<uint8_t>()), static_cast<int>(ERealKind::Count) - 1));
		House.RoofType = In.Read<uint8_t>();
		House.Storeys = In.Read<uint8_t>();
		In.Read<int16_t>();
		const double North = In.Read<int32_t>(), East = In.Read<int32_t>();
		House.Points.resize(In.Read<uint16_t>());
		House.Low = { 1e12, 1e12, 0.0 };
		House.High = { -1e12, -1e12, 0.0 };
		for (FVec3& Point : House.Points)
		{
			Point.X = North + In.Read<uint16_t>();
			Point.Y = East + In.Read<uint16_t>();
			Point.Z = In.Read<uint16_t>();
			House.Low = { std::min(House.Low.X, Point.X), std::min(House.Low.Y, Point.Y), 0.0 };
			House.High = { std::max(House.High.X, Point.X), std::max(House.High.Y, Point.Y), std::max(House.High.Z, Point.Z) };
		}
		bool bGood = !House.Points.empty();
		House.Walls.resize(In.Read<uint16_t>());
		for (FRealWall& Wall : House.Walls)
		{
			Wall.Kind = static_cast<ERealWall>(std::min(static_cast<int>(In.Read<uint8_t>()), 2));
			Wall.Top.resize(In.Read<uint8_t>());
			for (uint16_t& Point : Wall.Top)
			{
				Point = In.Read<uint16_t>();
				bGood = bGood && Point < House.Points.size();
			}
			bGood = bGood && Wall.Top.size() > 1;
		}
		House.Roof.resize(static_cast<size_t>(In.Read<uint16_t>()) * 3);
		for (uint16_t& Point : House.Roof)
		{
			Point = In.Read<uint16_t>();
			bGood = bGood && Point < House.Points.size();
		}
		if (!In.Ok() || !bGood)
		{
			return false;
		}
		Out.push_back(std::move(House));
	}
	return In.Ok() && Out.size() == Count;
}

/** Walls and roofs of many houses in one mesh. Relative to the corner of the tile in the world, heights above the sea. */
struct FShell
{
	std::vector<FVec3> Points;
	std::vector<FVec3> Normals;
	/** Pattern in metres, along the wall or down the roof. */
	std::vector<std::array<float, 2>> Uv;
	/** Kind of the surface as in scripts/living-world/mesh.mjs, with FacadeNarrow or FacadeWide for painted windows. */
	std::vector<std::array<float, 2>> Info;
	/** Random number of the part and shade. */
	std::vector<std::array<float, 2>> Part;
	/** Modules along the wall and floors down from the eaves. */
	std::vector<std::array<float, 2>> Panel;
	/** House, light and wear like the custom data of modules. */
	std::vector<std::array<float, 3>> Data;
	std::vector<int> Triangles;
};

constexpr float FacadeNarrow = 32.f;
constexpr float FacadeWide = 64.f;

/** Ground below an own model in the world. */
struct FModelGround
{
	double X = 0.0;
	double Y = 0.0;
	double Yaw = 0.0;
	double HalfX = 0.0;
	double HalfY = 0.0;

	bool Contains(double PX, double PY) const
	{
		const double C = std::cos(Yaw), S = std::sin(Yaw), DX = PX - X, DY = PY - Y;
		return std::fabs(DX * C + DY * S) <= HalfX && std::fabs(DY * C - DX * S) <= HalfY;
	}
};

struct FRealInput
{
	const std::vector<FRealHouse>* Houses = nullptr;
	/** Corner of the tile in the world in cm. */
	double X = 0.0;
	double Y = 0.0;
	/** The map is this much larger than the earth here. Heights stay real. */
	double Stretch = 1.0;
	/** Times the real height of the houses. */
	double Height = 1.0;
	int Style = 0;
	const FGroundGrid* Ground = nullptr;
	std::vector<FFreeArea> KeepFree;
	/** Harbours and other things that stand there already. */
	std::function<bool(double, double)> IsTaken;
	std::vector<FKitRules> Kits;
	/** One entry for each kit: its own material lies on the roofs. */
	std::vector<bool> OwnRoofs;
	/** Own models stand here instead. */
	std::unordered_set<std::string> Replaced;
	/** With bOnly nothing but these and the replaced ones is built. */
	std::unordered_set<std::string> Only;
	bool bOnly = false;
	/** Own models, often larger than the house they replace: houses that stand in them go away. */
	std::vector<FModelGround> Models;
	/** The houses are made up (CityPlanner.h), so they keep away from water and steep ground. */
	bool bMade = false;
	/** False: only what is seen from far away. True: only what stands near the camera, with modules. */
	bool bDetail = false;
};

/** Where a real house has ended up. */
struct FPlacedHouse
{
	int Index = 0;
	/** Middle of its ground in the world, height of its floor above the sea. */
	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
	/** Direction of its longest wall in radians, pointing out of the house. */
	double Yaw = 0.0;
	double HalfX = 0.0;
	double HalfY = 0.0;
	double Height = 0.0;
	int Floors = 0;
	/** -1: built-in parts. */
	int Kit = -1;
	bool bModules = false;
	bool bReplaced = false;
};

struct FRealPlan
{
	/** Far away everything, with painted windows. Near only what modules do not cover: gables, small houses, fire walls and roofs. */
	FShell Shell;
	/** Roofs with the material of a kit, by its index. */
	std::vector<FShell> Roofs;
	/** The modules, positions in the world. Also knows the ground that is taken. */
	FTownPlan Modules;
	std::vector<FPlacedHouse> Houses;
};

class FRealBuilder
{
public:
	explicit FRealBuilder(const FRealInput& InInput) : Input(InInput)
	{
		Plan.Roofs.resize(Input.Kits.size());
	}

	FRealPlan Build()
	{
		std::vector<const FRealHouse*> Gone;
		for (const FRealHouse& House : *Input.Houses)
		{
			if (Input.Replaced.count(House.Id))
			{
				Gone.push_back(&House);
			}
		}
		for (size_t Index = 0; Index < Input.Houses->size(); ++Index)
		{
			const FRealHouse& House = (*Input.Houses)[Index];
			const bool bReplaced = Input.Replaced.count(House.Id) > 0;
			if (!bReplaced && ((Input.bOnly && !Input.Only.count(House.Id)) || std::any_of(Gone.begin(), Gone.end(), [&House](const FRealHouse* Other) { return StandsIn(House, *Other); }) || StandsInModel(House)))
			{
				continue;
			}
			Add(static_cast<int>(Index), (*Input.Houses)[Index]);
		}
		// Nothing grows in a model
		for (const FModelGround& Model : Input.Models)
		{
			const double C = std::cos(Model.Yaw), S = std::sin(Model.Yaw);
			for (double LX = -Model.HalfX; LX <= Model.HalfX + 249.0; LX += 250.0)
			{
				for (double LY = -Model.HalfY; LY <= Model.HalfY + 249.0; LY += 250.0)
				{
					Plan.Modules.Taken.insert(FTownPlan::Cell(Model.X + LX * C - LY * S, Model.Y + LX * S + LY * C));
				}
			}
		}
		return std::move(Plan);
	}

private:
	const FRealInput& Input;
	FRealPlan Plan;
	std::unordered_map<std::string, int> Known;

	/** A shared wall or a corner is no reason to leave, a fifth of the house is. */
	bool StandsInModel(const FRealHouse& House) const
	{
		const double S = Input.Stretch;
		for (const FModelGround& Model : Input.Models)
		{
			const double Reach = std::hypot(Model.HalfX, Model.HalfY);
			if (Input.X + House.High.X * S < Model.X - Reach || Input.X + House.Low.X * S > Model.X + Reach || Input.Y + House.High.Y * S < Model.Y - Reach || Input.Y + House.Low.Y * S > Model.Y + Reach)
			{
				continue;
			}
			int Own = 0, Shared = 0;
			for (int I = 0; I < 16; ++I)
			{
				for (int J = 0; J < 16; ++J)
				{
					const double X = Mix(House.Low.X, House.High.X, (I + 0.5) / 16.0), Y = Mix(House.Low.Y, House.High.Y, (J + 0.5) / 16.0);
					if (House.Contains(X, Y))
					{
						++Own;
						Shared += Model.Contains(Input.X + X * S, Input.Y + Y * S) ? 1 : 0;
					}
				}
			}
			if (Shared * 5 > Own)
			{
				return true;
			}
		}
		return false;
	}

	/** Part of a wall below one height, that modules can fill. */
	struct FRun
	{
		size_t First = 0;
		size_t Last = 0;
		double Eaves = 0.0;
		double Length = 0.0;
		bool bLevel = true;
	};
	/** A house while it is being built. */
	struct FWork
	{
		const FRealHouse* Real = nullptr;
		std::vector<FVec3> Points;
		double Base = 0.0;
		double Skirt = 0.0;
		std::array<float, 3> Data{};
		int Seed = 0;
		float WallKind = 0.f;
		float RoofKind = 0.f;
		float Facade = 0.f;
		double ModuleWidth = 300.0;
		double FloorHeight = 300.0;
		const FKitRules* Kit = nullptr;
		std::string Prefix;
		bool bModules = false;
	};
	struct FOutside
	{
		double X = 1.0;
		double Y = 0.0;
	};

	static uint32_t HashText(const std::string& Text)
	{
		uint32_t Out = 2166136261u;
		for (const char Letter : Text)
		{
			Out = (Out ^ static_cast<uint8_t>(Letter)) * 16777619u;
		}
		return Out;
	}

	/** A wall that runs from west to east looks to the south. */
	static FOutside Outside(const FVec3& A, const FVec3& B)
	{
		const double L = std::max(std::hypot(B.X - A.X, B.Y - A.Y), 1e-6);
		return { -(B.Y - A.Y) / L, (B.X - A.X) / L };
	}

	static void Corner(FShell& Out, const FVec3& Point, const FVec3& Normal, double U, double V, double Kind, double Shade, double PanelU, double PanelV, const FWork& Work)
	{
		Out.Points.push_back(Point);
		Out.Normals.push_back(Normal);
		Out.Uv.push_back({ static_cast<float>(U), static_cast<float>(V) });
		Out.Info.push_back({ static_cast<float>(Kind), 0.f });
		Out.Part.push_back({ Work.Data[1], static_cast<float>(Shade) });
		Out.Panel.push_back({ static_cast<float>(PanelU), static_cast<float>(PanelV) });
		Out.Data.push_back(Work.Data);
	}
	/** The engine shows a triangle from the side its corners run round clockwise in these axes. */
	static void Face(FShell& Out, int A, int B, int C, const FVec3& Normal)
	{
		const FVec3 &P = Out.Points[static_cast<size_t>(A)], &Q = Out.Points[static_cast<size_t>(B)], &R = Out.Points[static_cast<size_t>(C)];
		const double UX = Q.X - P.X, UY = Q.Y - P.Y, UZ = Q.Z - P.Z, VX = R.X - P.X, VY = R.Y - P.Y, VZ = R.Z - P.Z;
		const double Way = (UY * VZ - UZ * VY) * Normal.X + (UZ * VX - UX * VZ) * Normal.Y + (UX * VY - UY * VX) * Normal.Z;
		Out.Triangles.insert(Out.Triangles.end(), { A, Way > 0.0 ? C : B, Way > 0.0 ? B : C });
	}

	/** Wall below the upper edge from Begin to End, down to Bottom above the floor of the house. */
	void AddWall(FShell& Out, const FWork& Work, const std::vector<uint16_t>& Top, size_t Begin, size_t End, double Bottom, double Kind, const FRun* Run, double Inward = 0.0) const
	{
		const FVec3& Start = Work.Points[Top[Begin]];
		const FOutside N = Outside(Start, Work.Points[Top[End]]);
		const int Modules = Run ? CountModules(Work, *Run) : 1;
		const int Floors = Run ? CountFloors(Work, *Run) : 1;
		int Last = -1;
		for (size_t At = Begin; At <= End; ++At)
		{
			const FVec3& Point = Work.Points[Top[At]];
			const double Along = std::hypot(Point.X - Start.X, Point.Y - Start.Y);
			const double Upper = std::max(Point.Z, Bottom);
			const FVec3 Normal{ N.X, N.Y, 0.0 };
			const int First = static_cast<int>(Out.Points.size());
			for (const double Z : { Bottom, Upper })
			{
				const double PanelU = Run ? Along / std::max(Run->Length, 1.0) * Modules : 0.0;
				const double PanelV = Run ? (Run->Eaves - Z) / std::max(Run->Eaves, 1.0) * Floors : 0.0;
				Corner(Out, { Point.X - N.X * Inward, Point.Y - N.Y * Inward, Work.Base + Z }, Normal, Along / 100.0, Z / 100.0, Kind, Z < 0.0 ? 0.6 : 1.0, PanelU, PanelV, Work);
			}
			if (Last >= 0)
			{
				Face(Out, Last, First, First + 1, Normal);
				Face(Out, Last, First + 1, Last + 1, Normal);
			}
			Last = First;
		}
	}

	void AddRoof(FShell& Out, const FWork& Work) const
	{
		const std::vector<uint16_t>& Roof = Work.Real->Roof;
		// Triangles of the same slope share their corners
		struct FKnown { uint16_t Point; int Vertex; FVec3 Normal; };
		std::vector<FKnown> Shared;
		for (size_t At = 0; At + 2 < Roof.size(); At += 3)
		{
			const FVec3 &A = Work.Points[Roof[At]], &B = Work.Points[Roof[At + 1]], &C = Work.Points[Roof[At + 2]];
			const double UX = B.X - A.X, UY = B.Y - A.Y, UZ = B.Z - A.Z, VX = C.X - A.X, VY = C.Y - A.Y, VZ = C.Z - A.Z;
			FVec3 N{ UY * VZ - UZ * VY, UZ * VX - UX * VZ, UX * VY - UY * VX };
			const double L = std::sqrt(N.X * N.X + N.Y * N.Y + N.Z * N.Z);
			if (!(L > 1.0))
			{
				continue;
			}
			const double Sign = N.Z < 0.0 ? -1.0 / L : 1.0 / L;
			N = { N.X * Sign, N.Y * Sign, N.Z * Sign };
			const double Flat = std::hypot(N.X, N.Y);
			const bool bFlat = Flat < 0.12;
			// Along the eaves and down the slope, the way tiles lie
			const double DX = bFlat ? 1.0 : N.X / Flat, DY = bFlat ? 0.0 : N.Y / Flat;
			const double Stretched = bFlat ? 1.0 : 1.0 / std::max(N.Z, 0.05);
			std::array<int, 3> Vertices{};
			for (size_t Side = 0; Side < 3; ++Side)
			{
				const uint16_t Index = Roof[At + Side];
				const auto Same = std::find_if(Shared.begin(), Shared.end(), [&](const FKnown& Item) { return Item.Point == Index && Item.Normal.X * N.X + Item.Normal.Y * N.Y + Item.Normal.Z * N.Z > 0.9999; });
				if (Same != Shared.end())
				{
					Vertices[Side] = Same->Vertex;
					continue;
				}
				const FVec3& Point = Work.Points[Index];
				const double X = Point.X - Work.Points[0].X, Y = Point.Y - Work.Points[0].Y;
				Vertices[Side] = static_cast<int>(Out.Points.size());
				Shared.push_back({ Index, Vertices[Side], N });
				Corner(Out, { Point.X, Point.Y, Work.Base + Point.Z }, N, (Y * DX - X * DY) / 100.0, (X * DX + Y * DY) * Stretched / 100.0, bFlat ? 11.0 : Work.RoofKind, 1.0, 0.0, 0.0, Work);
			}
			Face(Out, Vertices[0], Vertices[1], Vertices[2], N);
		}
	}

	/** A straight post with four sides. */
	void AddPost(FShell& Out, const FWork& Work, double X, double Y, const FOutside& N, double Top) const
	{
		constexpr double Half = 17.0;
		for (int Side = 0; Side < 4; ++Side)
		{
			const double C = Side == 0 ? 1.0 : Side == 2 ? -1.0 : 0.0, S = Side == 1 ? 1.0 : Side == 3 ? -1.0 : 0.0;
			const FVec3 Way{ N.X * C - N.Y * S, N.X * S + N.Y * C, 0.0 };
			const int First = static_cast<int>(Out.Points.size());
			for (const double Across : { -Half, Half })
			{
				for (const double Z : { Work.Skirt, Top })
				{
					Corner(Out, { X + Way.X * Half - Way.Y * Across, Y + Way.Y * Half + Way.X * Across, Work.Base + Z }, Way, Across / 100.0, Z / 100.0, 10.0, Z < 0.0 ? 0.6 : 1.0, 0.0, 0.0, Work);
				}
			}
			Face(Out, First, First + 2, First + 3, Way);
			Face(Out, First, First + 3, First + 1, Way);
		}
	}

	/** The city keeps a roof without walls as a block down to the ground: here it becomes a slab on posts. */
	void AddCanopy(FShell& Out, FWork& Work, const std::vector<std::vector<FRun>>& Runs) const
	{
		constexpr double Thick = 45.0;
		Work.RoofKind = Work.Real->RoofType > 10 ? 9.f : 11.f;
		AddRoof(Out, Work);
		// Seen from below
		const FVec3 Down{ 0.0, 0.0, -1.0 };
		for (size_t At = 0; At + 2 < Work.Real->Roof.size(); At += 3)
		{
			const int First = static_cast<int>(Out.Points.size());
			for (size_t Side = 0; Side < 3; ++Side)
			{
				const FVec3& Point = Work.Points[Work.Real->Roof[At + Side]];
				Corner(Out, { Point.X, Point.Y, Work.Base + Point.Z - Thick }, Down, Point.X / 100.0, Point.Y / 100.0, 10.0, 0.7, 0.0, 0.0, Work);
			}
			Face(Out, First, First + 1, First + 2, Down);
		}
		for (size_t Number = 0; Number < Work.Real->Walls.size(); ++Number)
		{
			const FRealWall& Wall = Work.Real->Walls[Number];
			for (size_t At = 0; At + 1 < Wall.Top.size(); ++At)
			{
				const FVec3 &A = Work.Points[Wall.Top[At]], &B = Work.Points[Wall.Top[At + 1]];
				const FOutside N = Outside(A, B);
				const FVec3 Normal{ N.X, N.Y, 0.0 };
				const double Length = std::hypot(B.X - A.X, B.Y - A.Y);
				const int First = static_cast<int>(Out.Points.size());
				for (const FVec3* Point : { &A, &B })
				{
					for (const double Z : { Point->Z - Thick, Point->Z })
					{
						Corner(Out, { Point->X, Point->Y, Work.Base + Z }, Normal, (Point == &A ? 0.0 : Length) / 100.0, Z / 100.0, 10.0, 1.0, 0.0, 0.0, Work);
					}
				}
				Face(Out, First, First + 2, First + 3, Normal);
				Face(Out, First, First + 3, First + 1, Normal);
			}
			for (const FRun& Run : Runs[Number])
			{
				const FVec3 &A = Work.Points[Wall.Top[Run.First]], &B = Work.Points[Wall.Top[Run.Last]];
				const double Length = std::hypot(B.X - A.X, B.Y - A.Y);
				if (Wall.Kind != ERealWall::Outer || Length < 300.0)
				{
					continue;
				}
				// From one end to the other, a little inside the edge
				const FOutside N = Outside(A, B);
				const double TX = (B.X - A.X) / Length, TY = (B.Y - A.Y) / Length;
				const int Gaps = std::max(1, static_cast<int>(std::lround((Length - 100.0) / 900.0)));
				for (int Post = 0; Post < Gaps; ++Post)
				{
					const double Along = 50.0 + (Length - 100.0) * Post / Gaps;
					AddPost(Out, Work, A.X + TX * Along - N.X * 50.0, A.Y + TY * Along - N.Y * 50.0, N, Run.Eaves - Thick * 0.5);
				}
			}
		}
	}

	static int CountModules(const FWork& Work, const FRun& Run) { return std::max(1, static_cast<int>(std::lround(Run.Length / Work.ModuleWidth))); }
	static int CountFloors(const FWork& Work, const FRun& Run) { return std::max(1, static_cast<int>(std::lround(Run.Eaves / Work.FloorHeight))); }
	/** Long and high enough for a module that is not squeezed. */
	static bool TakesModules(const FWork& Work, const FRun& Run)
	{
		return Run.Length > Work.ModuleWidth * 0.6 && Run.Eaves > Work.FloorHeight * 0.7;
	}

	static std::vector<FRun> SplitWall(const FWork& Work, const FRealWall& Wall)
	{
		std::vector<FRun> Runs;
		for (size_t At = 0; At + 1 < Wall.Top.size(); ++At)
		{
			const FVec3 &A = Work.Points[Wall.Top[At]], &B = Work.Points[Wall.Top[At + 1]];
			const double Length = std::hypot(B.X - A.X, B.Y - A.Y);
			if (Length < 1.0)
			{
				continue;
			}
			const double Eaves = std::min(A.Z, B.Z);
			const bool bLevel = std::fabs(A.Z - B.Z) < 40.0;
			if (!Runs.empty() && Runs.back().Last == At && std::fabs(Runs.back().Eaves - Eaves) < 60.0)
			{
				FRun& Before = Runs.back();
				Before.Last = At + 1;
				Before.Eaves = std::min(Before.Eaves, Eaves);
				Before.Length += Length;
				Before.bLevel = Before.bLevel && bLevel;
				continue;
			}
			Runs.push_back({ At, At + 1, Eaves, Length, bLevel });
		}
		return Runs;
	}

	int NameIndex(const std::string& Name)
	{
		const auto Found = Known.find(Name);
		if (Found != Known.end())
		{
			return Found->second;
		}
		const int Index = static_cast<int>(Plan.Modules.Names.size());
		Plan.Modules.Names.push_back(Name);
		Known.emplace(Name, Index);
		return Index;
	}

	void PutModule(const FWork& Work, ESlot Slot, double X, double Y, double Z, double Yaw, double ScaleX, double ScaleY, double ScaleZ, int64_t Number)
	{
		const double Pick = Hash01(Number, Work.Seed, 23);
		std::string Name;
		if (Work.Kit)
		{
			Name = PickModule(*Work.Kit, Slot, Pick);
			if (Name.empty())
			{
				return;
			}
		}
		else
		{
			Name = SlotName(BuiltInSlot(Slot));
		}
		FPart Part;
		Part.Name = NameIndex(Work.Prefix + Name);
		Part.X = Input.X + X;
		Part.Y = Input.Y + Y;
		Part.Z = Work.Base + Z;
		Part.Yaw = Yaw;
		Part.Scale = ScaleX;
		Part.ScaleY = ScaleY / ScaleX;
		Part.ScaleZ = ScaleZ / ScaleX;
		Part.House = Work.Data[0];
		Part.Light = static_cast<float>(Hash01(Number, Work.Seed, 41));
		Part.Wear = Work.Data[2];
		Plan.Modules.Parts.push_back(Part);
	}

	/** Modules of one piece of wall, from the ground to the eaves. */
	void AddModules(const FWork& Work, const FRealWall& Wall, const FRun& Run, bool bEntrance, bool bCorner, int64_t Number)
	{
		const FVec3 &A = Work.Points[Wall.Top[Run.First]], &B = Work.Points[Wall.Top[Run.Last]];
		const FOutside N = Outside(A, B);
		const double Yaw = std::atan2(N.Y, N.X);
		const int Count = CountModules(Work, Run), Floors = CountFloors(Work, Run);
		const double ScaleY = Run.Length / (Count * Work.ModuleWidth), ScaleZ = Run.Eaves / (Floors * Work.FloorHeight);
		const double StepZ = Run.Eaves / Floors;
		const bool bShop = Work.Real->Kind == ERealKind::Shop;
		for (int Index = 0; Index < Count; ++Index)
		{
			const double T = (Index + 0.5) / Count;
			const double X = Mix(A.X, B.X, T), Y = Mix(A.Y, B.Y, T);
			for (int Floor = 0; Floor < Floors; ++Floor)
			{
				const int64_t Own = Number * 4096 + Index * 64 + Floor;
				const double R = Hash01(Own, Work.Seed, 5);
				// Balconies belong to flats
				if (Work.Real->Set == EPartSet::Hall)
				{
					// Tall sheet metal: gates and doors below, a band of windows at the top of the front
					const ESlot Hall = Floor > 0 ? (Floor == Floors - 1 && (bEntrance || R < 0.3) ? ESlot::TopWindow : FloorSlot(ESlot::Wall, Floor, Floors)) : bEntrance && Index % 10 == std::min(Count, 10) / 2 ? ESlot::Door : bEntrance && Index % 3 == 1 ? ESlot::Shop : R < 0.06 ? ESlot::GroundWindowB : ESlot::GroundWall;
					if (Floor == 0)
					{
						PutModule(Work, ESlot::Foot, X, Y, 0.0, Yaw, 1.0, ScaleY, 1.0, Own + 1000000007);
					}
					PutModule(Work, Hall, X, Y, Floor * StepZ, Yaw, 1.0, ScaleY, ScaleZ, Own);
					continue;
				}
				if (Work.Real->Set == EPartSet::Works && Floor == 0 && bEntrance && Index % 6 == 1)
				{
					PutModule(Work, ESlot::Foot, X, Y, 0.0, Yaw, 1.0, ScaleY, 1.0, Own + 1000000007);
					PutModule(Work, ESlot::Shop, X, Y, 0.0, Yaw, 1.0, ScaleY, ScaleZ, Own);
					continue;
				}
				if (Work.Real->Set == EPartSet::Flats && Floor > 0)
				{
					// Balconies hang one above the other
					PutModule(Work, FloorSlot(R < 0.06 ? ESlot::Wall : Work.Real->Kind == ERealKind::Home && Hash01(Number * 64 + Index, Work.Seed, 9) < 0.34 ? ESlot::WindowB : ESlot::Window, Floor, Floors), X, Y, Floor * StepZ, Yaw, 1.0, ScaleY, ScaleZ, Own);
					continue;
				}
				ESlot Slot = R < 0.12 ? ESlot::Wall : R < 0.34 && Work.Real->Kind != ERealKind::Office ? ESlot::WindowB : ESlot::Window;
				if (Floor == 0)
				{
					// One door for every stretch of eight modules
					const bool bDoor = bEntrance && Index % 8 == std::min(Count, 8) / 2;
					Slot = bDoor ? ESlot::Door : bShop && bEntrance ? ESlot::Shop : Slot == ESlot::Wall ? ESlot::GroundWall : ESlot::GroundWindow;
					PutModule(Work, ESlot::Foot, X, Y, 0.0, Yaw, 1.0, ScaleY, 1.0, Own + 1000000007);
				}
				PutModule(Work, Floor ? FloorSlot(Slot, Floor, Floors) : Slot, X, Y, Floor * StepZ, Yaw, 1.0, ScaleY, ScaleZ, Own);
			}
			if (Run.bLevel && Work.RoofKind == 11.f && (Work.Kit ? Work.Kit->Has(ESlot::Edge) : Work.Real->Set != EPartSet::Style || StyleIsFlat(StyleOf(Work))))
			{
				PutModule(Work, ESlot::Edge, X, Y, Run.Eaves, Yaw, 1.0, ScaleY, 1.0, Number * 4096 + Index * 64 + 63);
			}
		}
		for (int Floor = 0; bCorner && Floor < Floors; ++Floor)
		{
			PutModule(Work, FloorSlot(ESlot::Corner, Floor, Floors), A.X, A.Y, Floor * StepZ, Yaw, 1.0, 1.0, ScaleZ, Number * 4096 + 3000 + Floor);
		}
	}

	/** Old houses with a flat roof come from the modern parts, their walls end in a parapet. */
	int StyleOf(const FWork& Work) const
	{
		return Work.Real->Kind == ERealKind::Office && Work.Real->RoofType <= 10 ? static_cast<int>(EStyle::Modern) : Input.Style;
	}

	/** Whether the wall with its middle at this place is seen from outside. */
	static bool IsOuterGable(const FWork& Work, double X, double Y)
	{
		for (const FRealWall& Wall : Work.Real->Walls)
		{
			const FVec3 &A = Work.Points[Wall.Top.front()], &B = Work.Points[Wall.Top.back()];
			if (Wall.Kind == ERealWall::Outer && std::hypot((A.X + B.X) * 0.5 - X, (A.Y + B.Y) * 0.5 - Y) < 50.0)
			{
				return true;
			}
		}
		return false;
	}

	/** Does another house stand at this place? In cm from the corner of the tile. */
	bool IsInOther(const FWork& Work, double X, double Y) const
	{
		const double S = Input.Stretch, PX = X / S, PY = Y / S;
		return std::any_of(Input.Houses->begin(), Input.Houses->end(), [&](const FRealHouse& Other)
		{
			return &Other != Work.Real && PX > Other.Low.X && PX < Other.High.X && PY > Other.Low.Y && PY < Other.High.Y && Other.Contains(PX, PY);
		});
	}

	/** The roof of a house near the camera reaches beyond all walls that have no neighbour, at the eaves and at the gables. */
	void AddOverhang(FShell& Out, const FWork& Work) const
	{
		struct FEdge
		{
			uint16_t A = 0;
			uint16_t B = 0;
			FOutside N;
			/** Of the roof above it. */
			FVec3 Roof;
			double Over = 0.0;
		};
		// By style, the eaves of the built-in roofs in scripts/living-world/buildings.mjs are alike
		static const double Overs[] = { 45.0, 35.0, 50.0, 50.0, 85.0, 40.0, 80.0, 50.0, 40.0 };
		constexpr double Thick = 14.0;
		const double Usual = Overs[std::max(0, std::min(Input.Style, 8))] * (Work.Kit ? std::clamp(Work.Kit->Verge, 0.25, 2.5) : 1.0);
		const std::vector<uint16_t>& Roof = Work.Real->Roof;
		std::vector<FEdge> Edges;
		for (const FRealWall& Wall : Work.Real->Walls)
		{
			for (size_t At = 0; Wall.Kind == ERealWall::Outer && At + 1 < Wall.Top.size(); ++At)
			{
				FEdge Edge;
				Edge.A = Wall.Top[At];
				Edge.B = Wall.Top[At + 1];
				const FVec3 &A = Work.Points[Edge.A], &B = Work.Points[Edge.B];
				if (std::hypot(B.X - A.X, B.Y - A.Y) < 50.0)
				{
					continue;
				}
				Edge.N = Outside(A, B);
				for (size_t Tri = 0; Tri + 2 < Roof.size() && Edge.Over <= 0.0; Tri += 3)
				{
					const auto Has = [&](uint16_t Index) { return Roof[Tri] == Index || Roof[Tri + 1] == Index || Roof[Tri + 2] == Index; };
					if (!Has(Edge.A) || !Has(Edge.B))
					{
						continue;
					}
					const FVec3 &P = Work.Points[Roof[Tri]], &Q = Work.Points[Roof[Tri + 1]], &R = Work.Points[Roof[Tri + 2]];
					const double UX = Q.X - P.X, UY = Q.Y - P.Y, UZ = Q.Z - P.Z, VX = R.X - P.X, VY = R.Y - P.Y, VZ = R.Z - P.Z;
					FVec3 N{ UY * VZ - UZ * VY, UZ * VX - UX * VZ, UX * VY - UY * VX };
					const double L = std::sqrt(N.X * N.X + N.Y * N.Y + N.Z * N.Z) * (N.Z < 0.0 ? -1.0 : 1.0);
					if (std::fabs(L) < 1.0)
					{
						continue;
					}
					N = { N.X / L, N.Y / L, N.Z / L };
					const double Flat = std::hypot(N.X, N.Y), Down = N.X * Edge.N.X + N.Y * Edge.N.Y;
					// Flat roofs end at their wall, steep ones are walls. The upper side of a roof has its ridge there
					if (Flat < 0.12 || N.Z < 0.3 || Down < -0.2 * Flat)
					{
						break;
					}
					Edge.Roof = N;
					// Down the slope not so far that it hangs in front of the windows
					Edge.Over = std::min(Usual, Down > 0.2 * Flat ? 45.0 * N.Z / Down : Usual);
				}
				const double MX = (A.X + B.X) * 0.5 + Edge.N.X * Edge.Over * 2.0, MY = (A.Y + B.Y) * 0.5 + Edge.N.Y * Edge.Over * 2.0;
				if (Edge.Over > 5.0 && !IsInOther(Work, MX, MY))
				{
					Edges.push_back(Edge);
				}
			}
		}
		// The outer corner of a roof belongs to both of its edges
		const auto Reach = [&](const FEdge& Edge, uint16_t At, bool& bOpen)
		{
			FOutside Move{ Edge.N.X * Edge.Over, Edge.N.Y * Edge.Over };
			bOpen = true;
			for (const FEdge& Other : Edges)
			{
				if (&Other == &Edge || (Other.A != At && Other.B != At) || (At == Edge.A ? Other.B != At : Other.A != At))
				{
					continue;
				}
				bOpen = false;
				const double C = Edge.N.X * Other.N.X + Edge.N.Y * Other.N.Y, S = 1.0 - C * C;
				if (S > 0.05)
				{
					const double One = (Edge.Over - C * Other.Over) / S, Two = (Other.Over - C * Edge.Over) / S;
					Move = { Edge.N.X * One + Other.N.X * Two, Edge.N.Y * One + Other.N.Y * Two };
				}
				break;
			}
			const FVec3& Point = Work.Points[At];
			return FVec3{ Point.X + Move.X, Point.Y + Move.Y, Point.Z - (Edge.Roof.X * Move.X + Edge.Roof.Y * Move.Y) / Edge.Roof.Z };
		};
		for (const FEdge& Edge : Edges)
		{
			bool bOpenA = false, bOpenB = false;
			const FVec3 &A = Work.Points[Edge.A], &B = Work.Points[Edge.B];
			const FVec3 C = Reach(Edge, Edge.B, bOpenB), D = Reach(Edge, Edge.A, bOpenA);
			const double Flat = std::hypot(Edge.Roof.X, Edge.Roof.Y), DX = Edge.Roof.X / Flat, DY = Edge.Roof.Y / Flat;
			const auto Put = [&](const FVec3& Point, double Lower, const FVec3& Normal, double Kind, double Shade)
			{
				const double X = Point.X - Work.Points[0].X, Y = Point.Y - Work.Points[0].Y;
				Corner(Out, { Point.X, Point.Y, Work.Base + Point.Z - Lower }, Normal, (Y * DX - X * DY) / 100.0, (X * DX + Y * DY) / std::max(Edge.Roof.Z, 0.05) / 100.0, Kind, Shade, 0.0, 0.0, Work);
			};
			const auto Quad = [&](const FVec3& One, double L1, const FVec3& Two, double L2, const FVec3& Three, double L3, const FVec3& Four, double L4, const FVec3& Normal, double Kind, double Shade)
			{
				const int First = static_cast<int>(Out.Points.size());
				Put(One, L1, Normal, Kind, Shade);
				Put(Two, L2, Normal, Kind, Shade);
				Put(Three, L3, Normal, Kind, Shade);
				Put(Four, L4, Normal, Kind, Shade);
				Face(Out, First, First + 1, First + 2, Normal);
				Face(Out, First, First + 2, First + 3, Normal);
			};
			constexpr double Beam = 4.0, Trim = 6.0;
			Quad(A, 0.0, B, 0.0, C, 0.0, D, 0.0, Edge.Roof, Work.RoofKind, 1.0);
			Quad(A, Thick, B, Thick, C, Thick, D, Thick, { -Edge.Roof.X, -Edge.Roof.Y, -Edge.Roof.Z }, Beam, 0.6);
			const FVec3 Ahead{ Edge.N.X, Edge.N.Y, 0.0 };
			Quad(D, 0.0, C, 0.0, C, Thick, D, Thick, Ahead, Trim, 1.0);
			// From left to right as seen from outside: A, B
			const double L = std::max(std::hypot(B.X - A.X, B.Y - A.Y), 1.0);
			const FVec3 Along{ (B.X - A.X) / L, (B.Y - A.Y) / L, 0.0 };
			if (bOpenA)
			{
				Quad(A, 0.0, D, 0.0, D, Thick, A, Thick, { -Along.X, -Along.Y, 0.0 }, Trim, 1.0);
			}
			if (bOpenB)
			{
				Quad(B, 0.0, C, 0.0, C, Thick, B, Thick, Along, Trim, 1.0);
			}
		}
	}

	/** A plain gable roof over a rectangle can come from the roof modules of a kit. */
	bool AddKitRoof(const FWork& Work)
	{
		const FRealHouse& Real = *Work.Real;
		if (!Work.Kit || Work.Kit->bFlat || Real.Points.size() != 6 || Real.Walls.size() != 4 || Real.RoofType != 31)
		{
			return false;
		}
		const FRealWall *Side = nullptr, *Other = nullptr;
		for (const FRealWall& Wall : Real.Walls)
		{
			if (Wall.Top.size() == 2)
			{
				(Side ? Other : Side) = &Wall;
			}
		}
		if (!Side || !Other)
		{
			return false;
		}
		const FVec3 &A = Work.Points[Side->Top[0]], &B = Work.Points[Side->Top[1]], &C = Work.Points[Other->Top[0]], &D = Work.Points[Other->Top[1]];
		const double Wide = std::hypot(B.X - A.X, B.Y - A.Y), Deep = std::hypot((C.X + D.X - A.X - B.X) * 0.5, (C.Y + D.Y - A.Y - B.Y) * 0.5);
		// The corners have to be square
		if (std::fabs((B.X - A.X) * (C.X - B.X) + (B.Y - A.Y) * (C.Y - B.Y)) > 0.05 * Wide * Deep || std::fabs(A.Z - C.Z) > 60.0)
		{
			return false;
		}
		int Best = 0;
		for (int Try = 2; Try <= 4; ++Try)
		{
			const double Scale = Deep / (Try * Work.ModuleWidth);
			if (CanBuild(*Work.Kit, Try) && Scale > 0.7 && Scale < 1.7 && (!Best || std::fabs(std::log(Scale)) < std::fabs(std::log(Deep / (Best * Work.ModuleWidth)))))
			{
				Best = Try;
			}
		}
		if (!Best)
		{
			return false;
		}
		const double Scale = Deep / (Best * Work.ModuleWidth);
		const int Count = std::max(1, static_cast<int>(std::lround(Wide / Work.ModuleWidth)));
		const FOutside N = Outside(A, B);
		const double Yaw = std::atan2(N.Y, N.X), MX = (A.X + B.X + C.X + D.X) * 0.25, MY = (A.Y + B.Y + C.Y + D.Y) * 0.25, Top = std::min(A.Z, C.Z);
		// Along +Y of the module, that is from B to A
		const double TX = -N.Y, TY = N.X;
		for (int Index = 0; Index < Count; ++Index)
		{
			const double Along = (Index - (Count - 1) * 0.5) * Wide / Count;
			PutModule(Work, RoofSlot(ESlot::Roof2, Best), MX + TX * Along, MY + TY * Along, Top, Yaw, Scale, Wide / (Count * Work.ModuleWidth), Scale, 900000 + Index);
		}
		const ESlot Open = RoofSlot(ESlot::RoofEndOpen2, Best);
		const auto IsFree = [&](double Way)
		{
			const double X = MX + Way * TX * Wide * 0.5, Y = MY + Way * TY * Wide * 0.5;
			return Work.Kit->Has(Open) && IsOuterGable(Work, X, Y) && !IsInOther(Work, X + Way * TX * 120.0, Y + Way * TY * 120.0);
		};
		// Both gables are alike, but no overhang into the house next door
		const bool bFree[] = { IsFree(1.0), IsFree(-1.0) };
		const ESlot End = bFree[0] || bFree[1] ? Open : RoofSlot(ESlot::RoofEnd2, Best);
		for (const double Way : { 1.0, -1.0 })
		{
			PutModule(Work, End, MX + Way * TX * Wide * 0.5, MY + Way * TY * Wide * 0.5, Top, Way > 0.0 ? Yaw : Yaw + Pi, Scale, Scale * StretchOf(*Work.Kit, End, !bFree[Way > 0.0 ? 0 : 1]), Scale, Way > 0.0 ? 910000 : 910001);
		}
		return true;
	}

	bool IsFree(double X, double Y, bool bReplaced) const
	{
		for (const FFreeArea& Area : Input.KeepFree)
		{
			if ((X - Area.X) * (X - Area.X) + (Y - Area.Y) * (Y - Area.Y) < Area.Radius * Area.Radius)
			{
				return false;
			}
		}
		// The ground around an own model is kept free for it
		return bReplaced || !Input.IsTaken || !Input.IsTaken(X, Y);
	}

	void TakeGround(const FRealHouse& Real)
	{
		const double S = Input.Stretch;
		for (double X = Input.X + Real.Low.X * S - 250.0; X <= Input.X + Real.High.X * S + 500.0; X += 250.0)
		{
			for (double Y = Input.Y + Real.Low.Y * S - 250.0; Y <= Input.Y + Real.High.Y * S + 500.0; Y += 250.0)
			{
				if (Real.Contains((X - Input.X) / S, (Y - Input.Y) / S))
				{
					// One cell more to every side, a crown is wide
					for (const double Off : { -400.0, 400.0 })
					{
						Plan.Modules.Taken.insert(FTownPlan::Cell(X + Off, Y));
						Plan.Modules.Taken.insert(FTownPlan::Cell(X, Y + Off));
					}
				}
			}
		}
	}

	void Add(int Index, const FRealHouse& Real)
	{
		const double S = Input.Stretch;
		FPlacedHouse Placed;
		Placed.Index = Index;
		Placed.X = Input.X + (Real.Low.X + Real.High.X) * 0.5 * S;
		Placed.Y = Input.Y + (Real.Low.Y + Real.High.Y) * 0.5 * S;
		Placed.HalfX = (Real.High.X - Real.Low.X) * 0.5 * S;
		Placed.HalfY = (Real.High.Y - Real.Low.Y) * 0.5 * S;
		Placed.Height = Real.High.Z * Input.Height;
		const bool bReplaced = Input.Replaced.count(Real.Id) > 0;
		if (!IsFree(Placed.X, Placed.Y, bReplaced))
		{
			return;
		}

		FWork Work;
		Work.Real = &Real;
		Work.Points.reserve(Real.Points.size());
		double Low = 1e9, High = -1e9, Dry = -1e9, Wet = 1e9;
		for (const FVec3& Point : Real.Points)
		{
			Work.Points.push_back({ Point.X * S, Point.Y * S, Point.Z * Input.Height });
			const double X = Input.X + Point.X * S, Y = Input.Y + Point.Y * S;
			double Height = 0.0, Shore = 0.0;
			if (!IsFree(X, Y, bReplaced))
			{
				return;
			}
			if (Input.Ground && Input.Ground->Read(X, Y, Height, Shore))
			{
				Low = std::min(Low, Height);
				High = std::max(High, Height);
				Dry = std::max(Dry, Shore);
				Wet = std::min(Wet, Shore);
			}
		}
		// Unknown ground, or the map has open water where the city has a house. Single known ones stand on pontoons and quays, those may be further out
		if (High < Low || Dry < (Input.bOnly ? -20000.0 : -4000.0))
		{
			return;
		}
		if (Input.bMade && (Wet < 1200.0 || Low < 60.0 || High - Low > 800.0))
		{
			return;
		}
		Low = std::max(Low, -600.0);
		// On a slope the upper side sinks in a little, as it does in the city
		Work.Base = std::max(Low + std::min(High - Low, 150.0), 250.0) + 12.0;
		Work.Skirt = Low - Work.Base - 150.0;
		const uint32_t Hash = HashText(Real.Id);
		const auto Random = [Hash](int64_t Number) { return Hash01(Number, 61, Hash); };
		Work.Seed = static_cast<int>(Hash & 0x7fffffff);
		Work.Data = { static_cast<float>(Random(1)), static_cast<float>(Random(2)), static_cast<float>(Random(3)) };
		Placed.Z = Work.Base;
		TakeGround(Real);

		// The longest outer wall is the front
		size_t Front = 0;
		double Longest = 0.0, Highest = 0.0;
		std::vector<std::vector<FRun>> Runs(Real.Walls.size());
		for (size_t At = 0; At < Real.Walls.size(); ++At)
		{
			const FRealWall& Wall = Real.Walls[At];
			Runs[At] = SplitWall(Work, Wall);
			const FVec3 &A = Work.Points[Wall.Top.front()], &B = Work.Points[Wall.Top.back()];
			const double Length = std::hypot(B.X - A.X, B.Y - A.Y);
			if (Wall.Kind == ERealWall::Outer && Length > Longest)
			{
				Longest = Length;
				Front = At;
				const FOutside N = Outside(A, B);
				Placed.Yaw = std::atan2(N.Y, N.X);
			}
			for (const FRun& Run : Runs[At])
			{
				Highest = Wall.Kind == ERealWall::Outer ? std::max(Highest, Run.Eaves) : Highest;
			}
		}
		if (bReplaced)
		{
			Placed.bReplaced = true;
			Placed.Floors = std::max(1, static_cast<int>(std::lround(Highest / 300.0)));
			Plan.Houses.push_back(Placed);
			return;
		}

		if (Real.Kind == ERealKind::Roof && Highest > 250.0)
		{
			AddCanopy(Plan.Shell, Work, Runs);
			++Plan.Modules.Houses;
			Plan.Houses.push_back(Placed);
			return;
		}

		const bool bPitched = Real.RoofType > 10;
		const bool bLiving = Real.Kind == ERealKind::Home || Real.Kind == ERealKind::Shop || Real.Kind == ERealKind::Warehouse || Real.Kind == ERealKind::Office;
		const int Style = StyleOf(Work);
		const bool bModern = Style == static_cast<int>(EStyle::Modern);
		const int PlainFloors = std::max(1, static_cast<int>(std::lround(Highest / 300.0)));
		if (bLiving)
		{
			const EHouseKind Use = Real.Set != EPartSet::Style ? PartSet(Real.Set).Kind : Real.Kind == ERealKind::Warehouse ? EHouseKind::Warehouse : Real.Kind == ERealKind::Home ? EHouseKind::Home : EHouseKind::Shop;
			Placed.Kit = PickKit(Input.Kits, Style, Use, Random(4));
			if (Placed.Kit >= 0)
			{
				const FKitRules& Kit = Input.Kits[static_cast<size_t>(Placed.Kit)];
				const int KitFloors = std::max(1, static_cast<int>(std::lround(Highest / Kit.Height)));
				// Kits know how high they may become
				if (KitFloors < Kit.MinFloors || KitFloors > std::max(Kit.MaxFloors, Kit.MinFloors))
				{
					Placed.Kit = -1;
				}
			}
		}
		Work.Kit = Placed.Kit >= 0 ? &Input.Kits[static_cast<size_t>(Placed.Kit)] : nullptr;
		Work.Prefix = Work.Kit ? "Kit/" + Work.Kit->Name + "/" : std::string("SM_LW_") + (Real.Set != EPartSet::Style ? PartSet(Real.Set).Name : StyleName(Style)) + "_";
		Work.ModuleWidth = Work.Kit ? Work.Kit->Width : 300.0;
		Work.FloorHeight = Work.Kit ? Work.Kit->Height : Real.Set != EPartSet::Style ? PartSet(Real.Set).Height : StyleHeight(Style);
		// Glass towers and everything without floors stay as they are
		Work.bModules = bLiving && PlainFloors <= 16;
		Work.Facade = !bLiving || Real.Set == EPartSet::Hall ? 0.f : bModern || Real.Set != EPartSet::Style || Work.Real->Kind == ERealKind::Warehouse ? FacadeWide : FacadeNarrow;
		// The same as on the modules of this style, or a house would change its wall as you come nearer: STYLES in scripts/living-world/buildings.mjs
		static const float StyleWalls[] = { 26.f, 26.f, 0.f, 3.f, 0.f, 0.f, 3.f, 3.f, 10.f };
		Work.WallKind = Real.Set != EPartSet::Style ? static_cast<float>(PartSet(Real.Set).Wall) : StyleWalls[std::max(0, std::min(Style, 8))];
		Work.RoofKind = !bPitched ? 11.f : Real.Kind == ERealKind::Church ? 24.f : Real.Kind == ERealKind::Warehouse || Real.Kind == ERealKind::Tower ? 9.f : Random(5) < 0.7 ? 7.f : 8.f;
		if (Work.Kit)
		{
			Work.WallKind = Work.Kit->WallKind >= 0 ? static_cast<float>(Work.Kit->WallKind) : Work.WallKind;
			Work.RoofKind = bPitched && Work.Kit->RoofKind >= 0 ? static_cast<float>(Work.Kit->RoofKind) : Work.RoofKind;
		}
		if (bLiving && PlainFloors > 16)
		{
			Work.WallKind = 15.f;
			Work.Facade = 0.f;
		}
		else if (Real.Kind == ERealKind::Tower)
		{
			Work.WallKind = 10.f;
		}
		else if (Real.Kind == ERealKind::Church)
		{
			// Green copper
			Work.Data[0] *= 0.45f;
		}
		Work.WallKind = Real.WallKind >= 0 && !Work.Kit ? static_cast<float>(Real.WallKind) : Work.WallKind;
		Work.RoofKind = Real.RoofKind >= 0 && !Work.Kit ? static_cast<float>(Real.RoofKind) : Work.RoofKind;
		Placed.bModules = Work.bModules;
		Placed.Floors = std::max(1, static_cast<int>(std::lround(Highest / Work.FloorHeight)));

		const bool bOwnRoof = Work.Kit && static_cast<size_t>(Placed.Kit) < Input.OwnRoofs.size() && Input.OwnRoofs[static_cast<size_t>(Placed.Kit)];
		const bool bDetail = Input.bDetail && Work.bModules;
		const bool bKitRoof = bDetail && AddKitRoof(Work);
		if (!bKitRoof)
		{
			FShell& Roofs = bOwnRoof ? Plan.Roofs[static_cast<size_t>(Placed.Kit)] : Plan.Shell;
			AddRoof(Roofs, Work);
			if (bDetail && bPitched)
			{
				AddOverhang(Roofs, Work);
			}
		}
		for (size_t At = 0; At < Real.Walls.size(); ++At)
		{
			const FRealWall& Wall = Real.Walls[At];
			for (size_t Piece = 0; Piece < Runs[At].size(); ++Piece)
			{
				const FRun& Run = Runs[At][Piece];
				if (Wall.Kind == ERealWall::Glass)
				{
					AddWall(Plan.Shell, Work, Wall.Top, Run.First, Run.Last, Real.GlassFrom * Input.Height, 15.0, nullptr);
					continue;
				}
				const bool bOuter = Wall.Kind == ERealWall::Outer;
				const bool bFits = bOuter && TakesModules(Work, Run);
				if (!(bFits && bDetail))
				{
					AddWall(Plan.Shell, Work, Wall.Top, Run.First, Run.Last, Work.Skirt, Work.WallKind + (bFits ? Work.Facade : 0.f), &Run);
					continue;
				}
				// The gable above the modules
				if (!Run.bLevel && !bKitRoof)
				{
					AddWall(Plan.Shell, Work, Wall.Top, Run.First, Run.Last, Run.Eaves, Work.WallKind, nullptr);
				}
				bool bCorner = false;
				if (Piece == 0)
				{
					const FOutside N = Outside(Work.Points[Wall.Top[Run.First]], Work.Points[Wall.Top[Run.Last]]);
					for (size_t Next = 0; Next < Real.Walls.size() && !bCorner; ++Next)
					{
						const FRealWall& Beside = Real.Walls[Next];
						if (Next != At && Beside.Kind == ERealWall::Outer && Beside.Top.back() == Wall.Top.front())
						{
							const FOutside M = Outside(Work.Points[Beside.Top.front()], Work.Points[Beside.Top.back()]);
							// Square, and seen from outside
							bCorner = -M.X * N.Y + M.Y * N.X > 0.97;
						}
					}
				}
				AddModules(Work, Wall, Run, At == Front, bCorner, static_cast<int64_t>(At) * 16 + static_cast<int64_t>(Piece));
			}
		}
		++Plan.Modules.Houses;
		Plan.Houses.push_back(Placed);
	}
};
}
