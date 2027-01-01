// Puts towns, harbours and forests on the coast. Plain C++ without engine types, runs in a background thread and is tested without
// Unreal (scripts/test/living-world.test.mjs).
#pragma once

#include "DockLayout.h"
#include "HouseLayout.h"
#include "LivingMath.h"

#include <algorithm>
#include <array>
#include <functional>
#include <queue>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace BcsLiving
{
/** Styles in the order of the settlement list. */
enum class EStyle : int
{
	North,
	British,
	Med,
	Nordic,
	Asia,
	Orient,
	Tropic,
	America,
	Modern,
	Count
};

inline const char* StyleName(int Style)
{
	static const char* const Names[] = { "North", "British", "Med", "Nordic", "Asia", "Orient", "Tropic", "America", "Modern" };
	return Names[std::max(0, std::min(Style, static_cast<int>(EStyle::Count) - 1))];
}
/** Height of a floor in cm, the same numbers as in scripts/living-world/buildings.mjs. */
/** Region and wear in one number, the way hlsl/building.hlsl takes them apart: the region counts from 1, 0 is for things without one. */
inline float PackRegion(int Style, float Wear)
{
	return static_cast<float>(std::max(0, std::min(Style, 8)) + 1) + std::max(0.01f, std::min(Wear, 0.99f));
}
inline double StyleHeight(int Style)
{
	static const double Heights[] = { 310.0, 300.0, 320.0, 290.0, 300.0, 330.0, 290.0, 300.0, 320.0 };
	return Heights[std::max(0, std::min(Style, 8))];
}
inline bool StyleIsFlat(int Style)
{
	return Style == static_cast<int>(EStyle::Orient) || Style == static_cast<int>(EStyle::Modern);
}

/** The ground around a town, sampled on a grid. */
struct FGroundGrid
{
	double MinX = 0.0;
	double MinY = 0.0;
	double Step = 1000.0;
	int CountX = 0;
	int CountY = 0;
	/** Height above the sea in cm. Below -90000: nothing known there. */
	std::vector<float> Height;
	/** Distance to the shore in cm, below 0 at sea. */
	std::vector<float> Shore;

	void Reset(double CenterX, double CenterY, double Radius, double InStep)
	{
		Step = InStep;
		CountX = CountY = static_cast<int>(std::ceil(Radius * 2.0 / Step)) + 1;
		MinX = CenterX - Radius;
		MinY = CenterY - Radius;
		Height.assign(static_cast<size_t>(CountX) * CountY, -99999.f);
		Shore.assign(static_cast<size_t>(CountX) * CountY, -60000.f);
	}
	bool Read(double X, double Y, double& OutHeight, double& OutShore) const
	{
		const double GX = (X - MinX) / Step, GY = (Y - MinY) / Step;
		if (!(GX >= 0.0 && GY >= 0.0 && GX < CountX - 1 && GY < CountY - 1))
		{
			return false;
		}
		const int IX = static_cast<int>(GX), IY = static_cast<int>(GY);
		const double TX = GX - IX, TY = GY - IY;
		const size_t At = static_cast<size_t>(IY) * CountX + IX;
		const float A = Height[At], B = Height[At + 1], C = Height[At + CountX], D = Height[At + CountX + 1];
		if (std::min(std::min(A, B), std::min(C, D)) < -90000.f)
		{
			return false;
		}
		OutHeight = Mix(Mix(A, B, TX), Mix(C, D, TX), TY);
		OutShore = Mix(Mix(Shore[At], Shore[At + 1], TX), Mix(Shore[At + CountX], Shore[At + CountX + 1], TX), TY);
		return true;
	}
};

/** Distance to the shore at one place, as a town was planned with it. */
struct FCoastCheck
{
	double X = 0.0;
	double Y = 0.0;
	double Shore = 0.0;
	/** No land was built there yet. */
	bool bKnown = false;
};

/** Remembers the coast around the middle of a town, where its harbour stands or would stand. */
inline std::vector<FCoastCheck> TakeCoastChecks(const FGroundGrid& Ground, double X, double Y)
{
	constexpr int Side = 4;
	constexpr double Spacing = 6000.0;
	std::vector<FCoastCheck> Checks;
	for (int IX = -Side; IX <= Side; ++IX)
	{
		for (int IY = -Side; IY <= Side; ++IY)
		{
			FCoastCheck Check;
			Check.X = X + IX * Spacing;
			Check.Y = Y + IY * Spacing;
			double Height = 0.0;
			Check.bKnown = Ground.Read(Check.X, Check.Y, Height, Check.Shore);
			Checks.push_back(Check);
		}
	}
	return Checks;
}

/** Has finer land moved the coast, so that the harbour belongs somewhere else? ReadShore gives the distance to the shore now, false where nothing is known. */
inline bool HasCoastChanged(const std::vector<FCoastCheck>& Checks, const std::function<bool(double, double, double&)>& ReadShore)
{
	size_t Changed = 0;
	for (const FCoastCheck& Check : Checks)
	{
		double Shore = 0.0;
		Changed += ReadShore(Check.X, Check.Y, Shore) && (!Check.bKnown || std::fabs(Shore - Check.Shore) > 1000.0) ? 1 : 0;
	}
	return Changed * 5 > Checks.size();
}

/** One part of a building or harbour. */
struct FPart
{
	/** Index into FTownPlan::Names. */
	int Name = 0;
	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
	/** Radians. */
	double Yaw = 0.0;
	double Scale = 1.0;
	/** Times Scale: along the wall and upwards, for modules that fill the walls of a real house. */
	double ScaleY = 1.0;
	double ScaleZ = 1.0;
	/** Same for the whole house: picks colors. */
	float House = 0.f;
	/** Different for every part: which windows are lit. */
	float Light = 0.f;
	float Wear = 0.f;
};

/** A boat on its place. */
struct FBoatPlace
{
	std::string Name;
	double X = 0.0;
	double Y = 0.0;
	double Yaw = 0.0;
};

/** A rectangle at sea that has to be deep, in cm. Yaw in radians along its length. */
struct FBasin
{
	double X = 0.0;
	double Y = 0.0;
	double Yaw = 0.0;
	double HalfLength = 0.0;
	double HalfWidth = 0.0;
};

/** A house of a town while and after it is built, so that it can be found and replaced. X looks out of its front. */
struct FTownHouse
{
	const char* Kind = "Home";
	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
	double Yaw = 0.0;
	double HalfX = 0.0;
	double HalfY = 0.0;
	/** Upper edge of its walls and of the whole house. */
	double Eaves = 0.0;
	double Height = 0.0;
	int Floors = 0;
	bool bReplaced = false;
	/** Its parts in FTownPlan::Parts while the plan is made. */
	size_t First = 0;
	size_t Last = 0;

	bool Contains(double PX, double PY, double More = 0.0) const
	{
		const double C = std::cos(Yaw), S = std::sin(Yaw), DX = PX - X, DY = PY - Y;
		return std::fabs(DX * C + DY * S) <= HalfX + More && std::fabs(DY * C - DX * S) <= HalfY + More;
	}
};

/** A house that an own model replaces: a place inside of it, and the ground of the model. Half sizes 0: only the house goes away. */
struct FGoneHouse
{
	double X = 0.0;
	double Y = 0.0;
	double ModelX = 0.0;
	double ModelY = 0.0;
	double ModelYaw = 0.0;
	double HalfX = 0.0;
	double HalfY = 0.0;
};

struct FTownPlan
{
	std::vector<std::string> Names;
	std::vector<FPart> Parts;
	std::vector<FBoatPlace> Boats;
	/** Water before the quay and on the way out to sea, as deep as FTownInput::HarbourDepth. */
	std::vector<FBasin> Basins;
	double HarbourDepth = 0.0;
	/** The harbour uses this part of a quay that somebody else has built, there is no SM_LW_Quay then. */
	std::vector<FShoreLine> Walls;
	int Houses = 0;
	std::vector<FTownHouse> Built;
	/** Cells of 5 m where nothing may grow. */
	std::unordered_set<uint64_t> Taken;

	static uint64_t Cell(double X, double Y)
	{
		return (static_cast<uint64_t>(static_cast<uint32_t>(static_cast<int32_t>(std::floor(X / 500.0)))) << 32) | static_cast<uint32_t>(static_cast<int32_t>(std::floor(Y / 500.0)));
	}
};

/** A circle where nothing may be built, in cm. */
struct FFreeArea
{
	double X = 0.0;
	double Y = 0.0;
	double Radius = 0.0;
};

/** Quay walls near a town that somebody else has built, e.g. a build zone. */
struct FTownWalls
{
	std::vector<FShoreLine> Lines;
	/** All shore around, also without a wall. */
	std::vector<FShorePiece> Shore;
	/** Upper edge above the sea. */
	double Height = 320.0;
};

struct FTownInput
{
	/** On the shore. */
	double X = 0.0;
	double Y = 0.0;
	int Style = 0;
	double Population = 1000.0;
	bool bPort = false;
	/** Nothing but deep water before the shore and on the way out to sea: somebody else builds the quay. */
	bool bOnlyWater = false;
	/** Nothing but the harbour: no houses, no piers. */
	bool bOnlyHarbour = false;
	/** Length of the quay in cm. 0: as the number of people says. */
	double QuayLength = 0.0;
	FTownWalls Walls;
	uint32_t Seed = 1;
	/** Another number arranges cranes, sheds and containers of the harbour anew, all houses stay. */
	int Arrangement = 0;
	/** Own modules that stand in the harbour besides the built-in ones. */
	std::vector<FDockExtra> Extras;
	std::vector<FFreeArea> KeepFree;
	/** How deep the water in a harbour has to be, in cm. 0: as it is. */
	double HarbourDepth = 0.0;
	/** The ship that has to fit in. */
	double ShipHalfLength = 7000.0;
	double ShipHalfWidth = 1000.0;
	/** Own building modules that may be used here. */
	std::vector<FKitRules> Kits;
	/** Real houses stand here, so none are made up. */
	std::function<bool(double, double)> IsReal;
	/** False: streets and blocks from CityPlanner.h stand here, only harbour, shore and landmarks are missing. */
	bool bRows = true;
	/** Own models stand here instead. All other houses stay where they are. */
	std::vector<FGoneHouse> Gone;
	/** Closed rows of built-in parts: every house stands this much further ahead than the one on its left, in cm. Own modules bring their own number. */
	double RowStep = 0.0;
	/** After so many houses the row begins again. */
	int RowStepHouses = 5;
	/** How many of the rows do that, 0 to 1. The others stand in one line. */
	double RowStepShare = 1.0;
};

/** A single house on a place that somebody else has chosen. */
struct FBuildingInput
{
	double X = 0.0;
	double Y = 0.0;
	/** Highest ground below the house. */
	double Z = 0.0;
	double Yaw = 0.0;
	int Style = 0;
	EHouseKind Kind = EHouseKind::Home;
	/** Modules along the front, into the depth and floors. */
	int Wide = 3;
	int Deep = 2;
	int Floors = 2;
	uint32_t Seed = 1;
};

/** Half of the ground a house needs, X into its depth and Y along its front. */
struct FHalfSize
{
	double X = 0.0;
	double Y = 0.0;
};
inline FHalfSize HouseHalfSize(int Wide, int Deep, double Width = 300.0)
{
	return { Deep * Width * 0.5 + 60.0, Wide * Width * 0.5 + 60.0 };
}

/** This far from the shore the sea is deep enough by itself, also at a flat beach. Follows the ground of the world system (BcsTerrain::GroundAt) with a reserve. */
inline double DeepFromShore(double Depth)
{
	constexpr double Slope = 0.035;
	constexpr double Bend = 3150.0 / (60000.0 * 60000.0);
	return std::min((std::sqrt(Slope * Slope + 4.0 * Bend * Depth) - Slope) / (2.0 * Bend) * 1.25, 55000.0);
}

/** From this length on a harbour gets the big cranes, in cm. */
constexpr double LargeQuay = 18000.0;

/** Length of the town along the shore to each side, in cm. */
inline double TownExtent(double Population)
{
	return Limit(900.0 * std::pow(std::max(Population, 60.0), 0.38), 7000.0, 210000.0);
}
inline double TownDepth(double Population)
{
	return Limit(1500.0 * std::pow(std::max(Population, 60.0), 0.27), 4500.0, 58000.0);
}

/** How far a ship may move along a quay that is shorter than itself, until one end is flush with the quay. */
inline double BerthShift(double HalfQuay, double ShipHalfLength)
{
	return std::clamp(ShipHalfLength - HalfQuay, 0.0, 3000.0);
}

class FTownPlanner
{
public:
	FTownPlanner(const FTownInput& InInput, const FGroundGrid& InGround) : Input(InInput), Ground(InGround) {}

	FTownPlan Build()
	{
		if (!FindShore(Input.X, Input.Y, 0.0, StartX, StartY))
		{
			return std::move(Plan);
		}
		const double Extent = TownExtent(Input.Population);
		if (Input.bOnlyWater)
		{
			double NX = 0.0, NY = 0.0;
			if (Inland(StartX, StartY, NX, NY))
			{
				DigHarbour(0.0, 0.0, std::min(Extent, 60000.0), std::atan2(-NY, -NX));
			}
			return std::move(Plan);
		}
		if (Input.bOnlyHarbour)
		{
			BuildHarbour();
			return std::move(Plan);
		}
		if (Input.QuayLength <= 0.0)
		{
			LeaveSpit(Extent);
		}
		BuildHarbour();
		BuildLandmark();
		if (Input.bRows)
		{
			BuildRows(Extent);
		}
		BuildShoreline(Extent);
		OpenGables();
		TakeAway();
		return std::move(Plan);
	}

	/** Only one house, from this kit or without one from the built-in parts. */
	FTownPlan BuildOne(const FBuildingInput& House, const FKitRules* Kit)
	{
		const FFrame F = Frame(House.X, House.Y, House.Z + 12.0, House.Yaw);
		FHouseSpec Spec;
		if (Kit)
		{
			Spec.Width = Kit->Width;
			Spec.Height = Kit->Height;
			Spec.bFlat = Kit->bFlat;
			Spec.Wide = House.Wide;
			Spec.Deep = House.Deep;
			Spec.Floors = House.Floors;
			Spec.bShop = House.Kind == EHouseKind::Shop;
			Spec.Seed = static_cast<int>(F.House * 1000.f);
			AddKitHouse(*Kit, F, Spec);
		}
		else
		{
			AddHouse(House.Style, F, House.Wide, House.Deep, House.Floors, House.Kind == EHouseKind::Shop);
		}
		OpenGables();
		const FHalfSize Size = HouseHalfSize(House.Wide, House.Deep, Spec.Width);
		Take(House.X, House.Y, House.Yaw, Size.X + 90.0, Size.Y);
		return std::move(Plan);
	}

private:
	const FTownInput& Input;
	const FGroundGrid& Ground;
	FTownPlan Plan;
	std::unordered_map<std::string, int> Known;
	double StartX = 0.0;
	double StartY = 0.0;
	double HarbourHalf = 0.0;
	int Counter = 0;
	int KitCounter = 0;
	int RowCounter = 0;
	/** A gable that may get a roof beyond its wall, as soon as all neighbours are known. */
	struct FGable
	{
		size_t Part = 0;
		size_t House = 0;
		/** 1: the side at +Y of the house, -1: the other one. */
		double Side = 1.0;
		std::string Open;
		double Stretch = 1.0;
	};
	std::vector<FGable> Gables;

	/** Numbers for own modules come from a row of their own, so a town without them stays as it was. */
	double KitRandom() { return Hash01(++KitCounter, 91, Input.Seed); }
	double Random() { return Hash01(++Counter, 17, Input.Seed); }
	int NameIndex(const std::string& Name)
	{
		const auto Found = Known.find(Name);
		if (Found != Known.end())
		{
			return Found->second;
		}
		const int Index = static_cast<int>(Plan.Names.size());
		Plan.Names.push_back(Name);
		Known.emplace(Name, Index);
		return Index;
	}

	/** Points from the sea to the land. Length 1, false on flat ground without a shore nearby. */
	bool Inland(double X, double Y, double& OutX, double& OutY) const
	{
		double H = 0.0, A = 0.0, B = 0.0, C = 0.0, D = 0.0;
		const double E = std::max(Ground.Step, 900.0);
		if (!Ground.Read(X + E, Y, H, A) || !Ground.Read(X - E, Y, H, B) || !Ground.Read(X, Y + E, H, C) || !Ground.Read(X, Y - E, H, D))
		{
			return false;
		}
		const double GX = A - B, GY = C - D, L = std::sqrt(GX * GX + GY * GY);
		if (L < E * 0.35)
		{
			return false;
		}
		OutX = GX / L;
		OutY = GY / L;
		return true;
	}
	/** Moves a point until it stands this far from the shore. */
	bool FindShore(double X, double Y, double Distance, double& OutX, double& OutY) const
	{
		for (int Try = 0; Try < 14; ++Try)
		{
			double H = 0.0, S = 0.0, NX = 0.0, NY = 0.0;
			if (!Ground.Read(X, Y, H, S) || !Inland(X, Y, NX, NY))
			{
				return false;
			}
			const double Miss = Distance - S;
			if (std::fabs(Miss) < 60.0)
			{
				OutX = X;
				OutY = Y;
				return true;
			}
			const double Move = Limit(Miss * 0.85, -12000.0, 12000.0);
			X += NX * Move;
			Y += NY * Move;
		}
		return false;
	}

	bool IsKeptFree(double X, double Y) const
	{
		for (const FFreeArea& Area : Input.KeepFree)
		{
			if ((X - Area.X) * (X - Area.X) + (Y - Area.Y) * (Y - Area.Y) < Area.Radius * Area.Radius)
			{
				return true;
			}
		}
		return false;
	}

	/** Is a rectangle free, dry and level? OutHigh and OutLow are its highest and lowest ground. */
	bool Fits(double X, double Y, double Yaw, double HalfX, double HalfY, double Steepest, double Driest, double& OutHigh, double& OutLow) const
	{
		const double C = std::cos(Yaw), S = std::sin(Yaw);
		OutHigh = -1e9;
		OutLow = 1e9;
		const int NX = std::max(2, static_cast<int>(HalfX / 220.0)), NY = std::max(2, static_cast<int>(HalfY / 220.0));
		for (int I = 0; I <= NX; ++I)
		{
			for (int J = 0; J <= NY; ++J)
			{
				const double LX = Mix(-HalfX, HalfX, static_cast<double>(I) / NX), LY = Mix(-HalfY, HalfY, static_cast<double>(J) / NY);
				const double PX = X + LX * C - LY * S, PY = Y + LX * S + LY * C;
				double H = 0.0, Shore = 0.0;
				if (Plan.Taken.count(FTownPlan::Cell(PX, PY)) || IsKeptFree(PX, PY) || (Input.IsReal && Input.IsReal(PX, PY)) || !Ground.Read(PX, PY, H, Shore) || Shore < Driest || H < 40.0)
				{
					return false;
				}
				OutHigh = std::max(OutHigh, H);
				OutLow = std::min(OutLow, H);
			}
		}
		return OutHigh - OutLow <= Steepest;
	}
	void Take(double X, double Y, double Yaw, double HalfX, double HalfY)
	{
		const double C = std::cos(Yaw), S = std::sin(Yaw);
		const int NX = std::max(1, static_cast<int>(HalfX / 200.0)), NY = std::max(1, static_cast<int>(HalfY / 200.0));
		for (int I = 0; I <= NX; ++I)
		{
			for (int J = 0; J <= NY; ++J)
			{
				const double LX = Mix(-HalfX, HalfX, static_cast<double>(I) / NX), LY = Mix(-HalfY, HalfY, static_cast<double>(J) / NY);
				Plan.Taken.insert(FTownPlan::Cell(X + LX * C - LY * S, Y + LX * S + LY * C));
			}
		}
	}

	struct FFrame
	{
		double X, Y, Z, Yaw;
		float House, Wear;
	};

	static FFrame Moved(const FFrame& F, double LX, double LY)
	{
		FFrame Out = F;
		Out.X += LX * std::cos(F.Yaw) - LY * std::sin(F.Yaw);
		Out.Y += LX * std::sin(F.Yaw) + LY * std::cos(F.Yaw);
		return Out;
	}

	/** Remembers a house whose parts begin at First. */
	void Remember(const char* Kind, size_t First, const FFrame& F, double HalfX, double HalfY, double Eaves, double Height, int Floors)
	{
		FTownHouse House;
		House.Kind = Kind;
		House.X = F.X;
		House.Y = F.Y;
		House.Z = F.Z;
		House.Yaw = F.Yaw;
		House.HalfX = HalfX;
		House.HalfY = HalfY;
		House.Eaves = Eaves;
		House.Height = Height;
		House.Floors = Floors;
		House.First = First;
		House.Last = Plan.Parts.size();
		Plan.Built.push_back(House);
	}

	/** A house with a free gable gets a roof that reaches beyond the wall, at both gables: they are always alike. */
	void OpenGables()
	{
		// Nobody builds houses wider than this
		constexpr double Size = 6000.0;
		std::unordered_map<uint64_t, std::vector<size_t>> Near;
		const auto Cell = [](double X, double Y) { return (static_cast<uint64_t>(static_cast<uint32_t>(static_cast<int32_t>(std::floor(X / Size)))) << 32) | static_cast<uint32_t>(static_cast<int32_t>(std::floor(Y / Size))); };
		for (size_t Index = 0; Index < Plan.Built.size(); ++Index)
		{
			Near[Cell(Plan.Built[Index].X, Plan.Built[Index].Y)].push_back(Index);
		}
		enum class ESide { Free, Low, Joined };
		const auto LookAt = [&](const FGable& Gable)
		{
			const FTownHouse& House = Plan.Built[Gable.House];
			const double C = std::cos(House.Yaw), S = std::sin(House.Yaw);
			ESide Side = ESide::Free;
			for (int Look = 0; Look < 18; ++Look)
			{
				// Twice the usual overhang, along the whole gable
				const double Across = (Look % 9 - 4) * 0.25, LX = House.HalfX * Across, LY = Gable.Side * (House.HalfY + (Look < 9 ? 60.0 : 180.0));
				const double X = House.X + LX * C - LY * S, Y = House.Y + LX * S + LY * C;
				for (int Beside = 0; Beside < 9; ++Beside)
				{
					const auto Found = Near.find(Cell(X + (Beside % 3 - 1) * Size, Y + (Beside / 3 - 1) * Size));
					if (Found == Near.end())
					{
						continue;
					}
					for (const size_t Index : Found->second)
					{
						const FTownHouse& Other = Plan.Built[Index];
						if (Index != Gable.House && Other.Contains(X, Y))
						{
							const double OtherAcross = ((X - Other.X) * std::cos(Other.Yaw) + (Y - Other.Y) * std::sin(Other.Yaw)) / Other.HalfX;
							if (!IsRoofAbove(House.Z + House.Eaves, House.Height - House.Eaves, 1.0 - std::fabs(Across), Other.Z + Other.Eaves, Other.Height - Other.Eaves, 1.0 - std::fabs(OtherAcross)))
							{
								return ESide::Joined;
							}
							Side = ESide::Low;
						}
					}
				}
			}
			return Side;
		};
		std::vector<ESide> Sides;
		std::vector<bool> bOpen(Plan.Built.size(), false);
		for (const FGable& Gable : Gables)
		{
			Sides.push_back(LookAt(Gable));
			bOpen[Gable.House] = bOpen[Gable.House] || Sides.back() == ESide::Free;
		}
		for (size_t Index = 0; Index < Gables.size(); ++Index)
		{
			const FGable& Gable = Gables[Index];
			if (bOpen[Gable.House])
			{
				Plan.Parts[Gable.Part].Name = NameIndex(Gable.Open);
				Plan.Parts[Gable.Part].ScaleY = Sides[Index] == ESide::Joined ? TightVerge : Gable.Stretch;
			}
		}
		Gables.clear();
	}

	/** Last of all, so that no other house gets other random numbers when one is replaced. */
	void TakeAway()
	{
		if (Input.Gone.empty())
		{
			return;
		}
		std::vector<FTownHouse> Kept;
		std::vector<bool> bDrop(Plan.Parts.size(), false);
		for (FTownHouse& House : Plan.Built)
		{
			bool bCovered = false;
			for (const FGoneHouse& Gone : Input.Gone)
			{
				House.bReplaced = House.bReplaced || House.Contains(Gone.X, Gone.Y);
				FTownHouse Model;
				Model.X = Gone.ModelX;
				Model.Y = Gone.ModelY;
				Model.Yaw = Gone.ModelYaw;
				Model.HalfX = Gone.HalfX;
				Model.HalfY = Gone.HalfY;
				const double C = std::cos(House.Yaw), S = std::sin(House.Yaw);
				for (int Look = 0; Look < 25 && !bCovered && Gone.HalfX > 0.0; ++Look)
				{
					// A shared wall is no reason to leave
					const double LX = House.HalfX * 0.85 * (Look % 5 - 2) * 0.5, LY = House.HalfY * 0.85 * (Look / 5 - 2) * 0.5;
					bCovered = Model.Contains(House.X + LX * C - LY * S, House.Y + LX * S + LY * C);
				}
			}
			if (House.bReplaced || bCovered)
			{
				std::fill(bDrop.begin() + static_cast<std::ptrdiff_t>(House.First), bDrop.begin() + static_cast<std::ptrdiff_t>(House.Last), true);
			}
			if (House.bReplaced || !bCovered)
			{
				Kept.push_back(House);
			}
		}
		std::vector<FPart> Parts;
		Parts.reserve(Plan.Parts.size());
		for (size_t Index = 0; Index < Plan.Parts.size(); ++Index)
		{
			if (!bDrop[Index])
			{
				Parts.push_back(Plan.Parts[Index]);
			}
		}
		Plan.Parts = std::move(Parts);
		Plan.Built = std::move(Kept);
		for (const FGoneHouse& Gone : Input.Gone)
		{
			if (Gone.HalfX > 0.0)
			{
				Take(Gone.ModelX, Gone.ModelY, Gone.ModelYaw, Gone.HalfX, Gone.HalfY);
			}
		}
	}
	void Put(const FFrame& F, const std::string& Name, double LX, double LY, double LZ, double LocalYaw = 0.0, double Scale = 1.0)
	{
		const double C = std::cos(F.Yaw), S = std::sin(F.Yaw);
		FPart Part;
		Part.Name = NameIndex(Name);
		Part.X = F.X + LX * C - LY * S;
		Part.Y = F.Y + LX * S + LY * C;
		Part.Z = F.Z + LZ;
		Part.Yaw = F.Yaw + LocalYaw;
		Part.Scale = Scale;
		Part.House = F.House;
		Part.Wear = F.Wear;
		Part.Light = static_cast<float>(Random());
		Plan.Parts.push_back(Part);
	}
	FFrame Frame(double X, double Y, double Z, double Yaw)
	{
		return { X, Y, Z, Yaw, static_cast<float>(Random()), static_cast<float>(Random()) };
	}

	/** A house from facade modules of 3 m. Its front looks to +X. */
	void AddHouse(int Style, const FFrame& F, int Wide, int Deep, int Floors, bool bShop)
	{
		const std::string P = std::string("SM_LW_") + StyleName(Style) + "_";
		const size_t First = Plan.Parts.size();
		FHouseSpec Spec;
		Spec.Height = StyleHeight(Style);
		Spec.bFlat = StyleIsFlat(Style);
		Spec.Wide = Wide;
		Spec.Deep = Deep;
		Spec.Floors = Floors;
		Spec.bShop = bShop;
		Spec.Seed = static_cast<int>(F.House * 1000.f);
		Spec.bFreeRight = Spec.bFreeLeft = false;
		for (const FHousePiece& Piece : LayoutHouse(Spec))
		{
			if (Piece.Slot >= ESlot::RoofEnd2 && Piece.Slot <= ESlot::RoofEnd4)
			{
				Gables.push_back({ Plan.Parts.size(), Plan.Built.size(), Piece.Turn ? -1.0 : 1.0, P + SlotName(RoofSlot(ESlot::RoofEndOpen2, Deep)), 1.0 });
			}
			Put(F, P + SlotName(BuiltInSlot(Piece.Slot)), Piece.X, Piece.Y, Piece.Z, Piece.Turn * Pi * 0.5);
		}
		if (Random() < 0.7)
		{
			Put(F, P + "Top", 40.0, (Random() - 0.5) * (Wide * 300.0 - 260.0), Floors * Spec.Height);
		}
		Remember(bShop ? "Shop" : "Home", First, F, Deep * 150.0, Wide * 150.0, Floors * Spec.Height, Floors * Spec.Height + (Spec.bFlat ? 70.0 : Deep * 110.0), Floors);
		++Plan.Houses;
	}

	/** A house from own modules, named Kit/<Kit>/<Module>. */
	void AddKitHouse(const FKitRules& Kit, const FFrame& F, FHouseSpec Spec)
	{
		Spec.bFreeRight = Spec.bFreeLeft = false;
		const std::string P = "Kit/" + Kit.Name + "/";
		const size_t First = Plan.Parts.size();
		const auto PutPiece = [&](const FHousePiece& Piece)
		{
			const std::string Module = PickModule(Kit, Piece.Slot, Piece.Pick);
			if (!Module.empty())
			{
				const ESlot Open = RoofSlot(ESlot::RoofEndOpen2, Spec.Deep);
				if (Piece.Slot >= ESlot::RoofEnd2 && Piece.Slot <= ESlot::RoofEnd4 && Kit.Has(Open))
				{
					Gables.push_back({ Plan.Parts.size(), Plan.Built.size(), Piece.Turn ? -1.0 : 1.0, P + PickModule(Kit, Open, Piece.Pick), StretchOf(Kit, Open) });
				}
				Put(F, P + Module, Piece.X, Piece.Y, Piece.Z, Piece.Turn * Pi * 0.5);
			}
		};
		for (const FHousePiece& Piece : LayoutHouse(Spec))
		{
			PutPiece(Piece);
		}
		FHousePiece Top;
		if (LayoutTop(Spec, Top))
		{
			PutPiece(Top);
		}
		Remember(Spec.bShop ? "Shop" : "Home", First, F, Spec.Deep * Spec.Width * 0.5, Spec.Wide * Spec.Width * 0.5, Spec.Floors * Spec.Height, Spec.Floors * Spec.Height + (Spec.bFlat ? 70.0 : Spec.Deep * Spec.Width * 0.37), Spec.Floors);
		++Plan.Houses;
	}

	void AddTower(const FFrame& F, int Kind, int Segments)
	{
		static const char* const Names[] = { "SM_LW_TowerGlass", "SM_LW_TowerOffice", "SM_LW_TowerFlats" };
		const size_t First = Plan.Parts.size();
		for (int Index = 0; Index < Segments; ++Index)
		{
			Put(F, Names[Kind], 0.0, 0.0, Index * 1400.0);
		}
		Put(F, std::string(Names[Kind]) + "Top", 0.0, 0.0, Segments * 1400.0);
		Remember("Office", First, F, 1250.0, 1250.0, Segments * 1400.0, Segments * 1400.0 + 70.0, Segments * 4);
		++Plan.Houses;
	}

	/** Rows of houses along the shore, each one at its own distance. */
	void BuildRows(double Extent)
	{
		const double Depth = TownDepth(Input.Population);
		const double Size = Limit(std::log10(std::max(Input.Population, 100.0)) - 2.0, 0.0, 4.0);
		// Old towns in the north, in Britain and around the Mediterranean stand wall to wall
		const bool bClosed = Input.Style <= 2 && Input.Population > 4000.0;
		double Distance = 2600.0;
		for (int Row = 0; Distance < Depth && Plan.Parts.size() < 130000; ++Row)
		{
			const bool bToSea = Row % 2 == 0;
			const double RowExtent = Extent * (1.0 - 0.45 * Distance / Depth) * (0.85 + 0.3 * Random());
			for (int Side = -1; Side <= 1; Side += 2)
			{
				double X = 0.0, Y = 0.0;
				if (!FindShore(StartX, StartY, Distance, X, Y))
				{
					continue;
				}
				double Along = 0.0;
				int SinceGap = 0;
				FRowSteps Steps;
				double RowStep = 0.0;
				bool bBefore = false;
				// The last house keeps its garden free of everything but the next house in a closed row
				struct FKept { double X, Y, Yaw, HalfX, HalfY; } Kept = {};
				bool bKept = false;
				const auto TakeKept = [&]()
				{
					if (bKept)
					{
						Take(Kept.X, Kept.Y, Kept.Yaw, Kept.HalfX, Kept.HalfY);
					}
					bKept = false;
				};
				while (Along < RowExtent)
				{
					double NX = 0.0, NY = 0.0;
					if (!Inland(X, Y, NX, NY))
					{
						break;
					}
					const double Rank = std::exp(-std::pow(Along / (Extent * 0.55), 2.0));
					const int Wide = 2 + static_cast<int>(Random() * (bClosed ? 2.6 : 2.2 + 0.4 * Size));
					const int Deep = 2 + static_cast<int>(Random() * 2.4);
					// Own modules decide on their size themselves
					const bool bNearQuay = HarbourHalf > 0.0 && Along < HarbourHalf * 1.8 && Distance < 20000.0;
					const EHouseKind Use = Input.Kits.empty() ? EHouseKind::Home : bNearQuay ? EHouseKind::Warehouse : Row < 2 && Rank > 0.4 && KitRandom() < 0.5 ? EHouseKind::Shop : EHouseKind::Home;
					const int KitIndex = Input.Kits.empty() ? -1 : PickKit(Input.Kits, Input.Population > 300000.0 && KitRandom() < 0.35 ? static_cast<int>(EStyle::Modern) : Input.Style, Use, KitRandom());
					FHouseSpec Own;
					if (KitIndex >= 0)
					{
						const double RandomWide = KitRandom(), RandomDeep = KitRandom();
						Own = SizeHouse(Input.Kits[static_cast<size_t>(KitIndex)], RandomWide, RandomDeep, 1, Use == EHouseKind::Shop, static_cast<int>(KitRandom() * 1000.0));
					}
					const double HalfDeep = KitIndex >= 0 ? Own.Deep * Own.Width * 0.5 : Deep * 150.0;
					const double Half = KitIndex >= 0 ? Own.Wide * Own.Width * 0.5 : Wide * 150.0;
					const bool bWallToWall = bClosed && Rank > 0.35;
					const double Garden = bWallToWall ? 30.0 : 350.0 + 1100.0 * Random() * (1.4 - Rank);
					// All fronts of a closed row stand in one line, or each one a step further than the one before
					double Ahead = 0.0;
					if (bWallToWall)
					{
						constexpr double FrontLine = 450.0;
						const int Stairs = KitIndex >= 0 ? Input.Kits[static_cast<size_t>(KitIndex)].RowStepHouses : Input.RowStepHouses;
						if (!bBefore || Steps.Count == 0 || Steps.Count >= Stairs)
						{
							RowStep = Hash01(++RowCounter, 93, Input.Seed) < Input.RowStepShare ? Input.RowStep : 0.0;
						}
						// To the right as seen from the house, no matter which way the row is built
						const double Way = bToSea ? -Side : Side;
						Ahead = FrontLine - HalfDeep + Steps.Next(Way * (KitIndex >= 0 ? Input.Kits[static_cast<size_t>(KitIndex)].RowStep : RowStep), Stairs, bBefore);
					}
					const bool bJoined = bWallToWall && bBefore;
					bBefore = bWallToWall;
					const double Step = Half + Garden * 0.5;
					// Along the shore, then back to the distance of the row
					const auto Walk = [&](double Length)
					{
						double TX = 0.0, TY = 0.0;
						if (!Inland(X, Y, TX, TY))
						{
							return false;
						}
						return FindShore(X - TY * Length * Side, Y + TX * Length * Side, Distance, X, Y);
					};
					if (!Walk(Step))
					{
						break;
					}
					Along += Step;
					if (Inland(X, Y, NX, NY) && !(std::fabs(Along) < HarbourHalf && Distance < 13000.0))
					{
						const double Yaw = std::atan2(NY, NX) + (bToSea ? Pi : 0.0) + (bClosed ? 0.0 : (Random() - 0.5) * 0.16);
						// Where the shore bends the two would stand in each other
						if (!bJoined || std::cos(Yaw - Kept.Yaw) < 0.985)
						{
							TakeKept();
						}
						const double PX = X + std::cos(Yaw) * Ahead, PY = Y + std::sin(Yaw) * Ahead;
						double High = 0.0, Lowest = 0.0;
						const double Chance = 0.32 + 0.66 * Rank;
						const bool bTower = Input.Population > 700000.0 && Distance > 8000.0 && Rank > 0.4 && Random() < 0.12 * (Size - 2.0) * Rank;
						if (bTower)
						{
							TakeKept();
						}
						if (bTower && Fits(X, Y, Yaw, 1500.0, 1500.0, 900.0, 3000.0, High, Lowest))
						{
							const int Kind = static_cast<int>(Random() * 2.99);
							AddTower(Frame(X, Y, High - 40.0, Yaw), Kind, 3 + static_cast<int>(Random() * Random() * 15.0 * Rank));
							Take(X, Y, Yaw, 1700.0, 1700.0);
						}
						else if (Random() < Chance && Fits(PX, PY, Yaw, HalfDeep + 60.0, Half - 20.0, 620.0, 900.0, High, Lowest))
						{
							const double Lift = Input.Style == 4 || Input.Style == 6 || Input.Style == 7 ? 0.5 : 1.0;
							const int Floors = 1 + static_cast<int>(Random() * (1.15 + Lift * Size * 0.95 * (0.3 + 0.7 * Rank)));
							const int Style = Input.Population > 300000.0 && Random() < 0.35 ? static_cast<int>(EStyle::Modern) : Input.Style;
							if (KitIndex >= 0)
							{
								const FKitRules& Kit = Input.Kits[static_cast<size_t>(KitIndex)];
								Own.Floors = std::clamp(std::min(Floors, 7), Kit.MinFloors, std::max(Kit.MaxFloors, Kit.MinFloors));
								AddKitHouse(Kit, Frame(PX, PY, High + 12.0, Yaw), Own);
							}
							else
							{
								AddHouse(Style, Frame(PX, PY, High + 12.0, Yaw), Wide, Deep, std::min(Floors, 7), Row < 2 && Rank > 0.4 && Random() < 0.5);
							}
							TakeKept();
							Kept = { PX, PY, Yaw, HalfDeep + 150.0, Half + 60.0 };
							bKept = true;
						}
					}
					if (!Walk(Step))
					{
						break;
					}
					Along += Step;
					// A side street now and then
					if (++SinceGap >= 5 && Random() < 0.45)
					{
						SinceGap = 0;
						bBefore = false;
						if (!Walk(900.0))
						{
							break;
						}
						Along += 900.0;
					}
				}
				TakeKept();
			}
			// Two rows stand back to back, then comes a street
			Distance += bToSea ? 2300.0 : 3100.0;
		}
	}

	void BuildLandmark()
	{
		// Blocks have churches of their own
		if ((Input.Population < 350.0 && Random() < 0.6) || (!Input.bRows && (Input.Style < 4 || Input.Style > 6)))
		{
			return;
		}
		const int Style = std::min(Input.Style, 7);
		const int Count = Input.Population > 400000.0 ? 3 : Input.Population > 40000.0 ? 2 : 1;
		for (int Index = 0; Index < Count; ++Index)
		{
			for (int Try = 0; Try < 14; ++Try)
			{
				double X = StartX, Y = StartY, NX = 0.0, NY = 0.0;
				const double Distance = 5200.0 + 900.0 * Try + 9000.0 * Index + (HarbourHalf > 0.0 ? 6000.0 : 0.0);
				if (!Inland(X, Y, NX, NY))
				{
					return;
				}
				const double Side = (Index % 2 ? -1.0 : 1.0) * (1200.0 + 1700.0 * (Try % 5)) + Index * 14000.0 * (Index % 2 ? -1.0 : 1.0);
				if (!FindShore(X - NY * Side, Y + NX * Side, std::min(Distance, 56000.0), X, Y) || !Inland(X, Y, NX, NY))
				{
					continue;
				}
				const double Yaw = std::atan2(NY, NX) + Pi;
				double High = 0.0, Lowest = 0.0;
				if (Fits(X, Y, Yaw, 1900.0, 1000.0, 900.0, 1500.0, High, Lowest))
				{
					const FFrame F = Frame(X, Y, High - 10.0, Yaw);
					Put(F, std::string("SM_LW_Landmark_") + StyleName(Style), 900.0, 0.0, 0.0);
					// Size of the models in scripts/living-world/buildings.mjs: back, front, half of the width and height
					static const double Sizes[][4] = { { -2720, 400, 600, 6300 }, { -2320, 370, 510, 2660 }, { -2320, 50, 1130, 3150 }, { -1520, 230, 410, 2550 }, { -625, 625, 625, 2715 }, { -900, 925, 1210, 3420 }, { -1520, 140, 470, 1520 }, { -1920, 255, 520, 3300 } };
					const double* Size = Sizes[Style];
					Remember("Church", Plan.Parts.size() - 1, Moved(F, 900.0 + (Size[0] + Size[1]) * 0.5, 0.0), (Size[1] - Size[0]) * 0.5, Size[2], Size[3], Size[3], 1);
					Take(X, Y, Yaw, 2300.0, 1300.0);
					break;
				}
			}
		}
	}

	bool HasHarbour() const { return Input.bPort || Input.Population >= 9000.0; }

	/** Whether there is land for a harbour behind this point of the shore, and not just a sandbank or a mole. */
	bool HasLandBehind(double X, double Y) const
	{
		double NX = 0.0, NY = 0.0;
		if (!Inland(X, Y, NX, NY))
		{
			return false;
		}
		for (double Way = 6000.0; Way <= 15000.0; Way += 1000.0)
		{
			double H = 0.0, Shore = 0.0;
			if (Ground.Read(X + NX * Way, Y + NY * Way, H, Shore) && Shore >= 6000.0)
			{
				return true;
			}
		}
		return false;
	}

	/** Which pieces of a straight quay fit at a shore, counted from its middle, and how far out its front stands. */
	struct FQuayRoom
	{
		int First = 0;
		int Last = -1;
		double Front = 0.0;
		int Count() const { return Last - First + 1; }
	};

	/** In pieces of 12 m. */
	int WantedQuay() const { return Input.QuayLength > 0.0 ? static_cast<int>(Limit(Input.QuayLength / 1200.0, 4.0, 44.0)) : static_cast<int>(Limit(2.0 * std::pow(Input.Population / 1000.0, 0.42) + (Input.bPort ? 4.0 : 1.0), 4.0, 44.0)); }

	FQuayRoom MeasureQuay(double X, double Y, const std::vector<FShorePiece>& Walls) const
	{
		FQuayRoom Room;
		double NX = 0.0, NY = 0.0;
		if (!Inland(X, Y, NX, NY))
		{
			return Room;
		}
		const int Wanted = WantedQuay();
		const double Yaw = std::atan2(-NY, -NX);
		const double TX = -std::sin(Yaw), TY = std::cos(Yaw);
		const double SX = std::cos(Yaw), SY = std::sin(Yaw);
		const auto Usable = [&](int Index, double& OutFront)
		{
			const double CX = X + TX * Index * 1200.0, CY = Y + TY * Index * 1200.0;
			if (WayToShore(Walls, { CX, CY }) < 1800.0)
			{
				// A quay stands there already
				return false;
			}
			for (double Out = -6000.0; Out <= 9000.0; Out += 300.0)
			{
				double H = 0.0, Shore = 0.0;
				if (IsKeptFree(CX + SX * Out, CY + SY * Out))
				{
					return false;
				}
				if (Ground.Read(CX + SX * Out, CY + SY * Out, H, Shore) && Shore < -1300.0)
				{
					OutFront = Out;
					double Back = 0.0;
					return Ground.Read(CX + SX * (Out - 5200.0), CY + SY * (Out - 5200.0), Back, Shore) && Back < 750.0 && Shore > 0.0;
				}
			}
			return false;
		};
		double Value = 0.0;
		if (!Usable(0, Value))
		{
			return Room;
		}
		Room.Front = Value;
		Room.Last = 0;
		// The quay is straight, the shore is not. It ends where the shore bends away, instead of reaching out into open water
		constexpr double MostBend = 2000.0;
		double Nearest = Value;
		for (int Step = 1; Step < Wanted; ++Step)
		{
			for (int Side = -1; Side <= 1; Side += 2)
			{
				const int Next = Side < 0 ? Room.First - 1 : Room.Last + 1;
				if (Room.Last - Room.First + 1 < Wanted && Usable(Next, Value) && std::max(Room.Front, Value) - std::min(Nearest, Value) <= MostBend)
				{
					Nearest = std::min(Nearest, Value);
					Room.Front = std::max(Room.Front, Value);
					(Side < 0 ? Room.First : Room.Last) = Next;
				}
			}
		}
		return Room;
	}

	/** The nearest shore may be that of a narrow sandbank. A town with a harbour then goes to the nearest shore with land behind it. */
	void LeaveSpit(double Extent)
	{
		std::vector<FShorePiece> Walls;
		AppendShore(Input.Walls.Lines, Walls);
		if (!HasHarbour() || WayToShore(Walls, { StartX, StartY }) < 3000.0 || HasLandBehind(StartX, StartY))
		{
			return;
		}
		struct FPlace
		{
			double Way;
			double X;
			double Y;
		};
		std::vector<FPlace> Places;
		const double Farthest = 30000.0 + Extent * 0.4;
		for (int Cell = 0; Cell < Ground.CountX * Ground.CountY; ++Cell)
		{
			const double X = Ground.MinX + Cell % Ground.CountX * Ground.Step, Y = Ground.MinY + Cell / Ground.CountX * Ground.Step;
			const double Way = std::hypot(X - StartX, Y - StartY);
			if (Way < Farthest && std::fabs(static_cast<double>(Ground.Shore[static_cast<size_t>(Cell)])) < Ground.Step)
			{
				Places.push_back({ Way, X, Y });
			}
		}
		std::sort(Places.begin(), Places.end(), [](const FPlace& A, const FPlace& B) { return A.Way < B.Way; });
		// The nearest place with room for a good part of the quay, else the one with the most room
		const int Enough = std::min(WantedQuay(), 12);
		int Most = 2;
		for (const FPlace& Place : Places)
		{
			double X = 0.0, Y = 0.0;
			if (!FindShore(Place.X, Place.Y, 0.0, X, Y) || !HasLandBehind(X, Y))
			{
				continue;
			}
			// A real quay wall is as good, BuildHarbour uses it
			const int Count = WayToShore(Walls, { X, Y }) < 3000.0 ? Enough : MeasureQuay(X, Y, Walls).Count();
			if (Count > Most)
			{
				Most = Count;
				StartX = X;
				StartY = Y;
				if (Count >= Enough)
				{
					return;
				}
			}
		}
	}

	/** A straight quay with cranes, containers and sheds. */
	void BuildHarbour()
	{
		if (!HasHarbour())
		{
			return;
		}
		double NX = 0.0, NY = 0.0;
		if (!Inland(StartX, StartY, NX, NY))
		{
			return;
		}
		const bool bLarge = Input.Population > 120000.0 || Input.QuayLength >= LargeQuay;
		const int Wanted = WantedQuay();
		// The front looks to the sea and stands far enough out that no beach lies in front of it
		const double Yaw = std::atan2(-NY, -NX);
		const double TX = -std::sin(Yaw), TY = std::cos(Yaw);
		const double SX = std::cos(Yaw), SY = std::sin(Yaw);
		std::vector<FShorePiece> Walls;
		AppendShore(Input.Walls.Lines, Walls);
		if (WayToShore(Walls, { StartX, StartY }) < 3000.0)
		{
			BuildOnWall(Wanted * 600.0, bLarge);
			return;
		}
		const FQuayRoom Room = MeasureQuay(StartX, StartY, Walls);
		const int First = Room.First, Last = Room.Last;
		const double Front = Room.Front;
		const int Count = Last - First + 1;
		if (Count < 3)
		{
			return;
		}
		HarbourHalf = std::max(std::abs(First), std::abs(Last)) * 1200.0 + 900.0;
		const double Top = 320.0;
		const auto Place = [&](double Along, double Out) { return Frame(StartX + TX * Along + SX * (Front + Out), StartY + TY * Along + SY * (Front + Out), Top, Yaw); };
		for (int Index = First; Index <= Last; ++Index)
		{
			for (int Back = 0; Back < 4; ++Back)
			{
				const FFrame F = Place(Index * 1200.0, -2600.0 * Back);
				double H = 0.0, Shore = 0.0;
				if (Back > 0 && Ground.Read(F.X, F.Y, H, Shore) && H > Top - 30.0)
				{
					break;
				}
				Put(F, "SM_LW_Quay", 0.0, 0.0, 0.0);
			}
		}
		const FFrame Middle = Place((First + Last) * 600.0, -3000.0);
		Take(Middle.X, Middle.Y, Yaw, 3600.0, Count * 600.0 + 200.0);
		DigHarbour((First + Last) * 600.0, Front, Count * 600.0, Yaw);

		// What stands on it. The quay lies deep in the land, so nothing but its front counts as shore
		const FFrame From = Place(First * 1200.0 - 600.0, 0.0), To = Place(Last * 1200.0 + 600.0, 0.0);
		const std::vector<FShorePiece> Edge = { { { From.X, From.Y }, { To.X, To.Y } } };
		const FShoreTest CanBuild = [this, Top](const FQuayPoint& Point)
		{
			double H = 0.0, Shore = 0.0;
			return !IsKeptFree(Point.X, Point.Y) && Ground.Read(Point.X, Point.Y, H, Shore) && H < Top + 260.0;
		};
		PutEquipment(Edge, { { { Edge[0].A, Edge[0].B } } }, CanBuild, bLarge, Top);
		for (int Index = First + 1; Index <= Last; Index += 3)
		{
			const FFrame Berth = Place(Index * 1200.0, 420.0);
			Plan.Boats.push_back({ Input.Style == 4 && Random() < 0.6 ? "SM_LW_Junk" : "SM_LW_FishingBoat", Berth.X, Berth.Y, Yaw + Pi * 0.5 });
		}
		const FFrame Mark = Place(Last * 1200.0 + 2600.0, 3500.0);
		Plan.Boats.push_back({ "SM_LW_Buoy", Mark.X, Mark.Y, 0.0 });
	}

	/** Cranes, sheds, containers and lamps along these lines, see DockLayout.h. Top: height of the paving. */
	void PutEquipment(const std::vector<FShorePiece>& Shore, const std::vector<FShoreLine>& Lines, const FShoreTest& CanBuild, bool bLarge, double Top)
	{
		// The same row of numbers goes on afterwards, however much stands here: another arrangement leaves the houses alone
		const int Before = Counter;
		const FShoreTest IsWater = [this](const FQuayPoint& Point)
		{
			double H = 0.0, ToShore = 0.0;
			return !Ground.Read(Point.X, Point.Y, H, ToShore) || ToShore < 0.0;
		};
		for (const FDockPiece& Piece : FDockPlanner(Shore, CanBuild, bLarge, DockSeed(Input.Seed, Input.Arrangement), Input.Extras, IsWater).Build(Lines))
		{
			FFrame F = Frame(Piece.X, Piece.Y, Top, Piece.Yaw);
			const bool bStack = Piece.Name.rfind("SM_LW_Containers", 0) == 0, bLamp = Piece.Name == "SM_LW_Lamp", bCrane = Piece.Name.rfind("SM_LW_Crane", 0) == 0;
			double H = 0.0, ToShore = 0.0;
			if (!bLamp && !bCrane && Ground.Read(F.X, F.Y, H, ToShore) && H > Top)
			{
				if (bStack)
				{
					// Not on a slope
					continue;
				}
				F.Z = H;
			}
			Put(F, Piece.Name, 0.0, 0.0, 0.0);
			const size_t Part = Plan.Parts.size() - 1;
			if (Piece.Extra >= 0)
			{
				const FDockExtra& Extra = Input.Extras[static_cast<size_t>(Piece.Extra)];
				const FFrame Middle = Moved(F, (Extra.LowX + Extra.HighX) * 0.5, (Extra.LowY + Extra.HighY) * 0.5);
				const double HalfX = (Extra.HighX - Extra.LowX) * 0.5, HalfY = (Extra.HighY - Extra.LowY) * 0.5;
				Remember("Harbour", Part, Middle, HalfX, HalfY, Extra.Height, Extra.Height, 1);
				Take(Middle.X, Middle.Y, F.Yaw, HalfX + 100.0, HalfY + 100.0);
			}
			else if (Piece.Name == "SM_LW_Warehouse")
			{
				Remember("Warehouse", Part, F, 1060.0, 1840.0, 700.0, 1040.0, 1);
				Take(F.X, F.Y, F.Yaw, 1300.0, 1900.0);
			}
			else if (Piece.Name == "SM_LW_Silo")
			{
				Remember("Tower", Part, Moved(F, -415.0, 325.0), 825.0, 1975.0, 4300.0, 4300.0, 1);
				Take(F.X, F.Y, F.Yaw, 1300.0, 2300.0);
			}
			else if (Piece.Name == "SM_LW_Tank")
			{
				Remember("Tower", Part, F, 940.0, 940.0, 1450.0, 1450.0, 1);
				Take(F.X, F.Y, F.Yaw, 1100.0, 1100.0);
			}
		}
		Counter = Before + 1;
	}

	/** The harbour on a quay that stands there already: no wall before it, only what belongs on top. */
	void BuildOnWall(double Reach, bool bLarge)
	{
		if (IsKeptFree(StartX, StartY))
		{
			return;
		}
		// Another harbour or dock on the same wall keeps its place
		Plan.Walls = ShoreAround(Input.Walls.Lines, { StartX, StartY }, Reach, [this](const FQuayPoint& Point) { return !IsKeptFree(Point.X, Point.Y); });
		HarbourHalf = Reach + 900.0;
		const double Top = Input.Walls.Height;
		// Behind the paving the ground lies level as far as the zone of the quay reaches
		const FShoreTest CanBuild = [this, Top](const FQuayPoint& Place)
		{
			double H = 0.0, Shore = 0.0;
			return !IsKeptFree(Place.X, Place.Y) && Ground.Read(Place.X, Place.Y, H, Shore) && H < Top + 60.0 && (Shore < 2600.0 || H > Top - 80.0);
		};
		PutEquipment(Input.Walls.Shore, Plan.Walls, CanBuild, bLarge, Top);
		double Nearest = 1e18;
		FQuayPoint Middle{ StartX, StartY };
		double Yaw = 0.0;
		for (const FShoreLine& Line : Plan.Walls)
		{
			const int Count = static_cast<int>(ShoreLength(Line) / DockSlot);
			for (int Index = 0; Index < Count; ++Index)
			{
				const FQuayPoint A = PlaceOnShore(Line, Index * DockSlot), B = PlaceOnShore(Line, (Index + 1) * DockSlot);
				const FQuayPoint Here{ (A.X + B.X) * 0.5, (A.Y + B.Y) * 0.5 };
				const double Out = std::atan2(A.X - B.X, B.Y - A.Y), C = std::cos(Out), S = std::sin(Out);
				// Paving, containers and the row of sheds, also where none stands right now
				Take(Here.X - C * 3000.0, Here.Y - S * 3000.0, Out, 3600.0, 800.0);
				if (Index % 3 == 1)
				{
					Plan.Boats.push_back({ Input.Style == 4 && Random() < 0.6 ? "SM_LW_Junk" : "SM_LW_FishingBoat", Here.X + C * 420.0, Here.Y + S * 420.0, Out + Pi * 0.5 });
				}
				const double Way = QuayWay(Here, { StartX, StartY });
				if (Way < Nearest)
				{
					Nearest = Way;
					Middle = Here;
					Yaw = Out;
				}
			}
		}
		if (Nearest < 1e18)
		{
			const double C = std::cos(Yaw), S = std::sin(Yaw), DX = Middle.X - StartX, DY = Middle.Y - StartY;
			DigHarbour(DY * C - DX * S, DX * C + DY * S, Reach, Yaw);
		}
	}

	/** The water before the quay, and from there the shortest good way to the edge of the ground around the town. Asks only for the distance to the shore: the depth changes as soon as this is dug. */
	void DigHarbour(double Along, double Front, double HalfQuay, double Yaw)
	{
		Plan.HarbourDepth = Input.HarbourDepth;
		if (Input.HarbourDepth <= 0.0)
		{
			return;
		}
		const double SX = std::cos(Yaw), SY = std::sin(Yaw);
		// Room to come alongside, a little below the quay as well so its foot stands in deep water
		const double Out = std::max(8000.0, Input.ShipHalfWidth * 8.0);
		constexpr double Below = 1000.0;
		const double MiddleX = StartX - SY * Along + SX * (Front + (Out - Below) * 0.5), MiddleY = StartY + SX * Along + SY * (Front + (Out - Below) * 0.5);
		Plan.Basins.push_back({ MiddleX, MiddleY, Yaw, (Out + Below) * 0.5, std::max(HalfQuay, Input.ShipHalfLength) + BerthShift(HalfQuay, Input.ShipHalfLength) + 1500.0 });

		// Where a ship fits, and how much a cell costs: narrow places are avoided
		const int Count = Ground.CountX * Ground.CountY;
		const double Clear = Input.ShipHalfWidth + 500.0;
		const double Deep = DeepFromShore(Input.HarbourDepth);
		const auto ShoreAt = [this](int Cell) { return static_cast<double>(Ground.Shore[static_cast<size_t>(Cell)]); };
		const auto PlaceOf = [this](int Cell) { return FFreeArea{ Ground.MinX + Cell % Ground.CountX * Ground.Step, Ground.MinY + Cell / Ground.CountX * Ground.Step, 0.0 }; };
		int First = -1;
		for (double Way = Out * 0.5; Way <= 30000.0 && First < 0; Way += Ground.Step)
		{
			const int IX = static_cast<int>(std::lround((StartX - SY * Along + SX * (Front + Way) - Ground.MinX) / Ground.Step));
			const int IY = static_cast<int>(std::lround((StartY + SX * Along + SY * (Front + Way) - Ground.MinY) / Ground.Step));
			if (IX < 0 || IY < 0 || IX >= Ground.CountX || IY >= Ground.CountY)
			{
				return;
			}
			First = ShoreAt(IY * Ground.CountX + IX) < -Clear ? IY * Ground.CountX + IX : -1;
		}
		if (First < 0)
		{
			return;
		}
		std::vector<double> Cost(static_cast<size_t>(Count), 1.0e18);
		std::vector<int> From(static_cast<size_t>(Count), -1);
		using FStep = std::pair<double, int>;
		std::priority_queue<FStep, std::vector<FStep>, std::greater<FStep>> Open;
		Cost[static_cast<size_t>(First)] = 0.0;
		Open.push({ 0.0, First });
		int Last = -1;
		while (!Open.empty() && Last < 0)
		{
			const auto [Paid, Cell] = Open.top();
			Open.pop();
			if (Paid > Cost[static_cast<size_t>(Cell)])
			{
				continue;
			}
			const int IX = Cell % Ground.CountX, IY = Cell / Ground.CountX;
			if (IX == 0 || IY == 0 || IX == Ground.CountX - 1 || IY == Ground.CountY - 1)
			{
				Last = Cell;
				break;
			}
			for (int Turn = 0; Turn < 9; ++Turn)
			{
				const int Next = Cell + Turn % 3 - 1 + (Turn / 3 - 1) * Ground.CountX;
				const double Off = -ShoreAt(Next);
				if (Turn == 4 || Off <= Clear)
				{
					continue;
				}
				const double Price = Paid + (Turn % 2 ? 1.0 : 1.4142) * (1.0 + 6.0 * std::max(1.0 - Off / Deep, 0.0));
				if (Price < Cost[static_cast<size_t>(Next)])
				{
					Cost[static_cast<size_t>(Next)] = Price;
					From[static_cast<size_t>(Next)] = Cell;
					Open.push({ Price, Next });
				}
			}
		}
		if (Last < 0)
		{
			// A lake or a map that ends here. The quay is deep in any case
			return;
		}
		std::vector<int> Way;
		for (int Cell = Last; Cell >= 0; Cell = From[static_cast<size_t>(Cell)])
		{
			Way.push_back(Cell);
		}
		std::reverse(Way.begin(), Way.end());
		// Straight pieces that stay near the way
		const double HalfWidth = std::max(3000.0, Input.ShipHalfWidth * 3.0);
		for (size_t Begin = 0; Begin + 1 < Way.size();)
		{
			const FFreeArea A = PlaceOf(Way[Begin]);
			size_t End = Begin + 1;
			for (size_t Try = Begin + 2; Try < Way.size(); ++Try)
			{
				const FFreeArea B = PlaceOf(Way[Try]);
				const double Length = std::hypot(B.X - A.X, B.Y - A.Y);
				bool bNear = Length > 0.0;
				for (size_t Between = Begin + 1; Between < Try && bNear; ++Between)
				{
					const FFreeArea P = PlaceOf(Way[Between]);
					bNear = std::fabs((P.X - A.X) * (B.Y - A.Y) - (P.Y - A.Y) * (B.X - A.X)) / Length < HalfWidth * 0.35;
				}
				if (!bNear)
				{
					break;
				}
				End = Try;
			}
			// Only where the sea is not deep anyway
			size_t Shallow = End + 1, ShallowEnd = Begin;
			for (size_t At = Begin; At <= End; ++At)
			{
				if (-ShoreAt(Way[At]) < Deep + HalfWidth)
				{
					Shallow = std::min(Shallow, At);
					ShallowEnd = At;
				}
			}
			if (Shallow < ShallowEnd)
			{
				const FFreeArea C = PlaceOf(Way[Shallow]), D = PlaceOf(Way[ShallowEnd]);
				Plan.Basins.push_back({ (C.X + D.X) * 0.5, (C.Y + D.Y) * 0.5, std::atan2(D.Y - C.Y, D.X - C.X), std::hypot(D.X - C.X, D.Y - C.Y) * 0.5 + HalfWidth, HalfWidth });
			}
			Begin = End;
		}
	}

	/** Lamps, piers and boats along the water. */
	void BuildShoreline(double Extent)
	{
		const char* Boat = Input.Style == 4 ? "SM_LW_Junk" : "SM_LW_FishingBoat";
		int Piers = 0;
		for (int Side = -1; Side <= 1; Side += 2)
		{
			for (double Along = HarbourHalf + 1500.0; Along < Extent * 0.8; Along += 2400.0)
			{
				double X = 0.0, Y = 0.0, NX = 0.0, NY = 0.0, H = 0.0, Shore = 0.0;
				if (!Inland(StartX, StartY, NX, NY))
				{
					return;
				}
				if (FindShore(StartX - NY * Along * Side, StartY + NX * Along * Side, 1750.0, X, Y) && Inland(X, Y, NX, NY) && Ground.Read(X, Y, H, Shore) && H > 60.0 && H < 1500.0 && !IsKeptFree(X, Y))
				{
					Put(Frame(X, Y, H, std::atan2(-NY, -NX)), "SM_LW_Lamp", 0.0, 0.0, 0.0);
				}
				if (Piers < 5 && Random() < (Input.Population < 20000.0 ? 0.4 : 0.15) && FindShore(X, Y, 100.0, X, Y) && Inland(X, Y, NX, NY))
				{
					double End = 0.0;
					if (!Ground.Read(X + NX * 900.0, Y + NY * 900.0, End, Shore) || End > 420.0 || IsKeptFree(X, Y) || IsKeptFree(X - NX * 4800.0, Y - NY * 4800.0))
					{
						continue;
					}
					++Piers;
					const FFrame F = Frame(X, Y, 170.0, std::atan2(-NY, -NX));
					const int Pieces = 4 + static_cast<int>(Random() * 5.0);
					for (int Index = -1; Index < Pieces; ++Index)
					{
						Put(F, "SM_LW_Pier", Index * 600.0, 0.0, 0.0);
					}
					for (int Index = 0; Index < 3; ++Index)
					{
						const double Out = (Pieces - 1.2 - Index * 1.7) * 600.0, Across = (Index % 2 ? -1.0 : 1.0) * 430.0;
						if (Out > 900.0 && Random() < 0.8)
						{
							const double C = std::cos(F.Yaw), S = std::sin(F.Yaw);
							Plan.Boats.push_back({ Random() < 0.5 ? Boat : "SM_LW_Yacht", F.X + Out * C - Across * S, F.Y + Out * S + Across * C, F.Yaw + (Random() < 0.5 ? 0.0 : Pi) });
						}
					}
				}
			}
		}
	}
};

// Plants

struct FPlantKind
{
	const char* Mesh;
	double Weight;
	double MinScale;
	double MaxScale;
};

/** The plants of a biome in three groups. */
struct FPlantMix
{
	std::vector<FPlantKind> Trees;
	std::vector<FPlantKind> Bushes;
	std::vector<FPlantKind> Ground;
	/** Stands for many trees far away. */
	const char* Far = "SM_LW_ForestLeaf_A";
	/** How much forest there is where the land allows it. */
	double Forest = 0.7;
	/** Single trees on open land. */
	double Open = 0.05;
	/** No trees above this height in m. */
	double TreeLine = 1800.0;
};

inline FPlantMix PlantsOf(EBiome Biome)
{
	switch (Biome)
	{
	case EBiome::Polar:
		return { {}, {}, { { "SM_LW_Rock_A", 1.0, 0.5, 1.6 } }, "", 0.0, 0.0, 0.0 };
	case EBiome::Tundra:
		return { { { "SM_LW_Birch_A", 1.0, 0.35, 0.6 } }, { { "SM_LW_Bush_B", 1.0, 0.3, 0.6 } }, { { "SM_LW_Grass_A", 1.0, 0.6, 1.0 } }, "SM_LW_ForestConifer_A", 0.15, 0.02, 250.0 };
	case EBiome::Boreal:
		return { { { "SM_LW_Spruce_A", 5.0, 0.7, 1.25 }, { "SM_LW_Spruce_B", 4.0, 0.7, 1.2 }, { "SM_LW_Pine_A", 2.5, 0.8, 1.2 }, { "SM_LW_Birch_A", 1.6, 0.7, 1.1 } }, { { "SM_LW_Bush_B", 1.0, 0.6, 1.1 } }, { { "SM_LW_Grass_A", 1.0, 0.7, 1.2 } }, "SM_LW_ForestConifer_A", 0.95, 0.12, 900.0 };
	case EBiome::Atlantic:
		return { { { "SM_LW_Oak_A", 3.0, 0.65, 1.05 }, { "SM_LW_Oak_B", 2.5, 0.65, 1.05 }, { "SM_LW_Beech_A", 2.0, 0.7, 1.0 }, { "SM_LW_Pine_A", 1.2, 0.8, 1.1 }, { "SM_LW_Birch_A", 1.0, 0.7, 1.0 } }, { { "SM_LW_Gorse_A", 3.0, 0.7, 1.3 }, { "SM_LW_Bush_A", 2.0, 0.6, 1.1 } }, { { "SM_LW_Grass_A", 1.0, 0.8, 1.3 } }, "SM_LW_ForestLeaf_A", 0.5, 0.05, 500.0 };
	case EBiome::Temperate:
		return { { { "SM_LW_Beech_A", 4.0, 0.7, 1.1 }, { "SM_LW_Oak_A", 3.0, 0.7, 1.1 }, { "SM_LW_Oak_B", 2.5, 0.7, 1.1 }, { "SM_LW_Birch_A", 1.6, 0.7, 1.1 }, { "SM_LW_Pine_A", 1.6, 0.8, 1.2 }, { "SM_LW_Spruce_A", 1.2, 0.7, 1.1 }, { "SM_LW_Maple_A", 0.7, 0.7, 1.0 } }, { { "SM_LW_Bush_A", 2.0, 0.7, 1.2 }, { "SM_LW_Bush_B", 1.5, 0.7, 1.2 } }, { { "SM_LW_Grass_A", 1.0, 0.8, 1.3 } }, "SM_LW_ForestLeaf_A", 0.8, 0.08, 1600.0 };
	case EBiome::Mediterranean:
		return { { { "SM_LW_StonePine_A", 3.0, 0.75, 1.2 }, { "SM_LW_Olive_A", 3.5, 0.8, 1.25 }, { "SM_LW_Cypress_A", 1.8, 0.7, 1.15 }, { "SM_LW_Pine_A", 2.0, 0.7, 1.0 } }, { { "SM_LW_Bush_B", 3.0, 0.7, 1.3 }, { "SM_LW_Gorse_A", 1.2, 0.6, 1.0 } }, { { "SM_LW_Grass_A", 1.0, 0.6, 1.0 } }, "SM_LW_ForestLeaf_A", 0.55, 0.14, 1700.0 };
	case EBiome::Desert:
		return { { { "SM_LW_DatePalm_A", 3.0, 0.7, 1.1 }, { "SM_LW_Acacia_A", 1.0, 0.5, 0.8 } }, { { "SM_LW_Bush_B", 1.0, 0.3, 0.6 } }, { { "SM_LW_Rock_B", 1.0, 0.4, 1.1 } }, "", 0.05, 0.006, 900.0 };
	case EBiome::Savanna:
		return { { { "SM_LW_Acacia_A", 5.0, 0.7, 1.25 }, { "SM_LW_Jungle_A", 0.8, 0.5, 0.8 }, { "SM_LW_CoconutPalm_A", 0.6, 0.7, 1.0 } }, { { "SM_LW_Bush_B", 2.0, 0.5, 1.0 } }, { { "SM_LW_Grass_A", 1.0, 0.9, 1.5 } }, "SM_LW_ForestLeaf_A", 0.4, 0.09, 1800.0 };
	case EBiome::Rainforest:
		return { { { "SM_LW_Jungle_A", 4.0, 0.75, 1.25 }, { "SM_LW_Jungle_B", 4.0, 0.75, 1.25 }, { "SM_LW_CoconutPalm_A", 1.6, 0.8, 1.15 }, { "SM_LW_CoconutPalm_B", 1.4, 0.8, 1.15 }, { "SM_LW_Bamboo_A", 0.9, 0.8, 1.1 } }, { { "SM_LW_Bush_A", 3.0, 0.8, 1.6 } }, { { "SM_LW_Grass_A", 1.0, 0.9, 1.4 } }, "SM_LW_ForestLeaf_A", 1.0, 0.25, 2600.0 };
	case EBiome::Atoll:
		return { { { "SM_LW_CoconutPalm_A", 5.0, 0.75, 1.15 }, { "SM_LW_CoconutPalm_B", 5.0, 0.75, 1.15 }, { "SM_LW_Jungle_B", 0.8, 0.45, 0.7 } }, { { "SM_LW_Bush_A", 2.0, 0.6, 1.2 } }, { { "SM_LW_Grass_A", 1.0, 0.7, 1.1 } }, "SM_LW_ForestPalm_A", 0.8, 0.16, 1500.0 };
	case EBiome::EastAsia:
		return { { { "SM_LW_PadPine_A", 3.5, 0.8, 1.25 }, { "SM_LW_Maple_A", 2.2, 0.7, 1.1 }, { "SM_LW_Bamboo_A", 1.6, 0.8, 1.15 }, { "SM_LW_Beech_A", 2.0, 0.6, 0.95 }, { "SM_LW_Spruce_B", 1.6, 0.7, 1.1 } }, { { "SM_LW_Bush_A", 2.0, 0.6, 1.1 } }, { { "SM_LW_Grass_A", 1.0, 0.7, 1.1 } }, "SM_LW_ForestLeaf_A", 0.9, 0.1, 2000.0 };
	default:
		return { { { "SM_LW_Birch_A", 2.0, 0.6, 0.9 }, { "SM_LW_Oak_B", 1.0, 0.5, 0.8 } }, { { "SM_LW_Bush_B", 2.0, 0.5, 1.0 } }, { { "SM_LW_Grass_A", 1.0, 0.8, 1.4 } }, "SM_LW_ForestLeaf_A", 0.15, 0.02, 1500.0 };
	}
}

/** One corner of a piece of land. Lengths in cm, relative to the corner of the piece. */
struct FLandPoint
{
	float X, Y, Z;
	float NormalZ;
	/** 0 to 1 */
	float Snow, Forest, Rock;
	/** m, below 0 at sea */
	float Shore;
};

struct FPlant
{
	int Mesh = 0;
	float X = 0.f, Y = 0.f, Z = 0.f;
	float Yaw = 0.f, Scale = 1.f;
};

enum class EPlantTier : int
{
	Near,
	Middle,
	Far
};

struct FScatterInput
{
	std::vector<FLandPoint> Points;
	std::vector<int> Triangles;
	/** World position of the corner, and the shift that brings it back to the first world of a ring, so a forest stands the same after sailing around the earth. */
	double CornerX = 0.0;
	double CornerY = 0.0;
	double WorldWidth = 0.0;
	EBiome Biome = EBiome::Temperate;
	EPlantTier Tier = EPlantTier::Near;
	double Density = 1.0;
	/** How much of the land is forest: 0 none, 1 as in nature, 2 nearly everything. */
	double Forest = 1.0;
	/** Times the size of trees. */
	double Size = 1.0;
	bool bGrass = false;
	/** Cells of 5 m that belong to towns. */
	std::function<bool(double, double)> IsTaken;
};

struct FScatterResult
{
	std::vector<std::string> Meshes;
	std::vector<FPlant> Plants;
};

/** Plants on a piece of land. Every place has its fixed random number, so finer land gets the same trees at its own height. */
inline FScatterResult ScatterPlants(const FScatterInput& In)
{
	FScatterResult Out;
	const FPlantMix Plants = PlantsOf(In.Biome);
	std::unordered_map<std::string, int> Known;
	const auto MeshIndex = [&](const char* Name)
	{
		const auto Found = Known.find(Name);
		if (Found != Known.end())
		{
			return Found->second;
		}
		const int Index = static_cast<int>(Out.Meshes.size());
		Out.Meshes.emplace_back(Name);
		Known.emplace(Name, Index);
		return Index;
	};
	const auto Pick = [](const std::vector<FPlantKind>& List, double R) -> const FPlantKind*
	{
		double Sum = 0.0;
		for (const FPlantKind& Kind : List)
		{
			Sum += Kind.Weight;
		}
		for (const FPlantKind& Kind : List)
		{
			R -= Kind.Weight / Sum;
			if (R <= 0.0)
			{
				return &Kind;
			}
		}
		return List.empty() ? nullptr : &List.back();
	};

	struct FLayer { double Cell; int Kind; uint32_t Seed; };
	std::vector<FLayer> Layers;
	const double Root = 1.0 / std::sqrt(Limit(In.Density, 0.1, 4.0));
	if (In.Tier == EPlantTier::Near)
	{
		Layers.push_back({ 720.0 * Root, 0, 11 });
		Layers.push_back({ 900.0 * Root, 1, 12 });
		if (In.bGrass)
		{
			Layers.push_back({ 330.0 * Root, 2, 13 });
		}
	}
	else if (In.Tier == EPlantTier::Middle)
	{
		Layers.push_back({ 1050.0 * Root, 0, 21 });
	}
	else
	{
		Layers.push_back({ 4200.0 * Root, 3, 31 });
	}

	// The random numbers belong to the first world of the ring
	const double RingY = In.WorldWidth > 0.0 ? Wrap(In.CornerY + In.WorldWidth * 0.5, In.WorldWidth) - In.WorldWidth * 0.5 : In.CornerY;
	for (const FLayer& Layer : Layers)
	{
		const std::vector<FPlantKind>& List = Layer.Kind == 1 ? Plants.Bushes : Layer.Kind == 2 ? Plants.Ground : Plants.Trees;
		if (List.empty() || (Layer.Kind == 3 && !*Plants.Far))
		{
			continue;
		}
		for (size_t T = 0; T + 2 < In.Triangles.size(); T += 3)
		{
			const FLandPoint& A = In.Points[In.Triangles[T]];
			const FLandPoint& B = In.Points[In.Triangles[T + 1]];
			const FLandPoint& C = In.Points[In.Triangles[T + 2]];
			if (std::max(A.Shore, std::max(B.Shore, C.Shore)) < 4.f)
			{
				continue;
			}
			const double Area = (static_cast<double>(B.X) - A.X) * (C.Y - A.Y) - (static_cast<double>(C.X) - A.X) * (B.Y - A.Y);
			if (std::fabs(Area) < 1.0)
			{
				continue;
			}
			const double LowX = std::min(A.X, std::min(B.X, C.X)) + In.CornerX, HighX = std::max(A.X, std::max(B.X, C.X)) + In.CornerX;
			const double LowY = std::min(A.Y, std::min(B.Y, C.Y)) + RingY, HighY = std::max(A.Y, std::max(B.Y, C.Y)) + RingY;
			const int64_t X0 = static_cast<int64_t>(std::floor(LowX / Layer.Cell)) - 1, X1 = static_cast<int64_t>(std::floor(HighX / Layer.Cell)) + 1;
			const int64_t Y0 = static_cast<int64_t>(std::floor(LowY / Layer.Cell)) - 1, Y1 = static_cast<int64_t>(std::floor(HighY / Layer.Cell)) + 1;
			for (int64_t IX = X0; IX <= X1; ++IX)
			{
				for (int64_t IY = Y0; IY <= Y1; ++IY)
				{
					const double PX = (IX + 0.08 + 0.84 * Hash01(IX, IY, Layer.Seed)) * Layer.Cell - In.CornerX;
					const double PY = (IY + 0.08 + 0.84 * Hash01(IX, IY, Layer.Seed + 1)) * Layer.Cell - RingY;
					const double U = ((PX - A.X) * (C.Y - A.Y) - (static_cast<double>(C.X) - A.X) * (PY - A.Y)) / Area;
					const double V = ((static_cast<double>(B.X) - A.X) * (PY - A.Y) - (PX - A.X) * (B.Y - A.Y)) / Area;
					if (U < 0.0 || V < 0.0 || U + V >= 1.0)
					{
						continue;
					}
					const double W = 1.0 - U - V;
					const auto Blend = [&](float FLandPoint::* Member) { return A.*Member * W + B.*Member * U + C.*Member * V; };
					const double Shore = Blend(&FLandPoint::Shore), Up = Blend(&FLandPoint::NormalZ), Snow = Blend(&FLandPoint::Snow);
					const double Forest = Blend(&FLandPoint::Forest), Rock = Blend(&FLandPoint::Rock), Z = Blend(&FLandPoint::Z);
					const double Slope = 1.0 - Smooth(0.86, 0.68, Up);
					const double Dry = Smooth(9.0, 26.0, Shore) * Smooth(110.0, 260.0, Z);
					// Groves and clearings
					const double Grove = 0.5 + 0.5 * Noise((PX + In.CornerX) / 21000.0, (PY + RingY) / 21000.0, 0.0, 77);
					const double R = Hash01(IX, IY, Layer.Seed + 2);
					double Chance = 0.0;
					if (Layer.Kind == 0 || Layer.Kind == 3)
					{
						const double Closed = Smooth(0.2, 0.55, Forest + (Grove - 0.5) * 0.7 + std::max(In.Forest - 1.0, 0.0) * 0.4) * Plants.Forest;
						Chance = std::max(Closed, Plants.Open * Smooth(0.35, 0.7, Grove) * (Layer.Kind == 3 ? 0.3 : 1.0));
						// Palms grow down to the beach
						if (In.Biome == EBiome::Atoll || In.Biome == EBiome::Rainforest)
						{
							Chance = std::max(Chance, 0.4 * Smooth(140.0, 30.0, Shore));
						}
						Chance *= (1.0 - Smooth(Plants.TreeLine * 0.75, Plants.TreeLine, Z / 100.0)) * (1.0 - Snow * 0.6) * Limit(In.Forest);
					}
					else if (Layer.Kind == 1)
					{
						Chance = 0.12 + 0.4 * Smooth(0.3, 0.75, Grove);
					}
					else
					{
						Chance = 0.62;
					}
					Chance *= Dry * Slope * (1.0 - Rock * (Layer.Kind == 2 && (In.Biome == EBiome::Desert || In.Biome == EBiome::Polar) ? 0.0 : 0.85));
					if (R >= Chance)
					{
						continue;
					}
					if (In.IsTaken && In.IsTaken(PX + In.CornerX, PY + In.CornerY))
					{
						continue;
					}
					FPlant Plant;
					const double Size = Hash01(IX, IY, Layer.Seed + 3);
					if (Layer.Kind == 3)
					{
						Plant.Mesh = MeshIndex(Plants.Far);
						Plant.Scale = static_cast<float>(Mix(0.8, 1.25, Size) * Root * In.Size);
					}
					else
					{
						const FPlantKind* Kind = Pick(List, Wrap(Hash01(IX, IY, Layer.Seed + 4) * 0.55 + Grove * 0.6, 1.0));
						if (!Kind)
						{
							continue;
						}
						Plant.Mesh = MeshIndex(Kind->Mesh);
						// Lower towards the sea, where the wind blows
						Plant.Scale = static_cast<float>(Mix(Kind->MinScale, Kind->MaxScale, Size) * Mix(0.72, 1.0, Smooth(20.0, 160.0, Shore)) * (Layer.Kind == 0 ? In.Size : 1.0));
					}
					Plant.X = static_cast<float>(PX);
					Plant.Y = static_cast<float>(PY);
					Plant.Z = static_cast<float>(Z - 12.0);
					Plant.Yaw = static_cast<float>(Hash01(IX, IY, Layer.Seed + 5) * TwoPi);
					Out.Plants.push_back(Plant);
				}
			}
		}
	}
	return Out;
}

/**
 * A place at the quay of a town for a ship of this size: alongside, a little off the wall, as near as possible to X, Y and
 * with the bow to the side it points to already. IsWater says whether the hull floats at a place. A ship longer than the quay
 * may meet the shore beside it: then it lies a little further along or further off.
 */
inline bool FindBerth(const FTownPlan& Plan, double X, double Y, double Heading, double HalfLength, double HalfWidth, const std::function<bool(double, double)>& IsWater, double& OutX, double& OutY, double& OutYaw)
{
	constexpr double HalfPart = 600.0;
	constexpr double Gap = 150.0;
	const auto Quay = std::find(Plan.Names.begin(), Plan.Names.end(), "SM_LW_Quay");
	if (Quay == Plan.Names.end())
	{
		return false;
	}
	const int Name = static_cast<int>(Quay - Plan.Names.begin());
	// All parts of the quay look to the sea in the same direction. The front row counts
	double SeaX = 0.0, SeaY = 0.0, Yaw = 0.0, Front = -1e18, First = 1e18, Last = -1e18;
	const auto Out = [&](const FPart& Part) { return Part.X * SeaX + Part.Y * SeaY; };
	for (const FPart& Part : Plan.Parts)
	{
		if (Part.Name == Name)
		{
			Yaw = Part.Yaw;
			SeaX = std::cos(Yaw);
			SeaY = std::sin(Yaw);
			break;
		}
	}
	for (const FPart& Part : Plan.Parts)
	{
		Front = Part.Name == Name ? std::max(Front, Out(Part)) : Front;
	}
	const double WallX = -SeaY, WallY = SeaX;
	for (const FPart& Part : Plan.Parts)
	{
		if (Part.Name == Name && Out(Part) > Front - 100.0)
		{
			First = std::min(First, Part.X * WallX + Part.Y * WallY - HalfPart);
			Last = std::max(Last, Part.X * WallX + Part.Y * WallY + HalfPart);
		}
	}
	const double Middle = (First + Last) * 0.5;
	const double Room = std::max((Last - First) * 0.5 - HalfLength, 0.0);
	const double Beyond = BerthShift((Last - First) * 0.5, HalfLength);
	const double Wanted = std::clamp(X * WallX + Y * WallY, Middle - Room, Middle + Room);
	OutYaw = std::cos(Heading) * WallX + std::sin(Heading) * WallY >= 0.0 ? std::atan2(WallY, WallX) : std::atan2(-WallY, -WallX);
	const double Reach = Room + Beyond;
	const double Shift = Beyond > 0.0 ? 300.0 : HalfPart;
	for (double Further = 0.0; Further <= (Beyond > 0.0 ? 1200.0 : 0.0); Further += 300.0)
	{
		const double Off = Front + Gap + HalfWidth + Further;
		for (double Step = 0.0; Step < Reach * 2.0 + Shift; Step += Shift)
		{
			for (const double Along : { std::min(Wanted + Step, Middle + Reach), std::max(Wanted - Step, Middle - Reach) })
			{
				bool bFree = true;
				for (int Part = -4; Part <= 4 && bFree; ++Part)
				{
					for (const double Side : { -HalfWidth, HalfWidth })
					{
						const double A = Along + HalfLength * Part / 4.0, B = Off + Side;
						bFree = bFree && IsWater(WallX * A + SeaX * B, WallY * A + SeaY * B);
					}
				}
				if (bFree)
				{
					OutX = WallX * Along + SeaX * Off;
					OutY = WallY * Along + SeaY * Off;
					return true;
				}
			}
		}
	}
	return false;
}

/** The straight stretches of a shore line, each as a plan with nothing but its wall: FindBerth looks for a place there. */
inline std::vector<FTownPlan> DockBerths(const FShoreLine& Line)
{
	std::vector<FTownPlan> Out;
	const int Count = static_cast<int>(ShoreLength(Line) / DockSlot);
	FTownPlan Plan;
	const auto Close = [&]()
	{
		if (Plan.Parts.size() >= 3)
		{
			Plan.Names = { "SM_LW_Quay" };
			Out.push_back(Plan);
		}
		Plan = FTownPlan();
	};
	for (int Index = 0; Index < Count; ++Index)
	{
		const FQuayPoint A = PlaceOnShore(Line, Index * DockSlot), B = PlaceOnShore(Line, (Index + 1) * DockSlot);
		FPart Part;
		Part.X = (A.X + B.X) * 0.5;
		Part.Y = (A.Y + B.Y) * 0.5;
		Part.Yaw = std::atan2(A.X - B.X, B.Y - A.Y);
		if (!Plan.Parts.empty())
		{
			const FPart& First = Plan.Parts.front();
			const double Off = (Part.X - First.X) * std::cos(First.Yaw) + (Part.Y - First.Y) * std::sin(First.Yaw);
			if (std::cos(Part.Yaw - First.Yaw) < 0.996 || std::fabs(Off) > 90.0)
			{
				Close();
			}
		}
		Plan.Parts.push_back(Part);
	}
	Close();
	return Out;
}
}
