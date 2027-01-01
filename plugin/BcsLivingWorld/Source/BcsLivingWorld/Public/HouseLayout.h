// Where every part of a house goes. Plain C++ without engine types. The Blender add-on builds its preview with the same rules
// (blender/bcs_building_kit/layout.py), scripts/test/building-kit.test.mjs compares both.
#pragma once

#include "LivingMath.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace BcsLiving
{
/** The parts of a house in the order of blender/bcs_building_kit/rules.json. */
enum class ESlot : int
{
	Wall,
	Window,
	WindowB,
	Door,
	Shop,
	GroundWall,
	GroundWindow,
	GroundWindowB,
	GroundCorner,
	TopWall,
	TopWindow,
	TopWindowB,
	TopCorner,
	Corner,
	Foot,
	Roof2,
	Roof3,
	Roof4,
	RoofEnd2,
	RoofEnd3,
	RoofEnd4,
	// The same for a side without a neighbour, its roof reaches beyond the wall
	RoofEndOpen2,
	RoofEndOpen3,
	RoofEndOpen4,
	Flat,
	Edge,
	Top,
	// The parts of a quay, see QuayLayout.h
	QuayWall,
	QuayWallB,
	QuayCorner,
	QuayDeck,
	QuayTop,
	// Whole structures of the map, each one stands in for the built-in model of the same name
	Quay,
	Pier,
	CraneBig,
	CraneSmall,
	Containers,
	Warehouse,
	Tank,
	Silo,
	Lamp,
	LandmarkNorth,
	LandmarkBritish,
	LandmarkMed,
	LandmarkNordic,
	LandmarkAsia,
	LandmarkOrient,
	LandmarkTropic,
	LandmarkAmerica,
	TowerGlass,
	TowerGlassTop,
	TowerOffice,
	TowerOfficeTop,
	TowerFlats,
	TowerFlatsTop,
	FishingBoat,
	Yacht,
	Junk,
	Buoy,
	// Stands in for nothing: more things for the quay of a harbour, as many as the kit likes
	HarbourExtra,
	Count
};
constexpr int SlotCount = static_cast<int>(ESlot::Count);

inline const char* SlotName(ESlot Slot)
{
	static const char* const Names[] = { "Wall", "Window", "WindowB", "Door", "Shop", "GroundWall", "GroundWindow", "GroundWindowB", "GroundCorner", "TopWall", "TopWindow", "TopWindowB", "TopCorner", "Corner", "Foot", "Roof2", "Roof3", "Roof4", "RoofEnd2", "RoofEnd3", "RoofEnd4", "RoofEndOpen2", "RoofEndOpen3", "RoofEndOpen4", "Flat", "Edge", "Top", "QuayWall", "QuayWallB", "QuayCorner", "QuayDeck", "QuayTop",
		"Quay", "Pier", "CraneBig", "CraneSmall", "Containers", "Warehouse", "Tank", "Silo", "Lamp", "LandmarkNorth", "LandmarkBritish", "LandmarkMed", "LandmarkNordic", "LandmarkAsia", "LandmarkOrient", "LandmarkTropic", "LandmarkAmerica", "TowerGlass", "TowerGlassTop", "TowerOffice", "TowerOfficeTop", "TowerFlats", "TowerFlatsTop", "FishingBoat", "Yacht", "Junk", "Buoy", "HarbourExtra" };
	return Names[std::clamp(static_cast<int>(Slot), 0, SlotCount - 1)];
}

/** What a house is for. */
enum class EHouseKind : int
{
	Home,
	Shop,
	Warehouse,
	Flats,
	/** From here on a kit is only used if it names the kind: a house in the style of its region is no factory. */
	Factory,
	Hall,
	Count
};

/** Own modules that belong together, e.g. from Blender. Lengths in cm. */
struct FKitRules
{
	std::string Name;
	/** Width of a module along the wall, also the depth of the roof per module. */
	double Width = 300.0;
	/** Height of a floor. */
	double Height = 300.0;
	bool bFlat = false;
	/** Surface that covers most of its walls and of its roofs, so that its houses look the same from far away. -1: unknown or an own material. */
	int WallKind = -1;
	int RoofKind = -1;
	/** How many of the houses it fits are built from it, 0 to 1. */
	double Share = 1.0;
	/** One bit per style and per kind. */
	unsigned Styles = ~0u;
	unsigned Kinds = ~0u;
	int MinWide = 2, MaxWide = 5;
	int MinDeep = 2, MaxDeep = 4;
	int MinFloors = 1, MaxFloors = 4;
	/** Times the overhang that the modules RoofEndOpen have. */
	double Verge = 1.0;
	/** In a closed row every house stands this much further ahead than the one on its left as seen from the house, in cm. 0: in one line. */
	double RowStep = 0.0;
	/** After so many houses the row begins again. */
	int RowStepHouses = 5;
	/** The names of the modules for every slot, e.g. Window_A and Window_B. */
	std::array<std::vector<std::string>, SlotCount> Modules;

	bool Has(ESlot Slot) const { return !Modules[static_cast<size_t>(Slot)].empty(); }
};

/** The slots that stand in when a kit has no module for one, the best first. Empty: nothing is put there. */
inline const std::vector<ESlot>& StandIns(ESlot Slot)
{
	using enum ESlot;
	static const std::vector<ESlot> None, ForShop{ GroundWindow, Window }, ForWindow{ Window }, ForWall{ Wall }, ForCorner{ Corner }, ForGroundB{ GroundWindow, WindowB, Window }, ForTopB{ TopWindow, WindowB, Window }, ForQuay{ QuayWall }, ForEnd2{ RoofEnd2 }, ForEnd3{ RoofEnd3 }, ForEnd4{ RoofEnd4 };
	switch (Slot)
	{
	case Shop: return ForShop;
	case WindowB:
	case GroundWindow:
	case TopWindow: return ForWindow;
	case GroundWall:
	case TopWall: return ForWall;
	case GroundWindowB: return ForGroundB;
	case TopWindowB: return ForTopB;
	case GroundCorner:
	case TopCorner: return ForCorner;
	case RoofEndOpen2: return ForEnd2;
	case RoofEndOpen3: return ForEnd3;
	case RoofEndOpen4: return ForEnd4;
	case QuayWallB: return ForQuay;
	default: return None;
	}
}

/** The built-in parts have no floors of their own, everything else. */
inline ESlot BuiltInSlot(ESlot Slot)
{
	switch (Slot)
	{
	case ESlot::GroundWall:
	case ESlot::TopWall: return ESlot::Wall;
	case ESlot::GroundWindow:
	case ESlot::TopWindow: return ESlot::Window;
	case ESlot::GroundWindowB:
	case ESlot::TopWindowB: return ESlot::WindowB;
	case ESlot::GroundCorner:
	case ESlot::TopCorner: return ESlot::Corner;
	default: return Slot;
	}
}

/** The module for a floor. A house with only one floor has a ground floor and no top floor. */
inline ESlot FloorSlot(ESlot Slot, int Floor, int Floors)
{
	if (Floor > 0 && Floor < Floors - 1)
	{
		return Slot;
	}
	switch (Slot)
	{
	case ESlot::Wall: return Floor == 0 ? ESlot::GroundWall : ESlot::TopWall;
	case ESlot::Window: return Floor == 0 ? ESlot::GroundWindow : ESlot::TopWindow;
	case ESlot::WindowB: return Floor == 0 ? ESlot::GroundWindowB : ESlot::TopWindowB;
	case ESlot::Corner: return Floor == 0 ? ESlot::GroundCorner : ESlot::TopCorner;
	default: return Slot;
	}
}

inline ESlot RoofSlot(ESlot First, int Deep)
{
	return static_cast<ESlot>(static_cast<int>(First) + std::clamp(Deep, 2, 4) - 2);
}

/** Whether a kit has everything for a house of this depth in modules. */
inline bool CanBuild(const FKitRules& Kit, int Deep)
{
	const bool bWalls = Kit.Has(ESlot::Wall) && Kit.Has(ESlot::Window) && Kit.Has(ESlot::Door);
	return bWalls && (Kit.bFlat ? Kit.Has(ESlot::Flat) : Deep >= 2 && Deep <= 4 && Kit.Has(RoofSlot(ESlot::Roof2, Deep)) && Kit.Has(RoofSlot(ESlot::RoofEnd2, Deep)));
}

struct FHouseSpec
{
	double Width = 300.0;
	double Height = 300.0;
	bool bFlat = false;
	int Wide = 3;
	int Deep = 2;
	int Floors = 2;
	bool bShop = false;
	/** Same number, same house. */
	int Seed = 0;
	/** No neighbour at the side +Y and at -Y: the roof may reach beyond the wall there. */
	bool bFreeRight = true;
	bool bFreeLeft = true;
	/** The neighbour there has a lower roof, so the overhang of this house fits above it. */
	bool bLowRight = false;
	bool bLowLeft = false;
};

/** A part in the space of the house: its front looks to +X, the middle of its ground is 0. Yaw in quarter turns. */
struct FHousePiece
{
	ESlot Slot = ESlot::Wall;
	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
	int Turn = 0;
	/** 0 to 1, picks one of several modules for the slot. */
	double Pick = 0.0;
	/** A gable against a neighbour: its roof ends before the one next door. */
	bool bTight = false;
};

/** All parts but the one on the roof. */
inline std::vector<FHousePiece> LayoutHouse(const FHouseSpec& In)
{
	static const int Cos[] = { 1, 0, -1, 0 };
	static const int Sin[] = { 0, 1, 0, -1 };
	std::vector<FHousePiece> Out;
	const double W = In.Wide * In.Width, D = In.Deep * In.Width;
	const auto Put = [&Out, &In](ESlot Slot, double X, double Y, double Z, int Turn)
	{
		Out.push_back({ Slot, X, Y, Z, Turn, Hash01(static_cast<int64_t>(Out.size()), In.Seed, 23), false });
	};
	for (int Floor = 0; Floor < In.Floors; ++Floor)
	{
		const double Z = Floor * In.Height;
		for (int Side = 0; Side < 4; ++Side)
		{
			const int Count = Side % 2 ? In.Deep : In.Wide;
			const double Away = Side % 2 ? W * 0.5 : D * 0.5;
			for (int Index = 0; Index < Count; ++Index)
			{
				const double Along = (Index - (Count - 1) * 0.5) * In.Width;
				const double X = Cos[Side] * Away - Sin[Side] * Along, Y = Sin[Side] * Away + Cos[Side] * Along;
				ESlot Slot = ESlot::Window;
				if (Floor == 0 && Side == 0)
				{
					Slot = Index == In.Wide / 2 ? ESlot::Door : In.bShop ? ESlot::Shop : ESlot::GroundWindow;
				}
				else
				{
					const double R = Hash01(Index * 5 + Side, Floor + In.Seed, 5);
					Slot = FloorSlot(Side % 2 ? (R < 0.45 ? ESlot::Wall : ESlot::Window) : (R < 0.28 ? ESlot::WindowB : ESlot::Window), Floor, In.Floors);
				}
				Put(Slot, X, Y, Z, Side);
				if (Floor == 0)
				{
					Put(ESlot::Foot, X, Y, 0.0, Side);
				}
				if (In.bFlat && Floor == In.Floors - 1)
				{
					Put(ESlot::Edge, X, Y, Z + In.Height, Side);
				}
			}
			Put(FloorSlot(ESlot::Corner, Floor, In.Floors), (Side == 0 || Side == 3 ? 0.5 : -0.5) * D, (Side < 2 ? 0.5 : -0.5) * W, Z, Side);
		}
	}
	const double Top = In.Floors * In.Height;
	if (In.bFlat)
	{
		for (int I = 0; I < In.Wide; ++I)
		{
			for (int J = 0; J < In.Deep; ++J)
			{
				Put(ESlot::Flat, (J - (In.Deep - 1) * 0.5) * In.Width, (I - (In.Wide - 1) * 0.5) * In.Width, Top, 0);
			}
		}
		return Out;
	}
	for (int I = 0; I < In.Wide; ++I)
	{
		Put(RoofSlot(ESlot::Roof2, In.Deep), 0.0, (I - (In.Wide - 1) * 0.5) * In.Width, Top, 0);
	}
	// Both gables of a house are alike, one free side is enough for the roof to reach beyond both walls
	const bool bOpen = In.bFreeRight || In.bFreeLeft;
	Put(RoofSlot(bOpen ? ESlot::RoofEndOpen2 : ESlot::RoofEnd2, In.Deep), 0.0, W * 0.5, Top, 0);
	Out.back().bTight = bOpen && !In.bFreeRight && !In.bLowRight;
	Put(RoofSlot(bOpen ? ESlot::RoofEndOpen2 : ESlot::RoofEnd2, In.Deep), 0.0, -W * 0.5, Top, 2);
	Out.back().bTight = bOpen && !In.bFreeLeft && !In.bLowLeft;
	return Out;
}

/** The part of a kit on the roof, e.g. a chimney. False: this house has none. */
inline bool LayoutTop(const FHouseSpec& In, FHousePiece& Out)
{
	const double Room = std::max(In.Wide * In.Width - 260.0, 0.0);
	Out = { ESlot::Top, 40.0, (Hash01(2, In.Seed, 29) - 0.5) * Room, In.Floors * In.Height, 0, Hash01(3, In.Seed, 29), false };
	return Hash01(1, In.Seed, 29) < 0.7;
}

/** The name of the module for a part, empty if the kit puts nothing there. */
inline std::string PickModule(const FKitRules& Kit, ESlot Slot, double Pick)
{
	if (!Kit.Has(Slot))
	{
		for (const ESlot Other : StandIns(Slot))
		{
			if (Kit.Has(Other))
			{
				Slot = Other;
				break;
			}
		}
	}
	const std::vector<std::string>& List = Kit.Modules[static_cast<size_t>(Slot)];
	return List.empty() ? std::string() : List[std::min(static_cast<size_t>(Pick * static_cast<double>(List.size())), List.size() - 1)];
}

/** Does a roof pass above the one next door? At one place of both: height of the eaves, height of the ridge above them, 0 to 1 from the eaves to the ridge. */
inline bool IsRoofAbove(double Eaves, double Rise, double Up, double OtherEaves, double OtherRise, double OtherUp)
{
	// The roofs of some styles are this much steeper than the planner thinks. Stepped gables stand 85 cm above their roof
	const auto Above = [&](double Steep) { return Eaves + Rise * Steep * Up - OtherEaves - OtherRise * Steep * OtherUp; };
	return std::min(Above(1.0), Above(1.55)) > 120.0;
}

/** What is left of the overhang against a neighbour. Houses of a row stand 30 cm apart, so two of these roofs just meet. */
constexpr double TightVerge = 0.2;

/** How far a module is stretched along the wall: the overhang at a gable can be set, its wall stays where it is. */
inline double StretchOf(const FKitRules& Kit, ESlot Slot, bool bTight = false)
{
	return Slot >= ESlot::RoofEndOpen2 && Slot <= ESlot::RoofEndOpen4 && Kit.Has(Slot) ? (bTight ? TightVerge : Limit(Kit.Verge, 0.25, 4.0)) : 1.0;
}

/** Houses of a closed row that stand like stairs: each one further ahead than the one before, never back and forth. */
struct FRowSteps
{
	int Count = 0;
	double Shift = 0.0;

	/** How far the next house moves ahead, in cm. bJoined: it stands wall to wall with the one before. */
	double Next(double Step, int Houses, bool bJoined)
	{
		constexpr double Most = 600.0;
		const int Stairs = std::clamp(Houses, 2, 40);
		if (!bJoined || Count == 0 || Count >= Stairs)
		{
			Count = 0;
			Shift = -Step * (Stairs - 1) * 0.5;
		}
		else
		{
			Shift += Step;
		}
		++Count;
		Shift = std::clamp(Shift, -Most, Most);
		return Shift;
	}
};

inline bool IsStructure(ESlot Slot)
{
	return Slot >= ESlot::Quay && Slot < ESlot::Count;
}

/** Cranes, landmarks, boats and so on instead of modules for houses. What it does not have stays built-in. */
inline bool IsStructureKit(const FKitRules& Kit)
{
	for (int Slot = static_cast<int>(ESlot::Quay); Slot < SlotCount; ++Slot)
	{
		if (Kit.Has(static_cast<ESlot>(Slot)))
		{
			return true;
		}
	}
	return false;
}

/** The slot that replaces a built-in model, e.g. SM_LW_Containers_B or SM_LW_Landmark_North. Count: no structure. */
inline ESlot StructureSlot(const std::string& Model)
{
	const std::string Prefix = "SM_LW_", Stacks = "Containers_", Landmark = "Landmark_";
	std::string Name = Model.rfind(Prefix, 0) == 0 ? Model.substr(Prefix.size()) : Model;
	if (Name.rfind(Stacks, 0) == 0)
	{
		Name = "Containers";
	}
	else if (Name.rfind(Landmark, 0) == 0)
	{
		Name = "Landmark" + Name.substr(Landmark.size());
	}
	for (int Slot = static_cast<int>(ESlot::Quay); Slot < SlotCount; ++Slot)
	{
		if (Name == SlotName(static_cast<ESlot>(Slot)))
		{
			return static_cast<ESlot>(Slot);
		}
	}
	return ESlot::Count;
}

/** The kit for a structure in this region, -1: the built-in model. Random from 0 to 1. */
inline int PickStructureKit(const std::vector<const FKitRules*>& Kits, int Style, ESlot Slot, double Random)
{
	const auto Weight = [Style, Slot](const FKitRules& Kit) { return Kit.Has(Slot) && (Kit.Styles >> Style & 1u) ? Limit(Kit.Share) : 0.0; };
	double Sum = 0.0;
	for (const FKitRules* Kit : Kits)
	{
		Sum += Weight(*Kit);
	}
	double Left = Random * std::max(Sum, 1.0);
	for (size_t Index = 0; Index < Kits.size(); ++Index)
	{
		const double Here = Weight(*Kits[Index]);
		if (Here > 0.0 && Left < Here)
		{
			return static_cast<int>(Index);
		}
		Left -= Here;
	}
	return -1;
}

/** The size of a kit house in modules from three random numbers. Floors is what the town would build there, it is moved into the limits of the kit. */
inline FHouseSpec SizeHouse(const FKitRules& Kit, double RandomWide, double RandomDeep, int Floors, bool bShop, int Seed)
{
	const auto Between = [](int Low, int High, double Random) { return Low + std::min(static_cast<int>(Random * (High - Low + 1)), std::max(High - Low, 0)); };
	std::vector<int> Depths;
	for (int Deep = Kit.MinDeep; Deep <= std::max(Kit.MaxDeep, Kit.MinDeep); ++Deep)
	{
		if (CanBuild(Kit, Deep))
		{
			Depths.push_back(Deep);
		}
	}
	FHouseSpec Out;
	Out.Width = Kit.Width;
	Out.Height = Kit.Height;
	Out.bFlat = Kit.bFlat;
	Out.Wide = Between(Kit.MinWide, std::max(Kit.MaxWide, Kit.MinWide), RandomWide);
	Out.Deep = Depths.empty() ? 0 : Depths[static_cast<size_t>(Between(0, static_cast<int>(Depths.size()) - 1, RandomDeep))];
	Out.Floors = std::clamp(Floors, Kit.MinFloors, std::max(Kit.MaxFloors, Kit.MinFloors));
	Out.bShop = bShop;
	Out.Seed = Seed;
	return Out;
}

/** The kit for a house of this style and kind, -1: the built-in parts. Random from 0 to 1. */
inline int PickKit(const std::vector<FKitRules>& Kits, int Style, EHouseKind Kind, double Random)
{
	double Sum = 0.0;
	const auto Weight = [&](const FKitRules& Kit)
	{
		const bool bKind = Kit.Kinds == ~0u ? Kind < EHouseKind::Factory : (Kit.Kinds >> static_cast<int>(Kind) & 1u) != 0u;
		return bKind && (Kit.Styles >> Style & 1u) && SizeHouse(Kit, 0.0, 0.0, 1, false, 0).Deep > 0 ? Limit(Kit.Share) : 0.0;
	};
	for (const FKitRules& Kit : Kits)
	{
		Sum += Weight(Kit);
	}
	double Left = Random * std::max(Sum, 1.0);
	for (size_t Index = 0; Index < Kits.size(); ++Index)
	{
		const double Here = Weight(Kits[Index]);
		if (Here > 0.0 && Left < Here)
		{
			return static_cast<int>(Index);
		}
		Left -= Here;
	}
	return -1;
}
}
