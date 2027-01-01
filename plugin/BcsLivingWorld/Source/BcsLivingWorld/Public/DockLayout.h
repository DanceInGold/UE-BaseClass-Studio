// What stands on the quay of a dock: cranes, containers, sheds and lamps along the whole shore of its zone. The wall and the
// paving below come from QuayLayout.h. Plain C++ without engine types, scripts/test/building-kit.cpp tests it.
#pragma once

#include "QuayLayout.h"
#include "TownPlanner.h"

namespace BcsLiving
{
/** One thing on a dock. Its front looks to the water. Yaw in radians. */
struct FDockPiece
{
	const char* Name = "";
	double X = 0.0;
	double Y = 0.0;
	double Yaw = 0.0;
	/** Same for the whole thing: picks colors. From 0 to 1. */
	double Pick = 0.0;
};

/** So far the paving of a dock reaches behind the wall: room for cranes and containers, sheds stand right behind it. */
constexpr double DockDepth = QuayReach;
/** One step along the wall. */
constexpr double DockSlot = 1200.0;

/** A place on a shore line, Way in cm from its start. */
inline FQuayPoint PlaceOnShore(const FShoreLine& Line, double Way)
{
	double Left = std::max(Way, 0.0);
	for (size_t Index = 0; Index + 1 < Line.Points.size(); ++Index)
	{
		const FQuayPoint& A = Line.Points[Index];
		const FQuayPoint& B = Line.Points[Index + 1];
		const double Length = QuayWay(A, B);
		if (Left <= Length && Length > 0.0)
		{
			return { A.X + (B.X - A.X) * Left / Length, A.Y + (B.Y - A.Y) * Left / Length };
		}
		Left -= Length;
	}
	return Line.Points.empty() ? FQuayPoint{} : Line.Points.back();
}

inline double ShoreLength(const FShoreLine& Line)
{
	double Length = 0.0;
	for (size_t Index = 0; Index + 1 < Line.Points.size(); ++Index)
	{
		Length += QuayWay(Line.Points[Index], Line.Points[Index + 1]);
	}
	return Length;
}

/** Distance from a place to the nearest of these pieces. */
inline double WayToShore(const std::vector<FShorePiece>& Pieces, const FQuayPoint& Place)
{
	double Nearest = 1.0e18;
	for (const FShorePiece& Piece : Pieces)
	{
		const double DX = Piece.B.X - Piece.A.X, DY = Piece.B.Y - Piece.A.Y;
		const double Part = std::clamp(((Place.X - Piece.A.X) * DX + (Place.Y - Piece.A.Y) * DY) / std::max(DX * DX + DY * DY, 1e-9), 0.0, 1.0);
		Nearest = std::min(Nearest, std::hypot(Place.X - Piece.A.X - DX * Part, Place.Y - Piece.A.Y - DY * Part));
	}
	return Nearest;
}

inline void AppendShore(const std::vector<FShoreLine>& Lines, std::vector<FShorePiece>& Out)
{
	for (const FShoreLine& Line : Lines)
	{
		for (size_t Index = 0; Index + 1 < Line.Points.size(); ++Index)
		{
			Out.push_back({ Line.Points[Index], Line.Points[Index + 1] });
		}
	}
}

/** Puts everything on the lines of one map tile. Nothing overlaps, and only what fits completely into CanBuild stands behind the cranes. */
class FDockPlanner
{
public:
	/** Shore: all shore around, so nothing stands in the water behind narrow land. CanBuild: inside the zone and on this map tile. */
	FDockPlanner(const std::vector<FShorePiece>& InShore, const FShoreTest& InCanBuild, bool bInLarge, int InSeed) : Shore(InShore), CanBuild(InCanBuild), bLarge(bInLarge), Seed(InSeed) {}

	std::vector<FDockPiece> Build(const std::vector<FShoreLine>& Lines)
	{
		std::vector<FSlot> Slots;
		int Number = 0;
		for (const FShoreLine& Line : Lines)
		{
			const double Length = ShoreLength(Line);
			const int Count = static_cast<int>(Length / DockSlot);
			const size_t First = Slots.size();
			for (int Index = 0; Index < Count; ++Index)
			{
				const double Way = Length * (Index + 0.5) / Count;
				const FQuayPoint A = PlaceOnShore(Line, Way - DockSlot * 0.5), B = PlaceOnShore(Line, Way + DockSlot * 0.5);
				const double Wide = std::max(QuayWay(A, B), 1.0);
				FSlot Slot;
				Slot.Place = PlaceOnShore(Line, Way);
				Slot.TX = (B.X - A.X) / Wide;
				Slot.TY = (B.Y - A.Y) / Wide;
				Slot.Index = Index;
				Slot.Seed = Number++;
				// The rails of a crane need a straight wall
				Slot.bStraight = Wide > DockSlot * 0.8 && std::fabs((Slot.Place.X - A.X) * Slot.TY - (Slot.Place.Y - A.Y) * Slot.TX) < 120.0;
				Slot.Free = LandBehind(Shore, Slot.Place, { -Slot.TY, Slot.TX }, 12000.0);
				Slots.push_back(Slot);
			}
			PutCranes(Slots, First);
		}
		for (const FSlot& Slot : Slots)
		{
			if (Slot.Index % 4 == 3)
			{
				Hash01(Slot.Seed, Seed, 71) < 0.8 ? Put(Slot, "SM_LW_Warehouse", -4150.0, -5250.0, -3050.0, 1900.0, 1500.0) : Put(Slot, "SM_LW_Silo", -4150.0, -5400.0, -3700.0, 2350.0, 1500.0);
			}
		}
		static const char* const Stacks[] = { "SM_LW_Containers_A", "SM_LW_Containers_B", "SM_LW_Containers_C" };
		for (const FSlot& Slot : Slots)
		{
			if (Slot.Index % 4 != 3 && Hash01(Slot.Seed, Seed, 73) < (bLarge ? 0.85 : 0.5))
			{
				Put(Slot, Stacks[static_cast<int>(Hash01(Slot.Seed, Seed, 79) * 2.99)], -2100.0, -2900.0, -2050.0, 1260.0, 1500.0);
			}
		}
		for (const FSlot& Slot : Slots)
		{
			if (Slot.Index % 2 == 0)
			{
				Put(Slot, "SM_LW_Lamp", -140.0, -200.0, -80.0, 60.0, 0.0, 3.14159265358979);
			}
		}
		return std::move(Out);
	}

private:
	struct FSlot
	{
		FQuayPoint Place;
		double TX = 0.0;
		double TY = 0.0;
		double Free = 0.0;
		int Index = 0;
		int Seed = 0;
		bool bStraight = false;
	};
	struct FBox
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, HalfX = 0.0, HalfY = 0.0;
	};

	const std::vector<FShorePiece>& Shore;
	const FShoreTest& CanBuild;
	const bool bLarge;
	const int Seed;
	std::vector<FBox> Boxes;
	/** Jibs of the cranes over the water. */
	std::vector<FBox> Jibs;
	std::vector<FDockPiece> Out;

	static bool Overlap(const FBox& A, const FBox& B)
	{
		// Two rectangles are apart if one of their sides separates them
		for (const FBox* Side : { &A, &B })
		{
			for (int Axis = 0; Axis < 2; ++Axis)
			{
				const double Turn = Side->Yaw + Axis * 1.5707963267949, C = std::cos(Turn), S = std::sin(Turn);
				const auto Reach = [C, S](const FBox& Box)
				{
					const double BC = std::cos(Box.Yaw), BS = std::sin(Box.Yaw);
					return std::fabs(BC * C + BS * S) * Box.HalfX + std::fabs(BC * S - BS * C) * Box.HalfY;
				};
				if (std::fabs((B.X - A.X) * C + (B.Y - A.Y) * S) > Reach(A) + Reach(B))
				{
					return false;
				}
			}
		}
		return true;
	}

	/** Back and Front: what it covers, from the wall. Margin: so far every corner stays away from the water, 0 for what stands at the edge. */
	bool Put(const FSlot& Slot, const char* Name, double At, double Back, double Front, double Half, double Margin, double Turn = 0.0)
	{
		if (Slot.Free < 300.0 - Back)
		{
			return false;
		}
		const double Yaw = std::atan2(-Slot.TX, Slot.TY), C = std::cos(Yaw), S = std::sin(Yaw);
		const auto Local = [&](double Deep, double Side) { return FQuayPoint{ Slot.Place.X + C * Deep - S * Side, Slot.Place.Y + S * Deep + C * Side }; };
		const FQuayPoint Middle = Local((Back + Front) * 0.5, 0.0);
		const FBox Box{ Middle.X, Middle.Y, Yaw, (Front - Back) * 0.5, Half };
		for (const FBox& Other : Boxes)
		{
			if (Overlap(Box, Other))
			{
				return false;
			}
		}
		for (int Corner = 0; Margin > 0.0 && Corner < 6; ++Corner)
		{
			const FQuayPoint Place = Local(Corner < 3 ? Back : Front, (Corner % 3 - 1) * Half);
			if (!CanBuild(Place) || WayToShore(Shore, Place) < Margin)
			{
				return false;
			}
		}
		Boxes.push_back(Box);
		const FQuayPoint Place = Local(At, 0.0);
		Out.push_back({ Name, Place.X, Place.Y, Yaw + Turn, Hash01(Slot.Seed, Seed, 83) });
		return true;
	}

	bool PutCrane(const FSlot& Slot, bool bBig)
	{
		if (!Slot.bStraight)
		{
			return false;
		}
		// In the corner of a basin the jibs of two walls must not cross
		const double Yaw = std::atan2(-Slot.TX, Slot.TY), Far = bBig ? 5300.0 : 1600.0;
		const FBox Jib{ Slot.Place.X + std::cos(Yaw) * Far * 0.5, Slot.Place.Y + std::sin(Yaw) * Far * 0.5, Yaw, Far * 0.5, bBig ? 350.0 : 200.0 };
		for (const FBox& Other : Jibs)
		{
			if (Overlap(Jib, Other))
			{
				return false;
			}
		}
		if (bBig ? Slot.Free <= 4500.0 || !Put(Slot, "SM_LW_CraneBig", 0.0, -2000.0, 0.0, 1350.0, 0.0) : !Put(Slot, "SM_LW_CraneSmall", -60.0, -900.0, 0.0, 400.0, 0.0))
		{
			return false;
		}
		Jibs.push_back(Jib);
		return true;
	}

	/** Spread along the line, and at least one where there is any room for it. */
	void PutCranes(const std::vector<FSlot>& Slots, size_t First)
	{
		const size_t Count = Slots.size() - First;
		const size_t Every = bLarge ? 6 : 4;
		bool bAny = false;
		for (size_t Index = Every / 3; Index < Count; Index += Every)
		{
			const FSlot& Slot = Slots[First + Index];
			bAny = (bLarge && PutCrane(Slot, true)) || PutCrane(Slot, false) || bAny;
		}
		for (size_t Step = 0; Step < Count && !bAny; ++Step)
		{
			// From the middle to both ends
			const size_t Index = Step % 2 ? Count / 2 - (Step + 1) / 2 : Count / 2 + Step / 2;
			bAny = Index < Count && PutCrane(Slots[First + Index], false);
		}
	}
};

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
