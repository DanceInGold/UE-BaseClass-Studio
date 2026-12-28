// Large cities without data: districts with streets and blocks. Makes the same houses that RealHouses.h reads from a file, so both are
// built the same way, far away with painted windows and near the camera from modules. Plain C++ without engine types,
// scripts/test/city-plan.test.mjs compiles it natively.
#pragma once

#include "HouseLayout.h"
#include "LivingMath.h"
#include "RealHouses.h"
#include "TownPlanner.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace BcsLiving
{
/** Places with fewer people are towns: rows along the shore from TownPlanner.h. */
constexpr double CityPeople = 100000.0;
/** Side of a piece of a city that is built at once, in cm. */
constexpr double CityTileSize = 40000.0;

/** From the middle to the last houses, in cm. */
inline double CityRadius(double Population) { return Limit(620.0 * std::sqrt(std::max(Population, 0.0)), 150000.0, 1800000.0); }

struct FCityArea
{
	/** Letters and digits, begins the name of every house. */
	std::string Name;
	/** Its middle. Every place below is measured from the middle of the city that is built. */
	double X = 0.0;
	double Y = 0.0;
	double Population = 500000.0;
	double Radius = 400000.0;
	int Style = 0;
	uint32_t Seed = 1;

	/** 1 in the middle, 0 where the city ends. */
	double Rank(double PX, double PY) const { return 1.0 - std::hypot(PX - X, PY - Y) / Radius; }
};

/** What the map knows about a district. */
struct FDistrictGround
{
	/** Direction of its streets in radians, along the shore where one is near. */
	double Yaw = 0.0;
	/** Distance to the shore in cm, below 0 at sea. */
	double Shore = 1e9;
};

enum class EDistrict : int
{
	/** Blocks around a yard, wall to wall. */
	Closed,
	/** The same without shared walls. */
	Open,
	/** Long houses with green in between. */
	Rows,
	/** Small houses with gardens. */
	Gardens,
	/** Offices, shops and towers. */
	Center,
	/** Halls and storehouses by the water. */
	Sheds,
	Park
};

struct FCityPlanInput
{
	FCityArea City;
	/** Other cities nearby. Every place belongs to the one whose middle is nearer, measured by its size. */
	std::vector<FCityArea> Others;
	std::unordered_map<uint64_t, FDistrictGround> Grounds;
	/** From far away the houses of a side of a block are one house. */
	bool bCoarse = false;
	/** Blocks that keep their single houses also from far away, names from FCityPlanner::BlockOf. */
	std::unordered_set<std::string> Keep;
};

/** The ground of a block and the half of the streets around it, so that no tree grows on a street. */
struct FBlockGround
{
	double X = 0.0;
	double Y = 0.0;
	double Cos = 1.0;
	double Sin = 0.0;
	double HalfU = 0.0;
	double HalfV = 0.0;
	double Street = 0.0;
};

/** Whether plants stay away: always from a street, and in yards from more than half of the places. */
inline bool IsBare(const std::vector<FBlockGround>& Blocks, double X, double Y)
{
	bool bStreet = false;
	for (const FBlockGround& Block : Blocks)
	{
		const double DX = X - Block.X, DY = Y - Block.Y;
		const double Out = std::max(std::fabs(DX * Block.Cos + DY * Block.Sin) - Block.HalfU, std::fabs(-DX * Block.Sin + DY * Block.Cos) - Block.HalfV);
		if (Out < 0.0)
		{
			return Hash01(static_cast<int64_t>(std::floor(X / 300.0)), static_cast<int64_t>(std::floor(Y / 300.0)), 88) < 0.6;
		}
		// A little more than half, so that nothing is left in the middle of the street
		bStreet = bStreet || Out < Block.Street * 0.55;
	}
	return bStreet;
}

class FCityPlanner
{
public:
	static constexpr double DistrictSize = 72000.0;
	static constexpr double Module = 300.0;

	explicit FCityPlanner(const FCityPlanInput& InInput) : Input(InInput) {}

	static uint64_t DistrictKey(int I, int J) { return (static_cast<uint64_t>(static_cast<uint32_t>(I)) << 32) | static_cast<uint32_t>(J); }

	/** The middle of a district. */
	static FVec3 DistrictMiddle(const FCityArea& City, int I, int J)
	{
		return { (I + 0.22 + 0.56 * Hash01(I, J, City.Seed + 11)) * DistrictSize, (J + 0.22 + 0.56 * Hash01(I, J, City.Seed + 12)) * DistrictSize, 0.0 };
	}

	/** The districts that a tile has to know the ground of. */
	static std::vector<std::pair<int, int>> DistrictsOf(const FCityArea& City, int North, int East)
	{
		std::vector<std::pair<int, int>> Out;
		const int I = Cell((North + 0.5) * CityTileSize), J = Cell((East + 0.5) * CityTileSize);
		for (int A = I - 2; A <= I + 2; ++A)
		{
			for (int B = J - 2; B <= J + 2; ++B)
			{
				bool bNear = false;
				for (int Look = 0; Look < 25 && !bNear; ++Look)
				{
					// Blocks may reach over the border, and the points looked at are 100 m apart
					bNear = Inside(City, A, B, (North + (Look / 5) * 0.25) * CityTileSize, (East + (Look % 5) * 0.25) * CityTileSize) > -17000.0;
				}
				if (bNear)
				{
					Out.emplace_back(A, B);
				}
			}
		}
		return Out;
	}

	/** The block a house belongs to: its name without the last number. */
	static std::string BlockOf(const std::string& House) { return House.substr(0, House.rfind('_')); }

	EDistrict KindOf(int I, int J) const
	{
		const FVec3 Middle = DistrictMiddle(Input.City, I, J);
		const double Rank = Input.City.Rank(Middle.X, Middle.Y) + (Hash01(I, J, Input.City.Seed + 13) - 0.5) * 0.16;
		const double Pick = Hash01(I, J, Input.City.Seed + 14);
		const double Shore = GroundOf(I, J).Shore;
		if (Rank < 0.86 && Pick < 0.06)
		{
			// Two parks side by side would be a hole in the city
			bool bAlone = true;
			for (int Look = 0; Look < 9; ++Look)
			{
				bAlone = bAlone && (Look == 4 || Hash01(I + Look / 3 - 1, J + Look % 3 - 1, Input.City.Seed + 14) > Pick);
			}
			if (bAlone)
			{
				return EDistrict::Park;
			}
		}
		if (Shore > -20000.0 && Shore < 40000.0 && Pick > 0.68 && Input.City.Population > 250000.0)
		{
			return EDistrict::Sheds;
		}
		if (Rank > 0.86)
		{
			return EDistrict::Center;
		}
		if (Rank > 0.5 || (Rank > 0.3 && Pick < 0.4))
		{
			return Input.City.Style <= 2 ? EDistrict::Closed : EDistrict::Open;
		}
		return Rank > 0.22 && Pick < 0.75 ? EDistrict::Rows : EDistrict::Gardens;
	}

	/** Every house whose block has its middle in this tile, relative to the corner of the tile. */
	std::vector<FRealHouse> Build(int North, int East, std::vector<FBlockGround>* OutBlocks = nullptr)
	{
		CornerX = North * CityTileSize;
		CornerY = East * CityTileSize;
		Blocks = OutBlocks;
		for (const std::pair<int, int>& District : DistrictsOf(Input.City, North, East))
		{
			AddDistrict(District.first, District.second);
		}
		return std::move(Houses);
	}

private:
	const FCityPlanInput& Input;
	std::vector<FRealHouse> Houses;
	std::vector<FBlockGround>* Blocks = nullptr;
	double CornerX = 0.0;
	double CornerY = 0.0;

	/** A block while it is being filled. Its middle, the way along its long side and its random numbers. */
	struct FBlock
	{
		int I = 0;
		int J = 0;
		double X = 0.0;
		double Y = 0.0;
		double Cos = 1.0;
		double Sin = 0.0;
		double Rank = 0.0;
		uint32_t Seed = 1;
		std::string Name;
		int Next = 0;
		bool bWhole = true;
		int Counter = 0;
		double Random() { return Hash01(++Counter, 19, Seed); }
		int Between(int Low, int High) { return Low + std::min(static_cast<int>(Random() * (High - Low + 1)), High - Low); }
	};
	struct FHouse
	{
		/** Middle in the block: U along its long side, V across. */
		double U = 0.0;
		double V = 0.0;
		/** The front looks to +V, +U, -V or -U. */
		int Turn = 0;
		int Wide = 4;
		int Deep = 4;
		int Floors = 3;
		ERealKind Kind = ERealKind::Home;
		bool bFlat = false;
		/** Seen from the front. */
		bool bPartyLeft = false;
		bool bPartyRight = false;
		double FloorHeight = 0.0;
		double Ridge = 0.0;
	};

	static int Cell(double Place) { return static_cast<int>(std::floor(Place / DistrictSize)); }
	FDistrictGround GroundOf(int I, int J) const
	{
		const auto Found = Input.Grounds.find(DistrictKey(I, J));
		return Found != Input.Grounds.end() ? Found->second : FDistrictGround();
	}

	/** Distance to the border with the next district, below 0 outside of this one. */
	static double Inside(const FCityArea& City, int I, int J, double X, double Y)
	{
		const FVec3 Own = DistrictMiddle(City, I, J);
		double Least = 1e12;
		for (int A = I - 2; A <= I + 2; ++A)
		{
			for (int B = J - 2; B <= J + 2; ++B)
			{
				if (A != I || B != J)
				{
					const FVec3 Other = DistrictMiddle(City, A, B);
					const double DX = Other.X - Own.X, DY = Other.Y - Own.Y, L = std::hypot(DX, DY);
					Least = std::min(Least, L * 0.5 - ((X - Own.X) * DX + (Y - Own.Y) * DY) / L);
				}
			}
		}
		return Least;
	}

	void AddDistrict(int I, int J)
	{
		const EDistrict Kind = KindOf(I, J);
		if (Kind == EDistrict::Park)
		{
			return;
		}
		const uint32_t Seed = static_cast<uint32_t>(HashBits(DistrictKey(I, J) ^ (static_cast<uint64_t>(Input.City.Seed) << 20)));
		const auto Random = [Seed](int Number) { return Hash01(Number, 7, Seed); };
		const FVec3 Middle = DistrictMiddle(Input.City, I, J);
		const double Yaw = GroundOf(I, J).Yaw, C = std::cos(Yaw), S = std::sin(Yaw);
		// In modules, always even so that both halves of a block are alike
		int Wide = 0, Deep = 0;
		double Street = 1500.0;
		switch (Kind)
		{
		case EDistrict::Closed: Wide = 28 + 2 * static_cast<int>(Random(1) * 8.0); Deep = 18 + 2 * static_cast<int>(Random(2) * 4.0); Street = 1500.0 + 500.0 * Random(3); break;
		case EDistrict::Center: Wide = 26 + 2 * static_cast<int>(Random(1) * 6.0); Deep = 18 + 2 * static_cast<int>(Random(2) * 4.0); Street = 1900.0 + 900.0 * Random(3); break;
		case EDistrict::Open: Wide = 28 + 2 * static_cast<int>(Random(1) * 8.0); Deep = 16 + 2 * static_cast<int>(Random(2) * 4.0); Street = 1100.0 + 900.0 * Random(3); break;
		case EDistrict::Rows: Wide = 34; Deep = 24; Street = 1600.0; break;
		case EDistrict::Gardens: Wide = 32 + 2 * static_cast<int>(Random(1) * 8.0); Deep = 18; Street = 1000.0; break;
		default: Wide = 32; Deep = 20; Street = 2200.0; break;
		}
		const double StepU = Wide * Module + Street, StepV = Deep * Module + Street;
		// The middle of the tile in the streets of this district, and how far its corners reach
		const double TX = CornerX + CityTileSize * 0.5 - Middle.X, TY = CornerY + CityTileSize * 0.5 - Middle.Y;
		const double U = TX * C + TY * S, V = -TX * S + TY * C, Reach = CityTileSize * 0.7072;
		for (int A = static_cast<int>(std::floor((U - Reach) / StepU)); A <= static_cast<int>(std::ceil((U + Reach) / StepU)); ++A)
		{
			for (int B = static_cast<int>(std::floor((V - Reach) / StepV)); B <= static_cast<int>(std::ceil((V + Reach) / StepV)); ++B)
			{
				FBlock Block;
				Block.I = I;
				Block.J = J;
				Block.X = Middle.X + A * StepU * C - B * StepV * S;
				Block.Y = Middle.Y + A * StepU * S + B * StepV * C;
				if (Block.X < CornerX || Block.Y < CornerY || Block.X >= CornerX + CityTileSize || Block.Y >= CornerY + CityTileSize || Inside(Input.City, I, J, Block.X, Block.Y) < -StepU * 0.6)
				{
					continue;
				}
				Block.Rank = Input.City.Rank(Block.X, Block.Y);
				Block.Seed = static_cast<uint32_t>(HashBits(Seed ^ (static_cast<uint64_t>(static_cast<uint32_t>(A + 5000)) << 32) ^ static_cast<uint32_t>(B + 5000)));
				// Less and less at the edge, and what is nearer to another city belongs there
				if (Block.Random() > Block.Rank * 7.0 || std::any_of(Input.Others.begin(), Input.Others.end(), [&Block](const FCityArea& Other) { return Other.Rank(Block.X, Block.Y) > Block.Rank; }))
				{
					continue;
				}
				Block.Cos = C;
				Block.Sin = S;
				Block.Name = Input.City.Name + "_" + std::to_string(I + 500) + "_" + std::to_string(J + 500) + "_" + std::to_string(A + 500) + "_" + std::to_string(B + 500);
				if (Blocks)
				{
					Blocks->push_back({ Block.X, Block.Y, C, S, Wide * Module * 0.5, Deep * Module * 0.5, Street });
				}
				Block.bWhole = Input.bCoarse && !Input.Keep.count(Block.Name);
				const bool bSquare = A == 0 && B == 0 && Random(4) < 0.6 && Kind != EDistrict::Sheds;
				if (bSquare)
				{
					AddSquare(Block);
					continue;
				}
				switch (Kind)
				{
				case EDistrict::Closed: AddPerimeter(Block, Wide, Deep, true, false); break;
				case EDistrict::Open: AddPerimeter(Block, Wide, Deep, false, false); break;
				case EDistrict::Center: AddCenter(Block, Wide, Deep); break;
				case EDistrict::Rows: AddRows(Block, Wide, Deep, Random(5) < 0.5); break;
				case EDistrict::Gardens: AddGardens(Block, Wide, Deep); break;
				default: AddSheds(Block, Wide, Deep, Random(5) < 0.6); break;
				}
			}
		}
	}

	/** How many floors the houses of a block have. */
	int UsualFloors(FBlock& Block, bool bCenter) const
	{
		// North British Med Nordic Asia Orient Tropic America Modern
		static const double Most[] = { 5.4, 4.4, 5.6, 5.0, 7.0, 4.6, 4.0, 4.6, 7.0 };
		const double Size = Limit(std::log10(std::max(Input.City.Population, 1000.0)) - 4.6, 0.4, 1.6);
		const double High = Most[std::clamp(Input.City.Style, 0, 8)] * (0.55 + 0.45 * Size) * (0.5 + 0.6 * Limit(Block.Rank * 1.3)) + (bCenter ? 1.4 : 0.0);
		return std::max(2, static_cast<int>(High + Block.Random() * 1.2));
	}

	/** Houses along one side of a block. Count modules from -Count/2 to Count/2, Away: middle of the houses from the middle of the block. */
	void AddSide(FBlock& Block, int Turn, int Count, int Deep, double Away, int Floors, bool bClosed, bool bFreeEnds, bool bCenter)
	{
		const bool bFlatStyle = StyleIsFlat(Input.City.Style);
		const double Shops = bCenter ? 0.7 : 0.12 + 0.3 * Limit(Block.Rank);
		int Done = 0;
		while (Done < Count)
		{
			int Wide = Block.bWhole ? Count : Block.Between(5, 9);
			// No splinter at the end
			Wide = Count - Done - Wide < 4 ? Count - Done : Wide;
			if (!Block.bWhole && Wide > 12)
			{
				Wide /= 2;
			}
			const int Gap = bClosed || Block.bWhole ? 0 : 1;
			const int Number = Block.Next++;
			const double Pick = Block.Random(), Use = Block.Random(), Change = Block.Random(), Roof = Block.Random();
			FHouse House;
			House.Turn = Turn;
			House.Wide = Wide - Gap;
			House.Deep = Deep;
			const double Along = (Done + (Wide - Gap) * 0.5 - Count * 0.5) * Module;
			Spot(Turn, Along, Away, House.U, House.V);
			House.Kind = bCenter && Use < 0.45 ? ERealKind::Office : Use > 1.0 - Shops ? ERealKind::Shop : ERealKind::Home;
			House.Floors = std::max(1, Floors + (Block.bWhole ? 0 : Change < 0.18 ? -1 : Change > 0.86 ? 1 : 0));
			House.bFlat = bFlatStyle || House.Kind == ERealKind::Office || Roof < 0.14;
			House.bPartyLeft = bClosed && (Done > 0 || !bFreeEnds);
			House.bPartyRight = bClosed && (Done + Wide < Count || !bFreeEnds);
			Done += Wide;
			// A gap leads into the yard now and then
			if (Block.bWhole || Pick > 0.05)
			{
				Put(Block, House, Number);
			}
		}
	}

	void AddPerimeter(FBlock& Block, int Wide, int Deep, bool bClosed, bool bCenter)
	{
		const int Floors = UsualFloors(Block, bCenter);
		constexpr int HouseDeep = 4;
		const double AwayV = (Deep - HouseDeep) * 0.5 * Module, AwayU = (Wide - HouseDeep) * 0.5 * Module;
		AddSide(Block, 0, Wide, HouseDeep, AwayV, Floors, bClosed, true, bCenter);
		AddSide(Block, 2, Wide, HouseDeep, AwayV, Floors, bClosed, true, bCenter);
		// Open blocks leave the corners free, so there is air between the sides
		const int Between = Deep - 2 * HouseDeep - (bClosed ? 0 : 2);
		AddSide(Block, 1, Between, HouseDeep, AwayU, Floors, bClosed, false, bCenter);
		AddSide(Block, 3, Between, HouseDeep, AwayU, Floors, bClosed, false, bCenter);
		// A lower house in a large yard
		if (Deep >= 22 && Block.Random() < 0.45)
		{
			FHouse Back;
			Back.Wide = Wide - 2 * HouseDeep - 8;
			Back.Deep = 3;
			Back.Floors = std::max(1, Floors - 2);
			Back.bFlat = true;
			Put(Block, Back, Block.Next++);
		}
	}

	void AddCenter(FBlock& Block, int Wide, int Deep)
	{
		// North British Med Nordic Asia Orient Tropic America Modern
		static const double Towers[] = { 0.05, 0.1, 0.03, 0.05, 0.4, 0.2, 0.25, 0.45, 0.5 };
		if (Input.City.Population > 700000.0 && Block.Random() < Towers[std::clamp(Input.City.Style, 0, 8)])
		{
			const double Size = Limit(std::log10(Input.City.Population) - 5.8, 0.0, 1.4);
			for (int Side = -1; Side <= 1; Side += 2)
			{
				FHouse Tower;
				Tower.U = Side * Wide * 0.25 * Module;
				Tower.Wide = Block.Between(8, 11);
				Tower.Deep = Block.Between(8, 10);
				Tower.Floors = 17 + static_cast<int>(Block.Random() * (8.0 + 22.0 * Size));
				Tower.Kind = ERealKind::Office;
				Tower.bFlat = true;
				Put(Block, Tower, Block.Next++);
			}
			return;
		}
		AddPerimeter(Block, Wide, Deep, Input.City.Style <= 2, true);
	}

	/** Long houses across the block. */
	void AddRows(FBlock& Block, int Wide, int Deep, bool bFlat)
	{
		const int Count = 3, Floors = std::max(2, UsualFloors(Block, false) - 1) + (bFlat ? 1 : 0);
		for (int Index = 0; Index < Count; ++Index)
		{
			FHouse House;
			House.Turn = 1;
			House.U = (Index - 1) * Wide / 3.0 * Module;
			House.V = (Block.Random() - 0.5) * 600.0;
			House.Wide = Deep - Block.Between(3, 8);
			House.Deep = 4;
			House.Floors = Floors;
			House.bFlat = bFlat || StyleIsFlat(Input.City.Style);
			Put(Block, House, Block.Next++);
		}
	}

	/** Two rows of small houses back to back. */
	void AddGardens(FBlock& Block, int Wide, int Deep)
	{
		const int Count = Wide / 7;
		for (int Side = 0; Side < 2; ++Side)
		{
			for (int Index = 0; Index < Count; ++Index)
			{
				const double Pick = Block.Random(), Shift = Block.Random(), Further = Block.Random(), Size = Block.Random(), High = Block.Random();
				const int Number = Block.Next++;
				if (Pick < 0.14)
				{
					continue;
				}
				FHouse House;
				House.Turn = Side * 2;
				Spot(House.Turn, (Index - (Count - 1) * 0.5) * Wide * Module / Count + (Shift - 0.5) * 300.0, (Deep * 0.5 - 3.4) * Module - Further * 350.0, House.U, House.V);
				House.Wide = Size < 0.35 ? 3 : Size < 0.85 ? 4 : 5;
				House.Deep = 3;
				House.Floors = High < 0.45 ? 1 : 2;
				House.bFlat = StyleIsFlat(Input.City.Style) || High > 0.9;
				Put(Block, House, Number);
			}
		}
	}

	/** Old storehouses stand in long rows, new halls alone. */
	void AddSheds(FBlock& Block, int Wide, int Deep, bool bOld)
	{
		const int Floors = Block.Between(4, 6);
		for (int Side = -1; Side <= 1; Side += 2)
		{
			if (!bOld && Block.Random() < 0.25)
			{
				Block.Next++;
				continue;
			}
			FHouse House;
			House.Turn = Side > 0 ? 0 : 2;
			House.V = Side * (bOld ? Deep * 0.5 - 3.5 : Deep * 0.5 - 4.5) * Module;
			House.Wide = bOld ? Wide - 2 : Wide - Block.Between(4, 14);
			House.Deep = bOld ? 7 : 8;
			House.Floors = bOld ? Floors : Block.Between(2, 3);
			House.Kind = ERealKind::Warehouse;
			House.bFlat = !bOld;
			House.Ridge = 480.0;
			Put(Block, House, Block.Next++);
		}
	}

	/** A church with a tower, or only an open place where people build something else. */
	void AddSquare(FBlock& Block)
	{
		if (Input.City.Style > 3 && Input.City.Style != 7)
		{
			return;
		}
		FHouse Nave;
		// The ridge runs from the tower to the choir
		Nave.U = -300.0;
		Nave.Wide = 11;
		Nave.Deep = 5;
		Nave.Floors = 1;
		Nave.FloorHeight = 1050.0 + 500.0 * Block.Random();
		Nave.Ridge = 700.0;
		Nave.Kind = ERealKind::Church;
		Put(Block, Nave, Block.Next++);
		FHouse Tower;
		Tower.U = Nave.U + (Nave.Wide * 0.5 + 1.25) * Module;
		Tower.Wide = Tower.Deep = 3;
		Tower.Floors = 1;
		Tower.FloorHeight = 2600.0 + 2200.0 * Block.Random();
		Tower.Ridge = -(900.0 + 2800.0 * Block.Random());
		Tower.Kind = ERealKind::Church;
		Put(Block, Tower, Block.Next++);
	}

	/** A place Along a side, from left to right as seen from outside, and Away from the middle. */
	static void Spot(int Turn, double Along, double Away, double& OutU, double& OutV)
	{
		switch (Turn & 3)
		{
		case 0: OutU = Along; OutV = Away; break;
		case 1: OutU = Away; OutV = -Along; break;
		case 2: OutU = -Along; OutV = -Away; break;
		default: OutU = -Away; OutV = Along; break;
		}
	}

	/** Walls and roof of a house. Nothing if it reaches over the border of its district. */
	void Put(FBlock& Block, const FHouse& In, int Number)
	{
		if (In.Wide < 2 || In.Deep < 2)
		{
			return;
		}
		// The way the front looks, and along the front from left to right as seen from outside
		static const double FrontU[] = { 0.0, 1.0, 0.0, -1.0 };
		static const double FrontV[] = { 1.0, 0.0, -1.0, 0.0 };
		const double FU = FrontU[In.Turn & 3], FV = FrontV[In.Turn & 3];
		const double FX = FU * Block.Cos - FV * Block.Sin, FY = FU * Block.Sin + FV * Block.Cos;
		const double AX = FY, AY = -FX;
		const double MX = Block.X + In.U * Block.Cos - In.V * Block.Sin, MY = Block.Y + In.U * Block.Sin + In.V * Block.Cos;
		const double HalfW = In.Wide * Module * 0.5, HalfD = In.Deep * Module * 0.5;
		const auto Corner = [&](double Ahead, double Along) { return FVec3{ MX + FX * Ahead + AX * Along, MY + FY * Ahead + AY * Along, 0.0 }; };
		const FVec3 Ground[] = { Corner(HalfD, -HalfW), Corner(HalfD, HalfW), Corner(-HalfD, HalfW), Corner(-HalfD, -HalfW) };
		for (const FVec3& Point : Ground)
		{
			if (Inside(Input.City, Block.I, Block.J, Point.X, Point.Y) < 900.0)
			{
				return;
			}
		}
		const double Floor = In.FloorHeight > 0.0 ? In.FloorHeight : StyleHeight(In.bFlat && In.Kind == ERealKind::Office ? static_cast<int>(EStyle::Modern) : Input.City.Style);
		const double Eaves = In.Floors * Floor;
		FRealHouse House;
		House.Id = Block.Name + "_" + std::to_string(Number);
		House.Kind = In.Kind;
		House.Storeys = In.Floors;
		for (const FVec3& Point : Ground)
		{
			House.Points.push_back({ Point.X - CornerX, Point.Y - CornerY, Eaves });
		}
		const ERealWall Left = In.bPartyLeft ? ERealWall::Party : ERealWall::Outer, Right = In.bPartyRight ? ERealWall::Party : ERealWall::Outer;
		const auto Triangle = [&House](uint16_t A, uint16_t B, uint16_t C)
		{
			const FVec3 &P = House.Points[A], &Q = House.Points[B], &R = House.Points[C];
			const bool bUp = (Q.X - P.X) * (R.Y - P.Y) - (Q.Y - P.Y) * (R.X - P.X) > 0.0;
			House.Roof.insert(House.Roof.end(), { A, bUp ? B : C, bUp ? C : B });
		};
		if (In.Ridge < 0.0)
		{
			// Pointed
			House.RoofType = 50;
			House.Points.push_back({ MX - CornerX, MY - CornerY, Eaves - In.Ridge });
			for (uint16_t Index = 0; Index < 4; ++Index)
			{
				Triangle(Index, static_cast<uint16_t>((Index + 1) % 4), 4);
			}
		}
		else if (!In.bFlat)
		{
			const double Ridge = In.Ridge > 0.0 ? In.Ridge : HalfD * 0.85;
			const FVec3 A = Corner(0.0, HalfW), B = Corner(0.0, -HalfW);
			House.RoofType = 31;
			House.Points.push_back({ A.X - CornerX, A.Y - CornerY, Eaves + Ridge });
			House.Points.push_back({ B.X - CornerX, B.Y - CornerY, Eaves + Ridge });
			Triangle(0, 1, 4);
			Triangle(0, 4, 5);
			Triangle(2, 3, 5);
			Triangle(2, 5, 4);
		}
		else
		{
			House.RoofType = 10;
			Triangle(0, 1, 2);
			Triangle(0, 2, 3);
		}
		const bool bGable = House.RoofType == 31;
		House.Walls.push_back({ ERealWall::Outer, { 0, 1 } });
		House.Walls.push_back({ Right, bGable ? std::vector<uint16_t>{ 1, 4, 2 } : std::vector<uint16_t>{ 1, 2 } });
		House.Walls.push_back({ ERealWall::Outer, { 2, 3 } });
		House.Walls.push_back({ Left, bGable ? std::vector<uint16_t>{ 3, 5, 0 } : std::vector<uint16_t>{ 3, 0 } });
		House.Low = { 1e12, 1e12, 0.0 };
		House.High = { -1e12, -1e12, 0.0 };
		for (const FVec3& Point : House.Points)
		{
			House.Low = { std::min(House.Low.X, Point.X), std::min(House.Low.Y, Point.Y), 0.0 };
			House.High = { std::max(House.High.X, Point.X), std::max(House.High.Y, Point.Y), std::max(House.High.Z, Point.Z) };
		}
		Houses.push_back(std::move(House));
	}
};
}
