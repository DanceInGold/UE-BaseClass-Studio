// Compiled by city-plan.test.mjs: made up cities with streets and blocks, for every style. No Unreal needed.
#include "CityPlanner.h"

#include <cstdio>
#include <map>
#include <set>
#include <tuple>

using namespace BcsLiving;

static int Problems = 0;
#define CHECK(Condition, ...) do { if (!(Condition)) { ++Problems; std::printf("Zeile %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (false)

/** A river from north to south, 600 m east of the middle of the city. */
static double ShoreOf(double Y) { return Y < 60000.0 ? 60000.0 - Y : Y > 90000.0 ? Y - 90000.0 : std::max(60000.0 - Y, Y - 90000.0); }

static FCityPlanInput MakeInput(int Style, double Population)
{
	FCityPlanInput Input;
	Input.City = { "PROBE10", 0.0, 0.0, Population, CityRadius(Population), Style, 77u + static_cast<uint32_t>(Style) };
	return Input;
}

static std::vector<FRealHouse> Plan(FCityPlanInput& Input, int North, int East)
{
	for (const auto& District : FCityPlanner::DistrictsOf(Input.City, North, East))
	{
		const FVec3 Middle = FCityPlanner::DistrictMiddle(Input.City, District.first, District.second);
		FDistrictGround Ground;
		Ground.Shore = ShoreOf(Middle.Y);
		Ground.Yaw = std::fabs(Ground.Shore) < 57000.0 ? 0.0 : Hash01(District.first, District.second, 3) * Pi * 0.5;
		Input.Grounds[FCityPlanner::DistrictKey(District.first, District.second)] = Ground;
	}
	return FCityPlanner(Input).Build(North, East);
}

struct FBuilt
{
	std::vector<FRealHouse> Houses;
	FRealPlan Plan;
};

static FBuilt BuildTile(FCityPlanInput& Input, int North, int East, bool bDetail, double Slope = 0.0, const std::string& Replaced = "", const std::vector<FModelGround>& Models = {})
{
	FBuilt Out;
	Out.Houses = Plan(Input, North, East);
	FGroundGrid Ground;
	Ground.Reset((North + 0.5) * CityTileSize, (East + 0.5) * CityTileSize, 34000.0, 2000.0);
	for (int Index = 0; Index < Ground.CountX * Ground.CountY; ++Index)
	{
		const double X = Ground.MinX + Index % Ground.CountX * Ground.Step, Y = Ground.MinY + Index / Ground.CountX * Ground.Step;
		Ground.Shore[static_cast<size_t>(Index)] = static_cast<float>(ShoreOf(Y));
		Ground.Height[static_cast<size_t>(Index)] = static_cast<float>(ShoreOf(Y) > 0.0 ? 300.0 + (X + 1.0e6) * Slope : -500.0);
	}
	FRealInput Real;
	Real.Houses = &Out.Houses;
	Real.X = North * CityTileSize;
	Real.Y = East * CityTileSize;
	Real.Style = Input.City.Style;
	Real.Ground = &Ground;
	Real.bMade = true;
	Real.bDetail = bDetail;
	Real.Models = Models;
	if (!Replaced.empty())
	{
		Real.Replaced.insert(Replaced);
	}
	Out.Plan = FRealBuilder(Real).Build();
	return Out;
}

/** The roof covers the ground of the house once and looks up everywhere. */
static void CheckRoof(const FRealHouse& House)
{
	double Roof = 0.0, Ground = 0.0;
	for (size_t At = 0; At < House.Roof.size(); At += 3)
	{
		const FVec3 &A = House.Points[House.Roof[At]], &B = House.Points[House.Roof[At + 1]], &C = House.Points[House.Roof[At + 2]];
		const double Area = ((B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X)) * 0.5;
		CHECK(Area >= -1.0, "%s: Dach schaut nach unten", House.Id.c_str());
		// An upright piece has no upper side. The game shows it from one side only, often the wrong one, and that looks like a hole
		const double UX = B.X - A.X, UY = B.Y - A.Y, UZ = B.Z - A.Z, VX = C.X - A.X, VY = C.Y - A.Y, VZ = C.Z - A.Z;
		CHECK(Area > 0.05 * 0.5 * std::sqrt(std::pow(UY * VZ - UZ * VY, 2) + std::pow(UZ * VX - UX * VZ, 2) + std::pow(UX * VY - UY * VX, 2)), "%s: Dachfläche steht senkrecht", House.Id.c_str());
		Roof += Area;
	}
	for (const FRealWall& Wall : House.Walls)
	{
		const FVec3 &A = House.Points[Wall.Top.front()], &B = House.Points[Wall.Top.back()];
		Ground += Wall.Kind == ERealWall::Glass ? 0.0 : (B.X * A.Y - A.X * B.Y) * 0.5;
	}
	// Roofs that run into another one lie on top of it for a bit
	CHECK(Roof > std::fabs(Ground) * 0.999 && Roof < std::fabs(Ground) * 1.25, "%s: %.0f m² Dach über %.0f m² Grund", House.Id.c_str(), Roof / 1e4, std::fabs(Ground) / 1e4);
}

/** Names once, walls out, no house inside another one, also across the tiles. */
static void CheckHouses(int Style)
{
	FCityPlanInput Input = MakeInput(Style, 1757000.0);
	std::set<std::string> Ids;
	std::map<std::pair<int, int>, std::string> Ground;
	std::set<ERealKind> Kinds;
	std::set<EPartSet> Sets;
	std::set<std::tuple<EPartSet, int, size_t>> Shapes;
	int Count = 0, Shared = 0, Wet = 0;
	for (int North = -2; North <= 2; ++North)
	{
		for (int East = -2; East <= 2; ++East)
		{
			const FBuilt Built = BuildTile(Input, North, East, false);
			for (const FPlacedHouse& Placed : Built.Plan.Houses)
			{
				const FRealHouse& House = Built.Houses[static_cast<size_t>(Placed.Index)];
				++Count;
				Kinds.insert(House.Kind);
				CHECK(Ids.insert(House.Id).second, "%s gibt es zweimal", House.Id.c_str());
				CHECK(std::count(House.Id.begin(), House.Id.end(), '_') == 5, "%s ist keine Kennung", House.Id.c_str());
				CHECK(House.Walls.size() >= 4 && House.High.Z > 200.0 && House.High.Z < 16000.0, "%s: %.0f cm hoch", House.Id.c_str(), House.High.Z);
				const double MY = (House.Low.Y + House.High.Y) * 0.5;
				for (const FRealWall& Wall : House.Walls)
				{
					// One step in from the middle of a wall is the house. Only the glass on a roof has the house on both sides
					const FVec3 &A = House.Points[Wall.Top.front()], &B = House.Points[Wall.Top.back()];
					const double L = std::hypot(B.X - A.X, B.Y - A.Y), NX = -(B.Y - A.Y) / L, NY = (B.X - A.X) / L;
					CHECK(L > 50.0 && House.Contains((A.X + B.X) * 0.5 - NX * 30.0, (A.Y + B.Y) * 0.5 - NY * 30.0), "%s: Wand schaut nach innen", House.Id.c_str());
				}
				CheckRoof(House);
				Wet += ShoreOf(East * CityTileSize + MY) < 1200.0;
				for (double X = House.Low.X; X < House.High.X; X += 100.0)
				{
					for (double Y = House.Low.Y; Y < House.High.Y; Y += 100.0)
					{
						if (House.Contains(X, Y) && House.Contains(X + 40.0, Y + 40.0) && House.Contains(X - 40.0, Y - 40.0))
						{
							// The same place in the city, whatever tile the house belongs to
							const auto Cell = std::make_pair(static_cast<int>(std::floor((North * CityTileSize + X) / 100.0)), static_cast<int>(std::floor((East * CityTileSize + Y) / 100.0)));
							const auto Known = Ground.emplace(Cell, House.Id);
							Shared += !Known.second && Known.first->second != House.Id;
						}
					}
				}
			}
		}
	}
	CHECK(Count > 800, "Baustil %d: nur %d Häuser", Style, Count);
	// Cells on a common wall may count for both
	CHECK(Shared < static_cast<int>(Ground.size()) / 40, "Baustil %d: %d von %zu m² doppelt bebaut", Style, Shared, Ground.size());
	CHECK(Wet == 0, "Baustil %d: %d Häuser im Wasser", Style, Wet);
	CHECK(Kinds.count(ERealKind::Home) && Kinds.count(ERealKind::Shop) && Kinds.count(ERealKind::Office), "Baustil %d: Arten fehlen", Style);
	// Factories and gardens lie further out
	for (int North = -16; North <= 16; North += 2)
	{
		for (int East = -16; East <= 16; East += 2)
		{
			for (const FRealHouse& House : Plan(Input, North, East))
			{
				CheckRoof(House);
				Sets.insert(House.Set);
				Shapes.insert({ House.Set, House.RoofType, House.Walls.size() });
			}
		}
	}
	CHECK(Sets.size() == 4, "Baustil %d: %zu Arten von Teilen", Style, Sets.size());
	CHECK(Shapes.size() >= 8, "Baustil %d: nur %zu verschiedene Formen", Style, Shapes.size());
	std::printf("%s %d, %zu Formen  ", StyleName(Style), Count, Shapes.size());
}

int main()
{
	for (int Style = 0; Style < 9; ++Style)
	{
		CheckHouses(Style);
	}
	std::printf("\n");

	// Near the camera whole modules, nothing squeezed
	FCityPlanInput Input = MakeInput(0, 1757000.0);
	const FBuilt Near = BuildTile(Input, 0, 0, true);
	CHECK(Near.Plan.Modules.Parts.size() > 5000 && Near.Plan.Modules.Parts.size() < 60000, "%zu Module", Near.Plan.Modules.Parts.size());
	for (const FPart& Part : Near.Plan.Modules.Parts)
	{
		CHECK(std::fabs(Part.Scale * Part.ScaleY - 1.0) < 0.02 && std::fabs(Part.Scale * Part.ScaleZ - 1.0) < 0.35, "Modul gestaucht auf %.2f x %.2f", Part.Scale * Part.ScaleY, Part.Scale * Part.ScaleZ);
	}

	// The same city again, and from far away with fewer houses on the same ground
	const std::vector<FRealHouse> Fine = Plan(Input, 0, 0), Again = Plan(Input, 0, 0);
	CHECK(Fine.size() == Again.size() && Fine.front().Id == Again.front().Id && Fine.back().Points[0].X == Again.back().Points[0].X, "dieselbe Stadt sieht anders aus");
	FCityPlanInput Far = Input;
	Far.bCoarse = true;
	const std::vector<FRealHouse> Coarse = Plan(Far, 0, 0);
	CHECK(Coarse.size() * 2 < Fine.size() && Coarse.size() > 20, "aus der Ferne %zu statt %zu Häuser", Coarse.size(), Fine.size());
	// A block with an own model keeps its houses
	const std::string Block = FCityPlanner::BlockOf(Fine[Fine.size() / 2].Id);
	Far.Keep.insert(Block);
	std::set<std::string> Wanted, Kept;
	for (const FRealHouse& House : Fine)
	{
		if (FCityPlanner::BlockOf(House.Id) == Block)
		{
			Wanted.insert(House.Id);
		}
	}
	for (const FRealHouse& House : Plan(Far, 0, 0))
	{
		if (FCityPlanner::BlockOf(House.Id) == Block)
		{
			Kept.insert(House.Id);
		}
	}
	CHECK(!Wanted.empty() && Wanted == Kept, "Block mit eigenem Modell: %zu statt %zu Häuser", Kept.size(), Wanted.size());

	// An own model as large as the house takes nobody else away, a large one takes what stands in it
	int Tried = 0;
	const auto Stands = [](const FBuilt& Built, const std::string& Id)
	{
		return std::count_if(Built.Plan.Houses.begin(), Built.Plan.Houses.end(), [&](const FPlacedHouse& Placed) { return Built.Houses[static_cast<size_t>(Placed.Index)].Id == Id; }) == 1;
	};
	for (size_t Index = 0; Index < Near.Plan.Houses.size() && Tried < 12; Index += 13)
	{
		const FPlacedHouse& Old = Near.Plan.Houses[Index];
		const std::string& Id = Near.Houses[static_cast<size_t>(Old.Index)].Id;
		++Tried;
		// Along its longest wall, like bcs.Towns.Replace puts it
		double Deep = 0.0, Wide = 0.0;
		for (const FVec3& Point : Near.Houses[static_cast<size_t>(Old.Index)].Points)
		{
			const double DX = Point.X - Old.X, DY = Point.Y - Old.Y;
			Deep = std::max(Deep, std::fabs(DX * std::cos(Old.Yaw) + DY * std::sin(Old.Yaw)));
			Wide = std::max(Wide, std::fabs(DY * std::cos(Old.Yaw) - DX * std::sin(Old.Yaw)));
		}
		const FBuilt Small = BuildTile(Input, 0, 0, true, 0.0, Id, { { Old.X, Old.Y, Old.Yaw, 500.0, 500.0 } });
		CHECK(Small.Plan.Houses.size() == Near.Plan.Houses.size() && Stands(Small, Id), "%s ersetzt: %zu statt %zu Häuser", Id.c_str(), Small.Plan.Houses.size(), Near.Plan.Houses.size());
		const FBuilt Same = BuildTile(Input, 0, 0, true, 0.0, Id, { { Old.X, Old.Y, Old.Yaw, Deep, Wide } });
		const FBuilt Big = BuildTile(Input, 0, 0, true, 0.0, Id, { { Old.X, Old.Y, Old.Yaw, 6000.0, 6000.0 } });
		CHECK(Near.Plan.Houses.size() - Same.Plan.Houses.size() <= 2, "%s: Modell im selben Grundriss nimmt %zu Nachbarn mit", Id.c_str(), Near.Plan.Houses.size() - Same.Plan.Houses.size());
		CHECK(Big.Plan.Houses.size() < Near.Plan.Houses.size() && Stands(Big, Id), "%s: großes Modell steht in anderen Häusern", Id.c_str());
	}
	CHECK(Tried > 5, "nur %d Häuser ersetzt", Tried);

	// Steep ground stays free, the city ends, and a second city takes its own part
	CHECK(BuildTile(Input, 0, 0, false, 0.9).Plan.Houses.size() < Near.Plan.Houses.size() / 4, "Häuser am Steilhang");
	const int Outside = static_cast<int>(Input.City.Radius / CityTileSize) + 2;
	CHECK(Plan(Input, Outside, 0).empty(), "Häuser außerhalb der Stadt");
	FCityPlanInput Beside = Input;
	Beside.Others = { { "ANDERE", 0.0, 0.0, 9.0e6, CityRadius(9.0e6), 0, 5 } };
	CHECK(Plan(Beside, 3, 3).empty(), "zwei Städte auf demselben Grund");
	// Parks stand alone, streets stay free of trees and no house stands on one
	int Parks = 0, Beside2 = 0;
	for (uint32_t Seed = 1; Seed <= 30; ++Seed)
	{
		FCityPlanInput Other = Input;
		Other.City.Seed = Seed;
		const FCityPlanner Planner(Other);
		for (int I = -9; I <= 9; ++I)
		{
			for (int J = -9; J <= 9; ++J)
			{
				if (Planner.KindOf(I, J) == EDistrict::Park)
				{
					++Parks;
					Beside2 += Planner.KindOf(I + 1, J) == EDistrict::Park || Planner.KindOf(I, J + 1) == EDistrict::Park || Planner.KindOf(I + 1, J + 1) == EDistrict::Park || Planner.KindOf(I + 1, J - 1) == EDistrict::Park;
				}
			}
		}
	}
	CHECK(Parks > 200 && Beside2 == 0, "%d Parks, %d davon nebeneinander", Parks, Beside2);
	std::vector<FBlockGround> Blocks;
	const std::vector<FRealHouse> Lined = FCityPlanner(Input).Build(0, 0, &Blocks);
	int Bare = 0, All = 0;
	for (double X = 0.0; X < CityTileSize; X += 210.0)
	{
		for (double Y = 0.0; Y < CityTileSize; Y += 210.0)
		{
			++All;
			Bare += IsBare(Blocks, X, Y);
		}
	}
	CHECK(Bare > All / 2 && Bare < All * 9 / 10, "%d von %d Plätzen ohne Bäume", Bare, All);
	CHECK(Blocks.size() > 10 && Lined.size() == Fine.size(), "%zu Blöcke", Blocks.size());
	for (const FBlockGround& Block2 : Blocks)
	{
		// The middle of the street beside the block, unless another district begins there
		const double Out = Block2.HalfV + Block2.Street * 0.25, X = Block2.X - Out * Block2.Sin, Y = Block2.Y + Out * Block2.Cos;
		const bool bOther = std::any_of(Blocks.begin(), Blocks.end(), [&Block2](const FBlockGround& Look) { return std::fabs(Look.Cos - Block2.Cos) > 1e-9; });
		CHECK(bOther || IsBare(Blocks, X, Y), "Bäume auf der Straße");
	}
	std::printf("nah %zu Häuser aus %zu Modulen, fern %zu, %d Probleme\n", Near.Plan.Houses.size(), Near.Plan.Modules.Parts.size(), Coarse.size(), Problems);
	return Problems ? 1 : 0;
}
