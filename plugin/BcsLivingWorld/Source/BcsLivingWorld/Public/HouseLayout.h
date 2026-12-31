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
	Corner,
	Foot,
	Roof2,
	Roof3,
	Roof4,
	RoofEnd2,
	RoofEnd3,
	RoofEnd4,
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
	static const char* const Names[] = { "Wall", "Window", "WindowB", "Door", "Shop", "GroundWall", "GroundWindow", "Corner", "Foot", "Roof2", "Roof3", "Roof4", "RoofEnd2", "RoofEnd3", "RoofEnd4", "Flat", "Edge", "Top", "QuayWall", "QuayWallB", "QuayCorner", "QuayDeck", "QuayTop",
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
	/** The names of the modules for every slot, e.g. Window_A and Window_B. */
	std::array<std::vector<std::string>, SlotCount> Modules;

	bool Has(ESlot Slot) const { return !Modules[static_cast<size_t>(Slot)].empty(); }
};

/** The module that stands in when a kit has none for a slot. Itself: nothing is put there. */
inline ESlot StandIn(ESlot Slot)
{
	switch (Slot)
	{
	case ESlot::Shop: return ESlot::GroundWindow;
	case ESlot::GroundWindow: return ESlot::Window;
	case ESlot::WindowB: return ESlot::Window;
	case ESlot::GroundWall: return ESlot::Wall;
	case ESlot::QuayWallB: return ESlot::QuayWall;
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
		Out.push_back({ Slot, X, Y, Z, Turn, Hash01(static_cast<int64_t>(Out.size()), In.Seed, 23) });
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
					Slot = Side % 2 ? (R < 0.45 ? ESlot::Wall : ESlot::Window) : (R < 0.28 ? ESlot::WindowB : ESlot::Window);
					if (Floor == 0 && Slot != ESlot::WindowB)
					{
						Slot = Slot == ESlot::Wall ? ESlot::GroundWall : ESlot::GroundWindow;
					}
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
			Put(ESlot::Corner, (Side == 0 || Side == 3 ? 0.5 : -0.5) * D, (Side < 2 ? 0.5 : -0.5) * W, Z, Side);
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
	Put(RoofSlot(ESlot::RoofEnd2, In.Deep), 0.0, W * 0.5, Top, 0);
	Put(RoofSlot(ESlot::RoofEnd2, In.Deep), 0.0, -W * 0.5, Top, 2);
	return Out;
}

/** The part of a kit on the roof, e.g. a chimney. False: this house has none. */
inline bool LayoutTop(const FHouseSpec& In, FHousePiece& Out)
{
	const double Room = std::max(In.Wide * In.Width - 260.0, 0.0);
	Out = { ESlot::Top, 40.0, (Hash01(2, In.Seed, 29) - 0.5) * Room, In.Floors * In.Height, 0, Hash01(3, In.Seed, 29) };
	return Hash01(1, In.Seed, 29) < 0.7;
}

/** The name of the module for a part, empty if the kit puts nothing there. */
inline std::string PickModule(const FKitRules& Kit, ESlot Slot, double Pick)
{
	while (!Kit.Has(Slot) && StandIn(Slot) != Slot)
	{
		Slot = StandIn(Slot);
	}
	const std::vector<std::string>& List = Kit.Modules[static_cast<size_t>(Slot)];
	return List.empty() ? std::string() : List[std::min(static_cast<size_t>(Pick * static_cast<double>(List.size())), List.size() - 1)];
}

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
