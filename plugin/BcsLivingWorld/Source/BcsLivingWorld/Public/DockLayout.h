// What stands on the quay of a dock or a harbour: cranes, containers, sheds and lamps along the whole shore, at random. The wall and the
// paving below come from QuayLayout.h. Plain C++ without engine types, scripts/test/building-kit.cpp tests it.
#pragma once

#include "QuayLayout.h"

namespace BcsLiving
{
/** One thing on a dock. Its front looks to the water. Yaw in radians. */
struct FDockPiece
{
	std::string Name;
	double X = 0.0;
	double Y = 0.0;
	double Yaw = 0.0;
	/** Same for the whole thing: picks colors. From 0 to 1. */
	double Pick = 0.0;
	/** Which of the own modules, -1: a built-in one. */
	int Extra = -1;
};

/** So far the paving of a dock reaches behind the wall: room for cranes and containers, sheds stand right behind it. */
constexpr double DockDepth = QuayReach;
/** One step along the wall. */
constexpr double DockSlot = 1200.0;
/** Open water a big crane needs before it, so that a container ship fits in and no other bank lies below the jib. */
constexpr double BigCraneWater = 10000.0;
/** The edge is almost straight for the length of a container ship, and to both sides of a big crane at least up to BigCraneSide. */
constexpr double BigCraneShip = 12000.0;
constexpr double BigCraneSide = 4300.0;
/** So far the edge may leave the straight line there. */
constexpr double BigCraneBend = 350.0;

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

/** The parts of these lines within Reach of a place. IsFree: only where this is true. */
inline std::vector<FShoreLine> ShoreAround(const std::vector<FShoreLine>& Lines, const FQuayPoint& Place, double Reach, const std::function<bool(const FQuayPoint&)>& IsFree = {})
{
	constexpr double Step = 200.0;
	std::vector<FShorePiece> Near;
	std::vector<FShorePiece> All;
	AppendShore(Lines, All);
	for (const FShorePiece& Piece : All)
	{
		const int Count = std::max(1, static_cast<int>(std::ceil(QuayWay(Piece.A, Piece.B) / Step)));
		const auto At = [&](int Number) { return FQuayPoint{ Piece.A.X + (Piece.B.X - Piece.A.X) * Number / Count, Piece.A.Y + (Piece.B.Y - Piece.A.Y) * Number / Count }; };
		for (int Number = 0; Number < Count; ++Number)
		{
			if (QuayWay(At(Number), Place) < Reach && QuayWay(At(Number + 1), Place) < Reach && (!IsFree || (IsFree(At(Number)) && IsFree(At(Number + 1)))))
			{
				Near.push_back({ At(Number), At(Number + 1) });
			}
		}
	}
	return ChainShore(Near, 1.0);
}

/** A module of its own that belongs on a dock. Like in the building studio its front looks to +X and height 0 is the paving, in cm. */
struct FDockExtra
{
	std::string Name;
	double LowX = 0.0;
	double HighX = 0.0;
	double LowY = 0.0;
	double HighY = 0.0;
	double Height = 0.0;
	/** How often it is chosen, 1 is usual. At 0 never. */
	double Share = 1.0;
};

/** The numbers behind one arrangement: the same place and arrangement always look the same, another arrangement moves everything. */
inline int DockSeed(int64_t Place, int Arrangement)
{
	return static_cast<int>(Hash01(Place, Arrangement, 97) * 1.0e9);
}

/** Puts everything on the lines of one map tile, at random. Nothing overlaps, and only what fits completely into CanBuild stands behind the cranes. */
class FDockPlanner
{
public:
	/** Shore: all shore around, so nothing stands in the water behind narrow land. CanBuild: inside the zone and on this map tile. IsWater: asked as well if Shore does not know the other bank. */
	FDockPlanner(const std::vector<FShorePiece>& InShore, const FShoreTest& InCanBuild, bool bInLarge, int InSeed, std::vector<FDockExtra> InExtras = {}, FShoreTest InIsWater = {}) : Shore(InShore), CanBuild(InCanBuild), bLarge(bInLarge), Seed(InSeed), Extras(std::move(InExtras)), IsWater(std::move(InIsWater)) {}

	std::vector<FDockPiece> Build(const std::vector<FShoreLine>& Lines)
	{
		// Cranes first, they need the most room at the edge
		for (const FShoreLine& Line : Lines)
		{
			PutCranes(Line, ShoreLength(Line));
		}
		for (const FShoreLine& Line : Lines)
		{
			const double Length = ShoreLength(Line);
			PutExtras(Line, Length);
			PutSheds(Line, Length);
			PutStacks(Line, Length);
			PutLamps(Line, Length);
		}
		return std::move(Out);
	}

private:
	/** A place at the wall, looking to the water. */
	struct FSlot
	{
		FQuayPoint Place;
		double TX = 0.0;
		double TY = 0.0;
		double Free = 0.0;
		/** To the nearer end of the line. */
		double ToEnd = 0.0;
		bool bStraight = false;
	};
	struct FBox
	{
		double X = 0.0, Y = 0.0, Yaw = 0.0, HalfX = 0.0, HalfY = 0.0;
	};
	/** What stands behind the cranes. Back and Front: what it covers, from the wall. At: where its middle stands. */
	struct FThing
	{
		std::string Name;
		double At = 0.0;
		double Side = 0.0;
		double Back = 0.0;
		double Front = 0.0;
		double Half = 0.0;
		int Extra = -1;
	};

	/** Up to here the big cranes and the small ones reach behind the wall. */
	static constexpr double BigYard = -2050.0;
	static constexpr double SmallYard = -950.0;
	/** Here begins the row of sheds, right behind the paving. */
	static constexpr double ShedRow = -DockDepth - 50.0;
	static constexpr double FromWater = 1500.0;

	const std::vector<FShorePiece>& Shore;
	const FShoreTest& CanBuild;
	const bool bLarge;
	const int Seed;
	const std::vector<FDockExtra> Extras;
	const FShoreTest IsWater;
	int Counter = 0;
	std::vector<FBox> Boxes;
	/** The whole cranes seen from above: gate, and jib with what hangs behind it. */
	std::vector<FBox> Gates;
	std::vector<FBox> Jibs;
	std::vector<FDockPiece> Out;

	double Random() { return Hash01(++Counter, Seed, 71); }
	double Random(double From, double To) { return From + (To - From) * Random(); }

	double Yard() const { return bLarge ? BigYard : SmallYard; }

	FSlot SlotAt(const FShoreLine& Line, double Length, double Way) const
	{
		const FQuayPoint A = PlaceOnShore(Line, Way - DockSlot * 0.5), B = PlaceOnShore(Line, Way + DockSlot * 0.5);
		const double Wide = std::max(QuayWay(A, B), 1.0);
		FSlot Slot;
		Slot.Place = PlaceOnShore(Line, Way);
		Slot.TX = (B.X - A.X) / Wide;
		Slot.TY = (B.Y - A.Y) / Wide;
		// The rails of a crane need a straight wall
		Slot.bStraight = Wide > DockSlot * 0.8 && std::fabs((Slot.Place.X - A.X) * Slot.TY - (Slot.Place.Y - A.Y) * Slot.TX) < 120.0;
		Slot.ToEnd = std::min(Way, Length - Way);
		Slot.Free = LandBehind(Shore, Slot.Place, { -Slot.TY, Slot.TX }, 20000.0);
		return Slot;
	}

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

	/** Margin: so far every corner stays away from the water, 0 for what stands at the edge. */
	bool Put(const FSlot& Slot, const FThing& Thing, double Margin, double Turn = 0.0)
	{
		if (Slot.Free < 300.0 - Thing.Back || (Margin > 0.0 && Slot.ToEnd < Thing.Half))
		{
			return false;
		}
		const double Yaw = std::atan2(-Slot.TX, Slot.TY), C = std::cos(Yaw), S = std::sin(Yaw);
		const auto Local = [&](double Deep, double Side) { return FQuayPoint{ Slot.Place.X + C * Deep - S * Side, Slot.Place.Y + S * Deep + C * Side }; };
		const FQuayPoint Middle = Local((Thing.Back + Thing.Front) * 0.5, 0.0);
		const FBox Box{ Middle.X, Middle.Y, Yaw, (Thing.Front - Thing.Back) * 0.5, Thing.Half };
		for (const FBox& Other : Boxes)
		{
			if (Overlap(Box, Other))
			{
				return false;
			}
		}
		for (int Corner = 0; Margin > 0.0 && Corner < 6; ++Corner)
		{
			const FQuayPoint Place = Local(Corner < 3 ? Thing.Back : Thing.Front, (Corner % 3 - 1) * Thing.Half);
			if (!CanBuild(Place) || WayToShore(Shore, Place) < std::min(Margin, -Thing.Front - 50.0))
			{
				return false;
			}
		}
		Boxes.push_back(Box);
		const FQuayPoint Place = Local(Thing.At, Thing.Side);
		Out.push_back({ Thing.Name, Place.X, Place.Y, Yaw + Turn, Random(), Thing.Extra });
		return true;
	}

	/** No container ship is loaded in a bend: the edge goes straight on to both sides, also over the border of the map tile. */
	bool IsStraightAround(const FSlot& Slot) const
	{
		double Length = 0.0;
		for (const double Side : { -1.0, 1.0 })
		{
			double Way = 0.0;
			constexpr double Step = 500.0;
			while (Way < BigCraneShip && WayToShore(Shore, { Slot.Place.X + Slot.TX * Side * (Way + Step), Slot.Place.Y + Slot.TY * Side * (Way + Step) }) < BigCraneBend)
			{
				Way += Step;
			}
			if (Way < BigCraneSide)
			{
				return false;
			}
			Length += Way;
		}
		return Length >= BigCraneShip;
	}

	/** Nothing but water where the ship lies and the jib reaches. */
	bool HasOpenWater(const FSlot& Slot) const
	{
		constexpr double Half = BigCraneShip * 0.5 - 400.0;
		for (int Ray = -4; Ray <= 4; ++Ray)
		{
			const double Along = Half * Ray / 4.0, OutX = Slot.TY, OutY = -Slot.TX;
			const FQuayPoint From{ Slot.Place.X + Slot.TX * Along + OutX * 600.0, Slot.Place.Y + Slot.TY * Along + OutY * 600.0 };
			if (LandBehind(Shore, From, { OutX, OutY }, BigCraneWater) < BigCraneWater)
			{
				return false;
			}
			for (double Way = 1000.0; IsWater && Way <= BigCraneWater; Way += 1000.0)
			{
				if (!IsWater({ From.X + OutX * Way, From.Y + OutY * Way }))
				{
					return false;
				}
			}
		}
		return true;
	}

	bool PutCrane(const FSlot& Slot, bool bBig)
	{
		if (!Slot.bStraight || (bBig && (Slot.Free <= 4500.0 || !IsStraightAround(Slot) || !HasOpenWater(Slot))))
		{
			return false;
		}
		// Two cranes never cross each other, neither below nor high above. The jib gets some room to both sides, so none nearly touches another
		const double Yaw = std::atan2(-Slot.TX, Slot.TY);
		const auto BoxOf = [&Slot, Yaw](double Back, double Front, double Half) { return FBox{ Slot.Place.X + std::cos(Yaw) * (Back + Front) * 0.5, Slot.Place.Y + std::sin(Yaw) * (Back + Front) * 0.5, Yaw, (Front - Back) * 0.5, Half }; };
		const FBox Gate = bBig ? BoxOf(-2050.0, 0.0, 1350.0) : BoxOf(-900.0, 0.0, 400.0);
		const FBox Jib = bBig ? BoxOf(-3750.0, 5600.0, 1000.0) : BoxOf(-850.0, 1600.0, 200.0);
		for (const std::vector<FBox>* Others : { &Gates, &Jibs })
		{
			for (const FBox& Other : *Others)
			{
				if (Overlap(Jib, Other) || Overlap(Gate, Other))
				{
					return false;
				}
			}
		}
		// On the head of a narrow mole both sides end in the water
		const double Behind = bBig ? 2000.0 : 900.0, Side = bBig ? 1350.0 : 400.0;
		for (const double Along : { -Side, Side })
		{
			const FQuayPoint Leg{ Slot.Place.X - std::cos(Yaw) * Behind - std::sin(Yaw) * Along, Slot.Place.Y - std::sin(Yaw) * Behind + std::cos(Yaw) * Along };
			if (WayToShore(Shore, Leg) < 300.0)
			{
				return false;
			}
		}
		if (!Put(Slot, bBig ? FThing{ "SM_LW_CraneBig", 0.0, 0.0, -2000.0, 0.0, 1350.0 } : FThing{ "SM_LW_CraneSmall", -60.0, 0.0, -900.0, 0.0, 400.0 }, 0.0))
		{
			return false;
		}
		Gates.push_back(Gate);
		Jibs.push_back(Jib);
		return true;
	}

	/** A crane at Way or up to Reach behind it. Where it stands, or -1. */
	double PutCraneNear(const FShoreLine& Line, double Length, double Way, double Reach)
	{
		const bool bWantsBig = bLarge && Random() < 0.85;
		for (const bool bBig : { true, false })
		{
			// Nothing reaches over the end, there the next map tile goes on
			const double End = bBig ? 1400.0 : 500.0;
			for (double Here = Way; (!bBig || bWantsBig) && Here <= Way + Reach && Here <= Length - End; Here += 400.0)
			{
				if (Here >= End && PutCrane(SlotAt(Line, Length, Here), bBig))
				{
					return Here;
				}
			}
		}
		return -1.0;
	}

	/** In uneven steps along the whole line, sometimes two side by side, and at least one where there is any room for it. */
	void PutCranes(const FShoreLine& Line, double Length)
	{
		const double Mean = bLarge ? 6800.0 : 4600.0;
		constexpr double Reach = 2000.0;
		double Last = -1.0;
		for (double Way = Mean * Random(0.2, 0.8); Way < Length;)
		{
			const double Here = PutCraneNear(Line, Length, Way, Reach);
			Last = std::max(Last, Here);
			const double Pair = Here >= 0.0 && Random() < 0.3 ? PutCraneNear(Line, Length, Here + (bLarge ? 2800.0 : 1300.0), 800.0) : -1.0;
			Last = std::max(Last, Pair);
			Way = std::max(Way, std::max(Here, Pair)) + Mean * Random(0.6, 1.35);
		}
		if (Length - Last > Mean * 1.2)
		{
			Last = std::max(Last, PutCraneNear(Line, Length, Length - Mean * Random(0.4, 0.8), Reach));
		}
		// From the middle to both ends
		for (double Off = 0.0; Last < 0.0 && Off <= Length * 0.5; Off += 600.0)
		{
			if (PutCrane(SlotAt(Line, Length, Length * 0.5 + Off), false) || PutCrane(SlotAt(Line, Length, Length * 0.5 - Off), false))
			{
				Last = Length * 0.5;
			}
		}
	}

	static FThing Shifted(FThing Thing, double Way)
	{
		Thing.At += Way;
		Thing.Back += Way;
		Thing.Front += Way;
		return Thing;
	}

	/** Shallow ones stand between the containers, all others in the row of sheds. */
	bool IsForYard(const FDockExtra& Extra) const { return Extra.HighX - Extra.LowX <= DockDepth + Yard(); }

	FThing ExtraThing(size_t Index) const
	{
		const FDockExtra& Extra = Extras[Index];
		const double Front = IsForYard(Extra) ? Yard() : ShedRow;
		return { Extra.Name, Front - Extra.HighX, -(Extra.LowY + Extra.HighY) * 0.5, Front - (Extra.HighX - Extra.LowX), Front, (Extra.HighY - Extra.LowY) * 0.5 + 50.0, static_cast<int>(Index) };
	}

	/** One of the own modules for this row, or -1: a built-in one. */
	int PickExtra(bool bYard)
	{
		double Sum = 0.0;
		for (const FDockExtra& Extra : Extras)
		{
			Sum += IsForYard(Extra) == bYard ? std::max(Extra.Share, 0.0) : 0.0;
		}
		// The more there are, the more of them stand there
		double Left = Sum > 0.0 ? Random() * (Sum + 3.0) : Sum;
		for (size_t Index = 0; Sum > 0.0 && Index < Extras.size(); ++Index)
		{
			const double Here = IsForYard(Extras[Index]) == bYard ? std::max(Extras[Index].Share, 0.0) : 0.0;
			if (Here > 0.0 && Left < Here)
			{
				return static_cast<int>(Index);
			}
			Left -= Here;
		}
		return -1;
	}

	/** Each own module at least once, so that a new one is found. */
	void PutExtras(const FShoreLine& Line, double Length)
	{
		for (size_t Index = 0; Index < Extras.size(); ++Index)
		{
			bool bStands = Extras[Index].Share <= 0.0;
			for (int Try = 0; Try < 24 && !bStands; ++Try)
			{
				bStands = Put(SlotAt(Line, Length, Length * Random()), ExtraThing(Index), FromWater);
			}
		}
	}

	/** Sheds, silos and tanks behind the paving, some close together and some with room between them. */
	void PutSheds(const FShoreLine& Line, double Length)
	{
		for (double Way = Random(0.0, 2000.0); Way < Length;)
		{
			const int Extra = PickExtra(false);
			const double Kind = Random();
			FThing Thing = Extra >= 0 ? ExtraThing(static_cast<size_t>(Extra))
				: Kind < (bLarge ? 0.62 : 0.8) ? FThing{ "SM_LW_Warehouse", -4150.0, 0.0, -5250.0, -3050.0, 1900.0 }
				: bLarge && Kind > 0.82 ? FThing{ "SM_LW_Tank", -4050.0, 0.0, -5000.0, -3050.0, 1000.0 }
				: FThing{ "SM_LW_Silo", -4150.0, 0.0, -5400.0, -3700.0, 2350.0 };
			Thing = Shifted(Thing, -Random(0.0, 600.0));
			if (Put(SlotAt(Line, Length, Way + Thing.Half), Thing, FromWater))
			{
				Way += Thing.Half * 2.0 + (Random() < 0.3 ? Random(1500.0, 4500.0) : Random(150.0, 1100.0));
			}
			else
			{
				Way += 500.0;
			}
		}
	}

	/** Containers in blocks with aisles between them. */
	void PutStacks(const FShoreLine& Line, double Length)
	{
		static const char* const Stacks[] = { "SM_LW_Containers_A", "SM_LW_Containers_B", "SM_LW_Containers_C" };
		for (double Way = Random(0.0, 2500.0); Way < Length;)
		{
			const int Most = bLarge ? 2 + static_cast<int>(Random() * 4.99) : 1 + static_cast<int>(Random() * 2.99);
			// One block stands in one line. The small cranes leave more room to choose
			const double Shift = -Random(0.0, bLarge ? 100.0 : 1200.0);
			for (int Number = 0, Tries = 0; Number < Most && Tries < 12 && Way < Length; ++Tries)
			{
				const int Extra = PickExtra(true);
				const double At = Yard() - 50.0;
				FThing Thing = Extra >= 0 ? ExtraThing(static_cast<size_t>(Extra)) : FThing{ Stacks[static_cast<int>(Random() * 2.99)], At, 0.0, At - 800.0, Yard(), 1260.0 };
				Thing = Shifted(Thing, std::max(Shift, -DockDepth - Thing.Back));
				if (Put(SlotAt(Line, Length, Way + Thing.Half), Thing, FromWater))
				{
					++Number;
					Way += Thing.Half * 2.0 + Random(20.0, 160.0);
				}
				else
				{
					Way += 300.0;
				}
			}
			Way += bLarge ? Random(500.0, 3000.0) : Random(1500.0, 6000.0);
		}
	}

	void PutLamps(const FShoreLine& Line, double Length)
	{
		for (double Way = Random(100.0, 1300.0); Way < Length; Way += DockSlot * 2.0)
		{
			Put(SlotAt(Line, Length, Way), { "SM_LW_Lamp", -140.0, 0.0, -200.0, -80.0, 60.0 }, 0.0, 3.14159265358979);
		}
	}
};
}
