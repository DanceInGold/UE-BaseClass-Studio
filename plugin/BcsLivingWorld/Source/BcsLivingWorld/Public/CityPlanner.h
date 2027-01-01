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
	/** Old storehouses by the water. */
	Sheds,
	/** Factories, halls and tanks, by the water and at the edge of the city. */
	Works,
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
	/** Share of the places in its yard where nothing grows. */
	double Bare = 0.6;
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
			return Hash01(static_cast<int64_t>(std::floor(X / 300.0)), static_cast<int64_t>(std::floor(Y / 300.0)), 88) < Block.Bare;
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
			return Hash01(I, J, Input.City.Seed + 16) < 0.35 ? EDistrict::Sheds : EDistrict::Works;
		}
		if (Rank > 0.12 && Rank < 0.6 && Input.City.Population > 150000.0 && Hash01(I, J, Input.City.Seed + 17) < 0.11)
		{
			return EDistrict::Works;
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
		bool bMansard = false;
		double FloorHeight = 0.0;
		double Ridge = 0.0;
	};

	enum class ERoof
	{
		Flat,
		/** Ridge along the front, or across from the front to the back. */
		Gable,
		Cross,
		Hip,
		/** Steep below, flat above. */
		Mansard,
		/** Many small roofs with one upright side of glass, for factories. */
		Saw
	};
	/** A part of a house. Lengths in modules: along the front from left to right, and ahead. Parts must not overlap. */
	struct FBody
	{
		double Left = 0.0;
		double Right = 0.0;
		double Back = 0.0;
		double Front = 0.0;
		/** In cm. */
		double Eaves = 300.0;
		ERoof Roof = ERoof::Flat;
		double Rise = 0.0;
		/** Another part or house stands there: 1 front, 2 right, 4 back, 8 left. */
		unsigned Shared = 0;
		/** Only Cross: this far in modules the ridge runs into the roof behind and before it. */
		double IntoBack = 0.0;
		double IntoFront = 0.0;
		int Teeth = 0;
	};
	/** What a house consists of. 0, 0 is its place in the block. */
	struct FDesign
	{
		ERealKind Kind = ERealKind::Home;
		EPartSet Set = EPartSet::Style;
		int WallKind = -1;
		int RoofKind = -1;
		std::vector<FBody> Bodies;
		/** Round: only a wall around the middle. Radius in cm, Rise in Bodies is the height of its roof. */
		double Radius = 0.0;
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
		case EDistrict::Works: Wide = 44; Deep = 28; Street = 2000.0; break;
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
					Blocks->push_back({ Block.X, Block.Y, C, S, Wide * Module * 0.5, Deep * Module * 0.5, Street, Kind == EDistrict::Works || Kind == EDistrict::Sheds ? 0.94 : 0.6 });
				}
				Block.bWhole = Input.bCoarse && !Input.Keep.count(Block.Name);
				const bool bSquare = A == 0 && B == 0 && Random(4) < 0.6 && Kind != EDistrict::Sheds && Kind != EDistrict::Works;
				if (bSquare)
				{
					AddSquare(Block);
					continue;
				}
				if (A == 0 && B == 1 && Random(6) < 0.6 && Kind != EDistrict::Center && Kind != EDistrict::Sheds && Kind != EDistrict::Works)
				{
					AddPublic(Block, Wide, Deep);
					continue;
				}
				switch (Kind)
				{
				case EDistrict::Closed:
				case EDistrict::Open:
				{
					// Now and then something else than houses all around
					const double Pick = Block.Random();
					if (Pick < (Kind == EDistrict::Closed ? 0.1 : 0.3))
					{
						AddTownVillas(Block, Wide, Deep);
					}
					else if (Pick < (Kind == EDistrict::Closed ? 0.18 : 0.45))
					{
						AddCourt(Block, Wide, Deep, UsualFloors(Block, false));
					}
					else
					{
						AddPerimeter(Block, Wide, Deep, Kind == EDistrict::Closed, false);
					}
					break;
				}
				case EDistrict::Center: AddCenter(Block, Wide, Deep); break;
				case EDistrict::Rows: AddFlats(Block, Wide, Deep, Random(5) < 0.5); break;
				case EDistrict::Gardens: AddGardens(Block, Wide, Deep, Random(5)); break;
				case EDistrict::Works: AddWorks(Block, Wide, Deep); break;
				default: AddSheds(Block, Wide, Deep); break;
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
			House.bMansard = !House.bFlat && !Block.bWhole && Roof > (Input.City.Style == 0 ? 0.72 : Input.City.Style == 7 ? 0.8 : 1.0);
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
		double Shift = 0.0;
		for (int Index = 0; Index < Count; ++Index)
		{
			FHouse House;
			House.Turn = 1;
			House.U = (Index - 1) * Wide / 3.0 * Module;
			// Each one a step further than the one before, never back and forth
			const double Step = Block.Random() - 0.5;
			Shift = Index ? Shift : Step * 300.0;
			House.V = (Index - 1) * Shift;
			House.Wide = Deep - Block.Between(3, 8);
			House.Deep = 4;
			House.Floors = Floors;
			House.bFlat = bFlat || StyleIsFlat(Input.City.Style);
			Put(Block, House, Block.Next++);
		}
	}

	double StyleFloor() const { return StyleHeight(Input.City.Style); }
	bool FlatStyle() const { return StyleIsFlat(Input.City.Style); }

	/** Blocks of flats: long ones, points, courts, terraces or a high slab. */
	void AddFlats(FBlock& Block, int Wide, int Deep, bool bFlat)
	{
		const double Pick = Block.Random();
		const int Floors = std::max(3, UsualFloors(Block, false));
		if (Pick < 0.24)
		{
			AddRows(Block, Wide, Deep, bFlat);
			return;
		}
		if (Pick < 0.46)
		{
			// Points, each one of its own height
			for (int Index = 0; Index < 6; ++Index)
			{
				const int Number = Block.Next++, Size = Block.Between(5, 6), More = Block.Between(1, 4);
				if (Block.Random() < 0.12)
				{
					continue;
				}
				FDesign House;
				House.Set = EPartSet::Flats;
				AddBox(House, Size, 5, (Floors + More) * PartSet(House.Set).Height);
				Place(Block, House, (Index % 3 - 1) * Wide / 3.0, (Index / 3 - 0.5) * Deep * 0.52, Index / 3 ? 0 : 2, Number);
			}
			return;
		}
		if (Pick < 0.66)
		{
			AddCourt(Block, Wide, Deep, Floors);
			return;
		}
		if (Pick < 0.84 || Input.City.Population < 400000.0)
		{
			// Terraces: every part one floor lower than the one before
			for (int Side = 0; Side < 2; ++Side)
			{
				FDesign House;
				House.Set = EPartSet::Flats;
				const int Parts = 4, Size = (Wide - 4) / Parts;
				for (int Index = 0; Index < Parts; ++Index)
				{
					FBody Body;
					Body.Left = -Parts * Size * 0.5 + Index * Size;
					Body.Right = Body.Left + Size;
					// Like stairs, every part half a module further ahead
					Body.Front = 2.0 + Index * 0.5;
					Body.Back = Body.Front - 5.0;
					Body.Eaves = std::max(2, Floors + 2 - Index) * PartSet(House.Set).Height;
					Body.Shared = Index ? 8u : 0u;
					House.Bodies.push_back(Body);
				}
				Place(Block, House, 0.0, (Side ? 1 : -1) * Deep * 0.27, Side ? 0 : 2, Block.Next++);
			}
			return;
		}
		// A high slab with shops at its foot
		FDesign Slab;
		Slab.Set = EPartSet::Flats;
		AddBox(Slab, Block.Between(14, 20), 5, Block.Between(10, 15) * PartSet(Slab.Set).Height);
		Place(Block, Slab, 0.0, -Deep * 0.2, 0, Block.Next++);
		FDesign Shops;
		Shops.Kind = ERealKind::Shop;
		Shops.Set = EPartSet::Flats;
		AddBox(Shops, Wide - 12, 5, PartSet(Shops.Set).Height);
		Place(Block, Shops, 0.0, Deep * 0.28, 0, Block.Next++);
	}

	/** A long house with two wings around a green yard. */
	void AddCourt(FBlock& Block, int Wide, int Deep, int Floors)
	{
		const EPartSet Set = FlatStyle() || Block.Random() < 0.6 ? EPartSet::Flats : EPartSet::Style;
		const bool bPitched = Set == EPartSet::Style;
		const double Floor = bPitched ? StyleFloor() : PartSet(Set).Height, Half = Wide * 0.5 - 2.0;
		FDesign House;
		House.Set = Set;
		FBody Main;
		Main.Left = -Half;
		Main.Right = Half;
		Main.Back = -Deep * 0.5 + 1.0;
		Main.Front = Main.Back + 4.0;
		Main.Eaves = Floors * Floor;
		Main.Roof = bPitched ? ERoof::Hip : ERoof::Flat;
		Main.Rise = 500.0;
		House.Bodies.push_back(Main);
		for (int Side = 0; Side < 2; ++Side)
		{
			FBody Wing;
			Wing.Left = Side ? Half - 4.0 : -Half;
			Wing.Right = Wing.Left + 4.0;
			Wing.Back = Main.Front;
			Wing.Front = Deep * 0.5 - 1.0 - (Side ? Block.Between(0, 5) : 0);
			// Lower, so that its roof ends at the wall of the long house
			Wing.Eaves = std::max(1, Floors - (bPitched ? 2 : 1)) * Floor;
			Wing.Roof = bPitched ? ERoof::Cross : ERoof::Flat;
			Wing.Rise = 440.0;
			Wing.Shared = 4u;
			House.Bodies.push_back(Wing);
		}
		Place(Block, House, 0.0, 0.0, 0, Block.Next++);
	}

	/** Free-standing houses with a few flats each. */
	void AddTownVillas(FBlock& Block, int Wide, int Deep)
	{
		const int Count = Wide / 9;
		const int Floors = std::clamp(UsualFloors(Block, false) - 1, 2, 5);
		for (int Side = 0; Side < 2; ++Side)
		{
			for (int Index = 0; Index < Count; ++Index)
			{
				const int Number = Block.Next++, Size = Block.Between(4, 6);
				const double Pick = Block.Random(), High = Block.Random();
				FDesign House;
				const int Own = std::max(2, Floors + (High < 0.25 ? -1 : 0));
				const double Floor = StyleFloor();
				if (Pick < 0.4)
				{
					AddBox(House, Size, 4, Own * Floor, FlatStyle() ? ERoof::Flat : ERoof::Hip, 330.0);
				}
				else if (Pick < 0.7)
				{
					// The top floor stands back
					House.Set = EPartSet::Flats;
					AddBox(House, Size, 5, Own * PartSet(House.Set).Height);
				}
				else
				{
					AddBox(House, Size, 4, Own * Floor, FlatStyle() ? ERoof::Flat : ERoof::Mansard, 380.0);
				}
				Place(Block, House, (Index - (Count - 1) * 0.5) * Wide / Count, (Side ? 1 : -1) * (Deep * 0.5 - 3.5), Side ? 0 : 2, Number);
			}
		}
	}

	/** Two rows of single houses back to back, no two alike. */
	void AddGardens(FBlock& Block, int Wide, int Deep, double District)
	{
		// Whole quarters of villas, the others mixed
		const bool bVillas = District < 0.22 ? Block.Random() < 0.8 : Block.Random() < 0.1;
		const int Count = bVillas ? Wide / 11 : Wide / 8;
		const double Plot = static_cast<double>(Wide) / Count;
		const double Floor = StyleFloor();
		for (int Side = 0; Side < 2; ++Side)
		{
			for (int Index = 0; Index < Count; ++Index)
			{
				const double Pick = Block.Random(), Shift = Block.Random(), Further = Block.Random(), Kind = Block.Random(), High = Block.Random(), Car = Block.Random(), Turned = Block.Random();
				const int Number = Block.Next++, Garage = Block.Next++;
				if (Pick < 0.08)
				{
					continue;
				}
				const int Floors = High < 0.45 ? 1 : 2;
				FDesign House;
				double Width = 4.0;
				if (bVillas)
				{
					AddVilla(House, 2 + (High > 0.8 ? 1 : 0), Kind);
					Width = 6.0;
				}
				else if (Kind < 0.28)
				{
					Width = High < 0.3 ? 3.0 : 4.0;
					AddBox(House, Width, 3, Floors * Floor, FlatStyle() ? ERoof::Flat : ERoof::Gable, 380.0);
				}
				else if (Kind < 0.44)
				{
					// Its gable looks to the street
					Width = 3.0;
					AddBox(House, Width, 4, Floors * Floor, FlatStyle() ? ERoof::Flat : ERoof::Cross, 400.0);
				}
				else if (Kind < 0.6)
				{
					AddBox(House, Width, 3, Floors * Floor, FlatStyle() ? ERoof::Flat : ERoof::Hip, 280.0);
				}
				else if (Kind < 0.76)
				{
					AddCorner(House, Floors, Turned < 0.5);
					Width = 5.0;
				}
				else if (Kind < 0.86)
				{
					// Bungalow
					Width = 5.0;
					AddBox(House, Width, 3, Floor, FlatStyle() || Turned < 0.6 ? ERoof::Flat : ERoof::Hip, 170.0);
					House.Set = Turned < 0.6 ? EPartSet::Flats : EPartSet::Style;
					House.Bodies[0].Eaves = Turned < 0.6 ? PartSet(EPartSet::Flats).Height : Floor;
				}
				else if (Kind < 0.94)
				{
					// Two cubes, one floor and two
					House.Set = EPartSet::Flats;
					FBody Tall, Low;
					Tall.Left = -2.5;
					Tall.Right = 0.5;
					Low.Left = 0.5;
					Low.Right = 2.5;
					Tall.Back = -4.0;
					Low.Back = -3.0;
					Low.Front = 0.0;
					Tall.Eaves = 2.0 * PartSet(House.Set).Height;
					Low.Eaves = PartSet(House.Set).Height;
					Low.Shared = 8u;
					Tall.Front = 0.0;
					House.Bodies = { Tall, Low };
					Width = 5.0;
				}
				else
				{
					// A double house
					Width = 6.0;
					AddBox(House, Width, 3, 2.0 * Floor, FlatStyle() ? ERoof::Flat : ERoof::Gable, 380.0);
				}
				const double Away = Deep * 0.5 - (bVillas ? 2.6 : 1.8) - Further * 1.2;
				const double Along = (Index - (Count - 1) * 0.5) * Plot + (Shift - 0.5) * std::max(Plot - Width - 3.0, 0.0);
				const double Sign = Side ? 1.0 : -1.0;
				Place(Block, House, Along * Sign, Away * Sign, Side ? 0 : 2, Number);
				if (!Block.bWhole && Plot - Width > 2.9 && Car < 0.5)
				{
					FDesign Shed;
					Shed.Kind = ERealKind::Small;
					Shed.WallKind = 0;
					AddBox(Shed, 1.1, 2, 250.0);
					Place(Block, Shed, (Along + Width * 0.5 + 0.9) * Sign, (Away - 0.6) * Sign, Side ? 0 : 2, Garage);
				}
			}
		}
	}

	/** An L with two gables. */
	void AddCorner(FDesign& House, int Floors, bool bLeft) const
	{
		const double Eaves = Floors * StyleFloor();
		FBody Main, Wing;
		Main.Left = -2.5;
		Main.Right = 2.5;
		Main.Back = -4.0;
		Main.Front = -1.0;
		Wing.Left = bLeft ? -2.5 : 0.5;
		Wing.Right = Wing.Left + 2.0;
		Wing.Back = -1.0;
		Wing.Front = 0.5;
		Main.Eaves = Wing.Eaves = Eaves;
		if (!FlatStyle())
		{
			Main.Roof = ERoof::Gable;
			Main.Rise = 390.0;
			Wing.Roof = ERoof::Cross;
			Wing.Rise = 270.0;
			// Its ridge meets the slope of the long roof
			Wing.IntoBack = 1.5 * Wing.Rise / Main.Rise;
		}
		Wing.Shared = 4u;
		House.Bodies = { Main, Wing };
	}

	/** A large house with a hipped roof, a middle that steps forward or a tower. */
	void AddVilla(FDesign& House, int Floors, double Kind) const
	{
		const double Floor = StyleFloor();
		FBody Main;
		Main.Left = -3.0;
		Main.Right = 3.0;
		Main.Back = -4.0;
		Main.Eaves = Floors * Floor;
		Main.Roof = FlatStyle() ? ERoof::Flat : Kind < 0.4 ? ERoof::Mansard : ERoof::Hip;
		Main.Rise = Main.Roof == ERoof::Mansard ? 360.0 : 340.0;
		House.Bodies.push_back(Main);
		FBody Extra;
		Extra.Shared = 4u;
		Extra.Front = 1.0;
		if (Kind < 0.65)
		{
			Extra.Left = -1.0;
			Extra.Right = 1.0;
			Extra.Eaves = Main.Eaves;
			Extra.Roof = FlatStyle() ? ERoof::Flat : ERoof::Cross;
			Extra.Rise = 230.0;
			Extra.IntoBack = Main.Roof == ERoof::Mansard ? 0.3 : 2.0 * Extra.Rise / Main.Rise;
			House.Bodies.push_back(Extra);
		}
		else if (Kind < 0.85)
		{
			Extra.Left = 1.0;
			Extra.Right = 3.0;
			Extra.Front = 2.0;
			Extra.Eaves = Main.Eaves + Floor;
			Extra.Roof = FlatStyle() ? ERoof::Flat : ERoof::Hip;
			Extra.Rise = 380.0;
			House.Bodies.push_back(Extra);
		}
	}

	/** A school, or a market with its own yard. */
	void AddPublic(FBlock& Block, int Wide, int Deep)
	{
		if (Block.Random() < 0.35)
		{
			FDesign Market;
			Market.Kind = ERealKind::Shop;
			Market.Set = EPartSet::Hall;
			AddBox(Market, std::min(Wide - 8, 18), 9, 500.0);
			if (!Place(Block, Market, -2.0, -Deep * 0.5 + 5.5, 0, Block.Next++))
			{
				// Nothing else of it stands alone
				return;
			}
			FDesign Roof;
			Roof.Kind = ERealKind::Roof;
			AddBox(Roof, std::min(Wide - 12, 12), 1.4, 380.0);
			Place(Block, Roof, -2.0, -Deep * 0.5 + 10.9, 0, Block.Next++);
			return;
		}
		const EPartSet Set = Block.Random() < 0.5 ? EPartSet::Works : EPartSet::Flats;
		const double Floor = Set == EPartSet::Works ? 400.0 : PartSet(Set).Height * 1.15;
		const int Floors = Block.Between(2, 3);
		FDesign School;
		School.Kind = ERealKind::Office;
		School.Set = Set;
		FBody Main;
		Main.Left = -Wide * 0.5 + 3.0;
		Main.Right = Wide * 0.5 - 3.0;
		Main.Back = -Deep * 0.5 + 1.0;
		Main.Front = Main.Back + 4.0;
		Main.Eaves = Floors * Floor;
		School.Bodies.push_back(Main);
		for (const double Left : { Main.Left, -2.0 })
		{
			FBody Wing;
			Wing.Left = Left;
			Wing.Right = Left + 4.0;
			Wing.Back = Main.Front;
			Wing.Front = Left < -2.5 ? 3.0 : Main.Front + 1.0;
			Wing.Eaves = Left < -2.5 ? Main.Eaves : Main.Eaves + Floor;
			Wing.Shared = 4u;
			School.Bodies.push_back(Wing);
		}
		if (!Place(Block, School, 0.0, 0.0, 0, Block.Next++))
		{
			// Nothing else of it stands alone
			return;
		}
		FDesign Gym;
		Gym.Kind = ERealKind::Office;
		Gym.Set = EPartSet::Hall;
		AddBox(Gym, 9, 5, 700.0);
		Place(Block, Gym, Wide * 0.5 - 6.5, Deep * 0.5 - 3.5, 1, Block.Next++);
	}

	/** Old storehouses stand in long rows, each one with a gable or a roof of its own. */
	void AddSheds(FBlock& Block, int Wide, int Deep)
	{
		const int Floors = Block.Between(4, 6);
		for (int Side = -1; Side <= 1; Side += 2)
		{
			const int Parts = Block.bWhole ? 1 : 4;
			const double Size = (Wide - 2.0) / Parts;
			for (int Index = 0; Index < Parts; ++Index)
			{
				const int Number = Block.Next++;
				const double Kind = Block.Random(), High = Block.Random();
				FDesign House;
				House.Kind = ERealKind::Warehouse;
				const bool bAcross = !Block.bWhole && Kind < 0.45;
				AddBox(House, Size, 7, (Floors + (Block.bWhole ? 0 : High < 0.25 ? -1 : High > 0.75 ? 1 : 0)) * StyleFloor(), FlatStyle() ? ERoof::Flat : bAcross ? ERoof::Cross : ERoof::Gable, bAcross ? 420.0 : 480.0);
				House.Bodies[0].Shared = (Index ? 8u : 0u) | (Index + 1 < Parts ? 2u : 0u);
				Place(Block, House, (-Wide * 0.5 + 1.0 + (Index + 0.5) * Size) * Side, Side * (Deep * 0.5 - 3.5), Side > 0 ? 0 : 2, Number);
			}
		}
	}

	/** One company in a block: a factory with a saw-tooth roof, large halls, an old brick factory around a yard, or tanks. */
	void AddWorks(FBlock& Block, int Wide, int Deep)
	{
		const double Pick = Block.Random();
		if (Pick < 0.3)
		{
			AddSawFactory(Block, Wide, Deep);
		}
		else if (Pick < 0.54)
		{
			AddDepot(Block, Wide, Deep);
		}
		else if (Pick < 0.72)
		{
			AddNaves(Block, Wide, Deep);
		}
		else if (Pick < 0.88)
		{
			AddOldFactory(Block, Wide, Deep);
		}
		else
		{
			AddTanks(Block, Wide, Deep);
		}
	}

	void AddChimney(FBlock& Block, double Along, double Ahead, double High, int Wall)
	{
		FDesign Chimney;
		Chimney.Kind = ERealKind::Tower;
		Chimney.WallKind = Wall;
		Chimney.RoofKind = 9;
		Chimney.Radius = 120.0 + High * 0.022;
		AddBox(Chimney, 1, 1, High);
		Place(Block, Chimney, Along, Ahead, 0, Block.Next++);
	}

	void AddSawFactory(FBlock& Block, int Wide, int Deep)
	{
		const bool bBrick = Block.Random() < 0.65;
		const int Teeth = Block.Between(7, (Wide - 10) / 3), Depth = Deep - 10;
		FDesign Hall;
		Hall.Kind = ERealKind::Warehouse;
		Hall.Set = bBrick ? EPartSet::Works : EPartSet::Hall;
		Hall.RoofKind = 9;
		AddBox(Hall, Teeth * 3, Depth, bBrick ? 500.0 : 700.0, ERoof::Saw, 330.0);
		Hall.Bodies[0].Teeth = Teeth;
		const double Left = -Wide * 0.5 + 1.0 + Teeth * 1.5;
		if (!Place(Block, Hall, Left, -Deep * 0.5 + 1.0 + Depth * 0.5, 2, Block.Next++))
		{
			// Nothing else of it stands alone
			return;
		}
		// Offices at the street, the chimney between both
		FDesign Office;
		Office.Kind = ERealKind::Office;
		Office.Set = EPartSet::Works;
		AddBox(Office, Block.Between(9, 14), 4, Block.Between(2, 3) * 400.0);
		Place(Block, Office, -Wide * 0.5 + 9.0, Deep * 0.5 - 3.0, 0, Block.Next++);
		const double High = 2600.0 + 1600.0 * Block.Random();
		AddChimney(Block, Wide * 0.5 - 4.0, Deep * 0.5 - 6.0, High, 1);
		FDesign Boiler;
		Boiler.Kind = ERealKind::Warehouse;
		Boiler.Set = EPartSet::Works;
		AddBox(Boiler, 6, 5, 1000.0);
		Place(Block, Boiler, Wide * 0.5 - 9.5, Deep * 0.5 - 6.0, 0, Block.Next++);
	}

	/** One very large hall with gates, offices at its corner and a roof above the ramp. */
	void AddDepot(FBlock& Block, int Wide, int Deep)
	{
		const int Long = Wide - Block.Between(6, 14), Depth = Deep - 11;
		const double High = 450.0 * Block.Between(2, 3);
		FDesign Hall;
		Hall.Kind = ERealKind::Warehouse;
		Hall.Set = EPartSet::Hall;
		AddBox(Hall, Long, Depth, High);
		const double Middle = -Deep * 0.5 + 1.0 + Depth * 0.5;
		if (!Place(Block, Hall, 0.0, Middle, 0, Block.Next++))
		{
			// Nothing else of it stands alone
			return;
		}
		FDesign Office;
		Office.Kind = ERealKind::Office;
		Office.Set = EPartSet::Flats;
		AddBox(Office, 7, 4, 2.0 * PartSet(Office.Set).Height);
		Office.Bodies[0].Shared = 4u;
		Place(Block, Office, -Long * 0.5 + 3.5, Middle + Depth * 0.5 + 2.0, 0, Block.Next++);
		FDesign Ramp;
		Ramp.Kind = ERealKind::Roof;
		AddBox(Ramp, Long - 12, 1.6, 480.0);
		Place(Block, Ramp, 4.5, Middle + Depth * 0.5 + 0.9, 0, Block.Next++);
	}

	/** Halls side by side with their gables to the street. */
	void AddNaves(FBlock& Block, int Wide, int Deep)
	{
		const int Count = Block.Between(3, 5), Size = std::min((Wide - 6) / Count, 9), Depth = Deep - Block.Between(6, 11);
		const double High = 450.0 * Block.Between(1, 2) + 250.0;
		FDesign Hall;
		Hall.Kind = ERealKind::Warehouse;
		Hall.Set = EPartSet::Hall;
		Hall.RoofKind = 9;
		for (int Index = 0; Index < Count; ++Index)
		{
			FBody Nave;
			Nave.Left = (Index - Count * 0.5) * Size;
			Nave.Right = Nave.Left + Size;
			Nave.Back = -Depth * 0.5;
			Nave.Front = Depth * 0.5;
			Nave.Eaves = High;
			Nave.Roof = ERoof::Cross;
			Nave.Rise = Size * 45.0;
			Nave.Shared = (Index ? 8u : 0u) | (Index + 1 < Count ? 2u : 0u);
			Hall.Bodies.push_back(Nave);
		}
		Place(Block, Hall, 0.0, -Deep * 0.5 + 1.0 + Depth * 0.5, 0, Block.Next++);
	}

	/** Four floors of brick around a yard, a stair tower and a low hall. */
	void AddOldFactory(FBlock& Block, int Wide, int Deep)
	{
		const int Floors = Block.Between(3, 4);
		const double Half = Wide * 0.5 - 6.0;
		FDesign House;
		House.Kind = ERealKind::Warehouse;
		House.Set = EPartSet::Works;
		FBody Main;
		Main.Left = -Half;
		Main.Right = Half;
		Main.Front = Deep * 0.5 - 1.5;
		Main.Back = Main.Front - 5.0;
		Main.Eaves = Floors * 500.0;
		House.Bodies.push_back(Main);
		for (int Side = 0; Side < 2; ++Side)
		{
			FBody Wing;
			Wing.Left = Side ? Half - 5.0 : -Half;
			Wing.Right = Wing.Left + 5.0;
			Wing.Front = Main.Back;
			Wing.Back = Side ? Main.Back - 6.0 : -Deep * 0.5 + 1.0;
			Wing.Eaves = (Floors - 1 - Side) * 500.0;
			Wing.Shared = 1u;
			House.Bodies.push_back(Wing);
		}
		FBody Stairs;
		Stairs.Left = -1.5;
		Stairs.Right = 1.5;
		Stairs.Front = Main.Back;
		Stairs.Back = Main.Back - 2.0;
		Stairs.Eaves = Main.Eaves + 500.0;
		Stairs.Roof = ERoof::Hip;
		Stairs.Rise = 300.0;
		Stairs.Shared = 1u;
		House.Bodies.push_back(Stairs);
		if (!Place(Block, House, 0.0, 0.0, 0, Block.Next++))
		{
			// Nothing else of it stands alone
			return;
		}
		FDesign Low;
		Low.Kind = ERealKind::Warehouse;
		Low.Set = EPartSet::Works;
		Low.RoofKind = 9;
		AddBox(Low, 15, 8, 500.0, ERoof::Saw, 330.0);
		Low.Bodies[0].Teeth = 5;
		Place(Block, Low, 4.0, -Deep * 0.5 + 5.5, 2, Block.Next++);
		AddChimney(Block, Half - 1.0, -Deep * 0.5 + 3.5, 3000.0 + 1200.0 * Block.Random(), 1);
	}

	void AddTanks(FBlock& Block, int Wide, int Deep)
	{
		for (int Index = 0; Index < 8; ++Index)
		{
			const int Number = Block.Next++;
			const double Kind = Block.Random(), Size = Block.Random(), High = Block.Random();
			FDesign Tank;
			Tank.Kind = ERealKind::Tower;
			Tank.WallKind = 22;
			Tank.RoofKind = 9;
			// Slim silos of concrete or wide tanks
			const bool bSilo = Index % 4 == 3;
			Tank.Radius = bSilo ? 380.0 + 100.0 * Size : 820.0 + 380.0 * Size;
			Tank.WallKind = bSilo ? 10 : 22;
			AddBox(Tank, 1, 1, bSilo ? 2200.0 + 900.0 * High : 900.0 + 500.0 * High, ERoof::Hip, bSilo ? 160.0 : 130.0);
			if (Kind > 0.1)
			{
				Place(Block, Tank, -Wide * 0.5 + 5.5 + Index % 4 * 8.7, (Index / 4 ? 1 : -1) * Deep * 0.24, 0, Number);
			}
		}
		FDesign Pumps;
		Pumps.Kind = ERealKind::Warehouse;
		Pumps.Set = EPartSet::Hall;
		AddBox(Pumps, 12, 5, 450.0);
		Place(Block, Pumps, Wide * 0.5 - 4.0, 0.0, 1, Block.Next++);
	}

	static void AddBox(FDesign& House, double Wide, double Deep, double Eaves, ERoof Roof = ERoof::Flat, double Rise = 0.0)
	{
		FBody Body;
		Body.Left = -Wide * 0.5;
		Body.Right = Wide * 0.5;
		Body.Back = -Deep * 0.5;
		Body.Front = Deep * 0.5;
		Body.Eaves = Eaves;
		Body.Roof = Roof;
		Body.Rise = Rise;
		House.Bodies.push_back(Body);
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

	/** A plain house. */
	void Put(FBlock& Block, const FHouse& In, int Number)
	{
		if (In.Wide < 2 || In.Deep < 2)
		{
			return;
		}
		const double Floor = In.FloorHeight > 0.0 ? In.FloorHeight : StyleHeight(In.bFlat && In.Kind == ERealKind::Office ? static_cast<int>(EStyle::Modern) : Input.City.Style);
		FDesign House;
		House.Kind = In.Kind;
		const ERoof Roof = In.Ridge < 0.0 ? ERoof::Hip : In.bFlat ? ERoof::Flat : In.bMansard ? ERoof::Mansard : ERoof::Gable;
		AddBox(House, In.Wide, In.Deep, In.Floors * Floor, Roof, In.Ridge < 0.0 ? -In.Ridge : In.Ridge > 0.0 ? In.Ridge : In.bMansard ? 420.0 : In.Deep * Module * 0.5 * 0.85);
		House.Bodies[0].Shared = (In.bPartyRight ? 2u : 0u) | (In.bPartyLeft ? 8u : 0u);
		Place(Block, House, In.U / Module, In.V / Module, In.Turn, Number);
	}

	/** Walls and roofs of a house at a place in its block, in modules. False: it would reach over the border of its district. */
	bool Place(FBlock& Block, const FDesign& In, double U, double V, int Turn, int Number)
	{
		// The way the front looks, and along the front from left to right as seen from outside
		static const double FrontU[] = { 0.0, 1.0, 0.0, -1.0 };
		static const double FrontV[] = { 1.0, 0.0, -1.0, 0.0 };
		const double FU = FrontU[Turn & 3], FV = FrontV[Turn & 3];
		const double FX = FU * Block.Cos - FV * Block.Sin, FY = FU * Block.Sin + FV * Block.Cos;
		const double AX = FY, AY = -FX;
		const double MX = Block.X + (U * Block.Cos - V * Block.Sin) * Module, MY = Block.Y + (U * Block.Sin + V * Block.Cos) * Module;
		FRealHouse House;
		House.Id = Block.Name + "_" + std::to_string(Number);
		House.Kind = In.Kind;
		House.Set = In.Set;
		House.WallKind = In.WallKind;
		House.RoofKind = In.RoofKind;
		House.RoofType = 10;
		bool bInside = true;
		const auto Point = [&](double Along, double Ahead, double Z)
		{
			const double X = MX + (FX * Ahead + AX * Along) * Module, Y = MY + (FY * Ahead + AY * Along) * Module;
			bInside = bInside && Inside(Input.City, Block.I, Block.J, X, Y) >= 900.0;
			House.Points.push_back({ X - CornerX, Y - CornerY, Z });
			return static_cast<uint16_t>(House.Points.size() - 1);
		};
		const auto Triangle = [&House](uint16_t A, uint16_t B, uint16_t C)
		{
			const FVec3 &P = House.Points[A], &Q = House.Points[B], &R = House.Points[C];
			const bool bUp = (Q.X - P.X) * (R.Y - P.Y) - (Q.Y - P.Y) * (R.X - P.X) > 0.0;
			House.Roof.insert(House.Roof.end(), { A, bUp ? B : C, bUp ? C : B });
		};
		const auto Quad = [&Triangle](uint16_t A, uint16_t B, uint16_t C, uint16_t D)
		{
			Triangle(A, B, C);
			Triangle(A, C, D);
		};
		for (const FBody& Body : In.Bodies)
		{
			const auto Kind = [&Body](unsigned Side) { return Body.Shared & Side ? ERealWall::Party : ERealWall::Outer; };
			const double E = Body.Eaves, Top = Body.Eaves + Body.Rise;
			House.RoofType = Body.Roof == ERoof::Flat ? House.RoofType : Body.Roof == ERoof::Gable && House.RoofType == 10 ? 31 : 32;
			House.Storeys = std::max(House.Storeys, static_cast<int>(std::lround(E / (In.Set != EPartSet::Style ? PartSet(In.Set).Height : StyleFloor()))));
			if (In.Radius > 0.0)
			{
				AddRound(House, Point, Triangle, In.Radius / Module, E, Body.Rise);
				continue;
			}
			const double L = Body.Left, R = Body.Right, B = Body.Back, F = Body.Front;
			const uint16_t P0 = Point(L, F, E), P1 = Point(R, F, E), P2 = Point(R, B, E), P3 = Point(L, B, E);
			const auto Wall = [&](unsigned Side, std::vector<uint16_t> Edge) { House.Walls.push_back({ Kind(Side), std::move(Edge) }); };
			switch (Body.Roof)
			{
			case ERoof::Flat:
				Wall(1u, { P0, P1 });
				Wall(2u, { P1, P2 });
				Wall(4u, { P2, P3 });
				Wall(8u, { P3, P0 });
				Quad(P0, P1, P2, P3);
				break;
			case ERoof::Gable:
			{
				const uint16_t A = Point(R, (F + B) * 0.5, Top), C = Point(L, (F + B) * 0.5, Top);
				Wall(1u, { P0, P1 });
				Wall(2u, { P1, A, P2 });
				Wall(4u, { P2, P3 });
				Wall(8u, { P3, C, P0 });
				Quad(P0, P1, A, C);
				Quad(P2, P3, C, A);
				break;
			}
			case ERoof::Cross:
			{
				// Where the roof runs into another one, no gable is seen
				const double M = (L + R) * 0.5;
				const uint16_t A = Point(M, F + Body.IntoFront, Top), C = Point(M, B - Body.IntoBack, Top);
				Wall(1u, Body.IntoFront > 0.0 ? std::vector<uint16_t>{ P0, P1 } : std::vector<uint16_t>{ P0, A, P1 });
				Wall(2u, { P1, P2 });
				Wall(4u, Body.IntoBack > 0.0 ? std::vector<uint16_t>{ P2, P3 } : std::vector<uint16_t>{ P2, C, P3 });
				Wall(8u, { P3, P0 });
				Quad(P1, P2, C, A);
				Quad(P3, P0, A, C);
				break;
			}
			case ERoof::Hip:
			case ERoof::Mansard:
			{
				Wall(1u, { P0, P1 });
				Wall(2u, { P1, P2 });
				Wall(4u, { P2, P3 });
				Wall(8u, { P3, P0 });
				if (Body.Roof == ERoof::Mansard)
				{
					// Shared sides stay upright, or there would be a gap to the neighbour
					const double In0 = 0.35, NL = Body.Shared & 8u ? L : L + In0, NR = Body.Shared & 2u ? R : R - In0, NF = F - In0, NB = B + In0, Knee = E + Body.Rise * 0.72;
					const uint16_t K0 = Point(NL, NF, Knee), K1 = Point(NR, NF, Knee), K2 = Point(NR, NB, Knee), K3 = Point(NL, NB, Knee);
					Quad(P0, P1, K1, K0);
					Quad(P2, P3, K3, K2);
					// Free ends lean back up to the ridge, an upright piece would have no upper side
					const double Lean = std::min(0.8, (NR - NL) * 0.35);
					const uint16_t A = Point(Body.Shared & 2u ? NR : NR - Lean, (F + B) * 0.5, Top), C = Point(Body.Shared & 8u ? NL : NL + Lean, (F + B) * 0.5, Top);
					Quad(K0, K1, A, C);
					Quad(K2, K3, C, A);
					if (Body.Shared & 2u)
					{
						House.Walls[House.Walls.size() - 3].Top = { P1, K1, A, K2, P2 };
					}
					else
					{
						Quad(P1, P2, K2, K1);
						Triangle(K1, K2, A);
					}
					if (Body.Shared & 8u)
					{
						House.Walls[House.Walls.size() - 1].Top = { P3, K3, C, K0, P0 };
					}
					else
					{
						Quad(P3, P0, K0, K3);
						Triangle(K3, K0, C);
					}
					break;
				}
				const double Half = std::min(R - L, F - B) * 0.5, MA = (L + R) * 0.5, MD = (F + B) * 0.5;
				if (std::fabs((R - L) - (F - B)) < 0.01)
				{
					const uint16_t A = Point(MA, MD, Top);
					Triangle(P0, P1, A);
					Triangle(P1, P2, A);
					Triangle(P2, P3, A);
					Triangle(P3, P0, A);
				}
				else if (R - L > F - B)
				{
					const uint16_t A = Point(R - Half, MD, Top), C = Point(L + Half, MD, Top);
					Quad(P0, P1, A, C);
					Quad(P2, P3, C, A);
					Triangle(P1, P2, A);
					Triangle(P3, P0, C);
				}
				else
				{
					const uint16_t A = Point(MA, F - Half, Top), C = Point(MA, B + Half, Top);
					Quad(P1, P2, C, A);
					Quad(P3, P0, A, C);
					Triangle(P0, P1, A);
					Triangle(P2, P3, C);
				}
				break;
			}
			case ERoof::Saw:
			{
				// From left to right: glass goes up, the roof comes down again
				const int Teeth = std::max(Body.Teeth, 1);
				std::vector<uint16_t> Front, Back;
				uint16_t LowF = P0, LowB = P3;
				for (int Index = 0; Index < Teeth; ++Index)
				{
					const double A = Mix(L, R, static_cast<double>(Index) / Teeth), C = Mix(L, R, (Index + 1.0) / Teeth);
					const uint16_t HighF = Point(A, F, Top), HighB = Point(A, B, Top);
					const uint16_t NextF = Index + 1 < Teeth ? Point(C, F, E) : P1, NextB = Index + 1 < Teeth ? Point(C, B, E) : P2;
					Quad(HighF, NextF, NextB, HighB);
					if (Index > 0)
					{
						House.Walls.push_back({ ERealWall::Glass, { HighB, HighF } });
					}
					Front.insert(Front.end(), { HighF, NextF });
					Back.insert(Back.end(), { HighB, NextB });
					LowF = NextF;
					LowB = NextB;
				}
				House.GlassFrom = E;
				std::reverse(Back.begin(), Back.end());
				Wall(1u, Front);
				Wall(2u, { LowF, LowB });
				Wall(4u, Back);
				Wall(8u, { Back.back(), Front.front() });
				break;
			}
			}
		}
		if (!bInside)
		{
			return false;
		}
		House.Low = { 1e12, 1e12, 0.0 };
		House.High = { -1e12, -1e12, 0.0 };
		for (const FVec3& Place : House.Points)
		{
			House.Low = { std::min(House.Low.X, Place.X), std::min(House.Low.Y, Place.Y), 0.0 };
			House.High = { std::max(House.High.X, Place.X), std::max(House.High.Y, Place.Y), std::max(House.High.Z, Place.Z) };
		}
		Houses.push_back(std::move(House));
		return true;
	}

	/** Chimneys, tanks and silos. */
	template <typename PointType, typename TriangleType>
	static void AddRound(FRealHouse& House, const PointType& Point, const TriangleType& Triangle, double Radius, double Eaves, double Rise)
	{
		const int Sides = Radius > 1.0 ? 16 : 10;
		const uint16_t Middle = Point(0.0, 0.0, Eaves + Rise);
		const uint16_t First = static_cast<uint16_t>(House.Points.size());
		for (int Index = 0; Index < Sides; ++Index)
		{
			// The same way around as the corners of a house
			const double Angle = Index * 2.0 * Pi / Sides;
			Point(-std::cos(Angle) * Radius, std::sin(Angle) * Radius, Eaves);
		}
		for (int Index = 0; Index < Sides; ++Index)
		{
			const uint16_t A = static_cast<uint16_t>(First + Index), B = static_cast<uint16_t>(First + (Index + 1) % Sides);
			House.Walls.push_back({ ERealWall::Outer, { A, B } });
			Triangle(A, B, Middle);
		}
	}
};
}
