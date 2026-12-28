// Compiled by city-plan.test.mjs: made up cities with streets and blocks, for every style. No Unreal needed.
#include "CityPlanner.h"

#include <cstdio>
#include <map>
#include <set>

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

static FBuilt BuildTile(FCityPlanInput& Input, int North, int East, bool bDetail, double Slope = 0.0)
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
	Out.Plan = FRealBuilder(Real).Build();
	return Out;
}

/** Names once, walls out, no house inside another one, also across the tiles. */
static void CheckHouses(int Style)
{
	FCityPlanInput Input = MakeInput(Style, 1757000.0);
	std::set<std::string> Ids;
	std::map<std::pair<int, int>, std::string> Ground;
	std::set<ERealKind> Kinds;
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
				CHECK(House.Walls.size() == 4 && House.High.Z > 200.0 && House.High.Z < 16000.0, "%s: %.0f cm hoch", House.Id.c_str(), House.High.Z);
				const double MX = (House.Low.X + House.High.X) * 0.5, MY = (House.Low.Y + House.High.Y) * 0.5;
				for (const FRealWall& Wall : House.Walls)
				{
					const FVec3 &A = House.Points[Wall.Top.front()], &B = House.Points[Wall.Top.back()];
					CHECK(-(B.Y - A.Y) * ((A.X + B.X) * 0.5 - MX) + (B.X - A.X) * ((A.Y + B.Y) * 0.5 - MY) > 0.0, "%s: Wand schaut nach innen", House.Id.c_str());
				}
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
	std::printf("%s %d  ", StyleName(Style), Count);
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
