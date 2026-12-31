// Where every part of a quay goes: walls along the line between land and water, paving behind them. Plain C++ without engine types.
// The app and the Blender add-on show a quay with the same rules (kit-app/src/quay.ts, blender/bcs_building_kit/layout.py),
// scripts/test/building-kit.test.mjs compares all three.
#pragma once

#include "HouseLayout.h"

#include <cstdint>
#include <functional>
#include <unordered_map>

namespace BcsLiving
{
/** A point of the shore in cm, X to the north and Y to the east. */
struct FQuayPoint
{
	double X = 0.0;
	double Y = 0.0;
};

/** A straight piece of the shore. Walking from A to B the water lies on the side (dY, -dX), the land on the other. */
struct FShorePiece
{
	FQuayPoint A;
	FQuayPoint B;
};

/** Pieces that belong together. Closed: the last point meets the first again, e.g. around an island. */
struct FShoreLine
{
	std::vector<FQuayPoint> Points;
	bool bClosed = false;
	/** The shore goes on here but the quay does not: a wall runs back into the land, otherwise one could look below the paving. */
	bool bEndsAtStart = false;
	bool bEndsAtEnd = false;
};

/** A part of a quay. Its front looks to +X, its upper edge lies at 0. Yaw in radians, scales along the wall and into the depth. */
struct FQuayPiece
{
	ESlot Slot = ESlot::QuayWall;
	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
	double Yaw = 0.0;
	double Along = 1.0;
	double Depth = 1.0;
	double Pick = 0.0;
};

/** So far the paving reaches behind the wall. Wide enough for the slope of the terrain below, whose vertices are 9.6 m apart. */
constexpr double QuayDepth = 1600.0;
/** On land narrower than twice this the paving reaches all the way across, so no bare tip is left on a pier or a headland. */
constexpr double QuayReach = 3000.0;
/** Width of a strip of paving where the depth of the land changes along a module. */
constexpr double QuayStrip = 100.0;
/** A sharper bend than this gets a corner, everything else the wall follows in small steps. Radians. */
constexpr double QuayCornerAngle = 0.4363;

inline bool IsQuayKit(const FKitRules& Kit)
{
	return Kit.Has(ESlot::QuayWall);
}

/** The parts that every living world brings along, see scripts/living-world/quays.mjs. */
inline FKitRules BuiltInQuay()
{
	FKitRules Kit;
	Kit.Width = 800.0;
	// As high as the quays of the harbours, so both meet without a step
	Kit.Height = 320.0;
	for (int Slot = static_cast<int>(ESlot::QuayWall); Slot <= static_cast<int>(ESlot::QuayTop); ++Slot)
	{
		Kit.Modules[static_cast<size_t>(Slot)].push_back(std::string("SM_LW_Quay_") + SlotName(static_cast<ESlot>(Slot)));
	}
	return Kit;
}

/** The kit for the quays of a zone, -1: the built-in parts. Random from 0 to 1. */
inline int PickQuayKit(const std::vector<FKitRules>& Kits, int Style, double Random)
{
	const auto Weight = [Style](const FKitRules& Kit) { return IsQuayKit(Kit) && (Kit.Styles >> Style & 1u) ? Limit(Kit.Share) : 0.0; };
	double Sum = 0.0;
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

inline double QuayWay(const FQuayPoint& A, const FQuayPoint& B)
{
	return std::hypot(B.X - A.X, B.Y - A.Y);
}

/** Angle between two directions, above 0 where the land is a headland and below 0 where it is a bay. */
inline double QuayTurn(const FQuayPoint& Before, const FQuayPoint& Here, const FQuayPoint& After)
{
	const double InX = Here.X - Before.X, InY = Here.Y - Before.Y, OutX = After.X - Here.X, OutY = After.Y - Here.Y;
	return std::atan2(InX * OutY - InY * OutX, InX * OutX + InY * OutY);
}

/** Leaves out points that lie closer than Tolerance to the line between their neighbors (Douglas and Peucker). 0 keeps all. */
inline std::vector<FQuayPoint> StraightenShore(const std::vector<FQuayPoint>& Points, double Tolerance)
{
	if (Points.size() < 3 || Tolerance <= 0.0)
	{
		return Points;
	}
	std::vector<char> Keep(Points.size(), 0);
	Keep.front() = Keep.back() = 1;
	std::vector<std::pair<size_t, size_t>> Open = { { 0, Points.size() - 1 } };
	while (!Open.empty())
	{
		const auto [First, Last] = Open.back();
		Open.pop_back();
		const FQuayPoint& A = Points[First];
		const FQuayPoint& B = Points[Last];
		const double Length2 = (B.X - A.X) * (B.X - A.X) + (B.Y - A.Y) * (B.Y - A.Y);
		double Farthest = Tolerance;
		size_t Found = 0;
		for (size_t Index = First + 1; Index < Last; ++Index)
		{
			const FQuayPoint& P = Points[Index];
			const double Part = Length2 > 0.0 ? std::clamp(((P.X - A.X) * (B.X - A.X) + (P.Y - A.Y) * (B.Y - A.Y)) / Length2, 0.0, 1.0) : 0.0;
			const double Way = std::hypot(P.X - A.X - (B.X - A.X) * Part, P.Y - A.Y - (B.Y - A.Y) * Part);
			if (Way > Farthest)
			{
				Farthest = Way;
				Found = Index;
			}
		}
		if (Found > 0)
		{
			Keep[Found] = 1;
			Open.push_back({ First, Found });
			Open.push_back({ Found, Last });
		}
	}
	std::vector<FQuayPoint> Out;
	for (size_t Index = 0; Index < Points.size(); ++Index)
	{
		if (Keep[Index])
		{
			Out.push_back(Points[Index]);
		}
	}
	return Out;
}

/** Joins pieces that meet to lines and leaves out what no wall can follow. */
inline std::vector<FShoreLine> ChainShore(const std::vector<FShorePiece>& Pieces, double Tolerance)
{
	// Points that are the same up to 2 cm
	const auto KeyOf = [](const FQuayPoint& P, int64_t DX, int64_t DY)
	{
		return static_cast<int64_t>(std::floor(P.X / 2.0)) * 4294967311LL + DX * 4294967311LL + static_cast<int64_t>(std::floor(P.Y / 2.0)) + DY;
	};
	std::unordered_multimap<int64_t, size_t> Starts;
	std::vector<char> Used(Pieces.size(), 0);
	std::vector<char> Led(Pieces.size(), 0);
	for (size_t Index = 0; Index < Pieces.size(); ++Index)
	{
		if (QuayWay(Pieces[Index].A, Pieces[Index].B) < 0.01)
		{
			Used[Index] = 1;
			continue;
		}
		Starts.emplace(KeyOf(Pieces[Index].A, 0, 0), Index);
	}
	const auto Next = [&](const FQuayPoint& End, bool bAlsoUsed) -> int64_t
	{
		int64_t Best = -1;
		double Nearest = 2.0;
		for (int64_t DX = -1; DX <= 1; ++DX)
		{
			for (int64_t DY = -1; DY <= 1; ++DY)
			{
				const auto Range = Starts.equal_range(KeyOf(End, DX, DY));
				for (auto It = Range.first; It != Range.second; ++It)
				{
					const double Way = QuayWay(End, Pieces[It->second].A);
					if ((bAlsoUsed || !Used[It->second]) && (Way < Nearest || (Way == Nearest && static_cast<int64_t>(It->second) < Best)))
					{
						Nearest = Way;
						Best = static_cast<int64_t>(It->second);
					}
				}
			}
		}
		return Best;
	};
	for (size_t Index = 0; Index < Pieces.size(); ++Index)
	{
		const int64_t After = Used[Index] ? -1 : Next(Pieces[Index].B, true);
		if (After >= 0)
		{
			Led[static_cast<size_t>(After)] = 1;
		}
	}
	std::vector<FShoreLine> Out;
	// Lines with a beginning first, what is left then are rings
	for (int Round = 0; Round < 2; ++Round)
	{
		for (size_t Index = 0; Index < Pieces.size(); ++Index)
		{
			if (Used[Index] || (Round == 0 && Led[Index]))
			{
				continue;
			}
			FShoreLine Line;
			Line.Points = { Pieces[Index].A, Pieces[Index].B };
			Used[Index] = 1;
			for (int64_t After = Next(Line.Points.back(), false); After >= 0; After = Next(Line.Points.back(), false))
			{
				Used[static_cast<size_t>(After)] = 1;
				Line.Points.push_back(Pieces[static_cast<size_t>(After)].B);
			}
			Line.bClosed = Line.Points.size() > 3 && QuayWay(Line.Points.front(), Line.Points.back()) < 2.0;
			if (Line.bClosed)
			{
				// Start at the point farthest from the first one, a ring has no line between its ends
				size_t Far = 0;
				for (size_t Point = 1; Point < Line.Points.size(); ++Point)
				{
					Far = QuayWay(Line.Points[0], Line.Points[Point]) > QuayWay(Line.Points[0], Line.Points[Far]) ? Point : Far;
				}
				Line.Points.pop_back();
				std::rotate(Line.Points.begin(), Line.Points.begin() + static_cast<std::ptrdiff_t>(Far % Line.Points.size()), Line.Points.end());
				Line.Points.push_back(Line.Points.front());
				size_t Middle = 0;
				for (size_t Point = 1; Point < Line.Points.size(); ++Point)
				{
					Middle = QuayWay(Line.Points[0], Line.Points[Point]) > QuayWay(Line.Points[0], Line.Points[Middle]) ? Point : Middle;
				}
				const auto Cut = Line.Points.begin() + static_cast<std::ptrdiff_t>(Middle);
				std::vector<FQuayPoint> First = StraightenShore(std::vector<FQuayPoint>(Line.Points.begin(), Cut + 1), Tolerance);
				const std::vector<FQuayPoint> Second = StraightenShore(std::vector<FQuayPoint>(Cut, Line.Points.end()), Tolerance);
				First.insert(First.end(), Second.begin() + 1, Second.end());
				Line.Points = First;
			}
			else
			{
				Line.Points = StraightenShore(Line.Points, Tolerance);
			}
			Out.push_back(Line);
		}
	}
	return Out;
}

using FShoreTest = std::function<bool(const FQuayPoint&)>;

/**
 * The parts of the shore that get a quay: inside the zone and on this map tile. Pieces also holds the shore of the tiles around it,
 * so both sides of a tile border decide the same. Where the shore leaves the zone for less than Bridge, the quay goes on.
 */
inline std::vector<FShoreLine> CutShore(const std::vector<FShorePiece>& Pieces, double Step, double Bridge, double Tolerance, const FShoreTest& IsInside, const FShoreTest& IsHere)
{
	std::vector<FShoreLine> Out;
	for (const FShoreLine& Shore : ChainShore(Pieces, 0.0))
	{
		struct FBit
		{
			FShorePiece Piece;
			double Length = 0.0;
			bool bInside = false;
			bool bHere = false;
		};
		std::vector<FBit> Bits;
		bool bAnyHere = false;
		for (size_t Index = 0; Index + 1 < Shore.Points.size(); ++Index)
		{
			const FQuayPoint& A = Shore.Points[Index];
			const FQuayPoint& B = Shore.Points[Index + 1];
			const double Length = QuayWay(A, B);
			const int Count = std::max(1, static_cast<int>(std::ceil(Length / Step)));
			const auto At = [&](double Part) { return FQuayPoint{ A.X + (B.X - A.X) * Part, A.Y + (B.Y - A.Y) * Part }; };
			for (int Number = 0; Number < Count; ++Number)
			{
				const FQuayPoint Middle = At((Number + 0.5) / Count);
				Bits.push_back({ { At(static_cast<double>(Number) / Count), At(static_cast<double>(Number + 1) / Count) }, Length / Count, IsInside(Middle), IsHere(Middle) });
				bAnyHere = bAnyHere || Bits.back().bHere;
			}
		}
		if (!bAnyHere)
		{
			continue;
		}
		const size_t Count = Bits.size();
		// Around a ring the first piece must not lie in the middle of a gap or of a wall
		const auto TurnTo = [&Bits, Count](const auto& IsStart)
		{
			for (size_t Index = 0; Index < Count; ++Index)
			{
				if (IsStart(Bits[(Index + Count - 1) % Count], Bits[Index]))
				{
					std::rotate(Bits.begin(), Bits.begin() + static_cast<std::ptrdiff_t>(Index), Bits.end());
					return;
				}
			}
		};
		if (Shore.bClosed)
		{
			TurnTo([](const FBit& Before, const FBit& Here) { return !Before.bInside && Here.bInside; });
		}
		for (size_t Index = 0; Index < Count;)
		{
			size_t End = Index;
			double Length = 0.0;
			while (End < Count && !Bits[End].bInside)
			{
				Length += Bits[End++].Length;
			}
			// Only between two walls
			const bool bBetween = (Index > 0 && End < Count) || (Shore.bClosed && Bits[0].bInside);
			for (size_t Gap = Index; bBetween && Length < Bridge && Gap < End; ++Gap)
			{
				Bits[Gap].bInside = true;
			}
			Index = std::max(End, Index + 1);
		}
		const auto IsWall = [](const FBit& Bit) { return Bit.bInside && Bit.bHere; };
		if (Shore.bClosed)
		{
			TurnTo([&IsWall](const FBit& Before, const FBit& Here) { return !IsWall(Before) && IsWall(Here); });
		}
		for (size_t Index = 0; Index < Count; ++Index)
		{
			if (!IsWall(Bits[Index]))
			{
				continue;
			}
			const size_t First = Index;
			std::vector<FShorePiece> Wall;
			while (Index < Count && IsWall(Bits[Index]))
			{
				Wall.push_back(Bits[Index++].Piece);
			}
			if (Shore.bClosed && Wall.size() == Count)
			{
				const std::vector<FShoreLine> Ring = ChainShore(Wall, Tolerance);
				Out.insert(Out.end(), Ring.begin(), Ring.end());
				break;
			}
			FShoreLine Line;
			Line.Points.push_back(Wall.front().A);
			for (const FShorePiece& Piece : Wall)
			{
				Line.Points.push_back(Piece.B);
			}
			Line.Points = StraightenShore(Line.Points, Tolerance);
			// At the border of the tile the neighbor goes on
			Line.bEndsAtStart = (First > 0 || Shore.bClosed) && !Bits[(First + Count - 1) % Count].bInside;
			Line.bEndsAtEnd = (Index < Count || Shore.bClosed) && !Bits[Index % Count].bInside;
			Out.push_back(Line);
		}
	}
	return Out;
}

/** How far the land reaches from a place on the shore until water comes again, at most Most. Into: direction into the land. */
inline double LandBehind(const std::vector<FShorePiece>& Pieces, const FQuayPoint& From, const FQuayPoint& Into, double Most)
{
	double Nearest = Most;
	for (const FShorePiece& Piece : Pieces)
	{
		const double WayX = Piece.B.X - Piece.A.X, WayY = Piece.B.Y - Piece.A.Y;
		const double Cross = Into.X * WayY - Into.Y * WayX;
		if (std::fabs(Cross) < 1e-9)
		{
			continue;
		}
		const double ToX = Piece.A.X - From.X, ToY = Piece.A.Y - From.Y;
		const double Distance = (ToX * WayY - ToY * WayX) / Cross;
		const double Part = (ToX * Into.Y - ToY * Into.X) / Cross;
		// The first meter is the shore itself, it is not quite straight
		if (Distance > 100.0 && Distance < Nearest && Part >= 0.0 && Part <= 1.0)
		{
			Nearest = Distance;
		}
	}
	return Nearest;
}

/** Free land in cm behind a place on the shore, given the direction into the land. */
using FQuayRoom = std::function<double(const FQuayPoint&, const FQuayPoint&)>;

/** How a dock differs from a plain quay. */
struct FQuayPaving
{
	/** So far the paving reaches behind the wall at a place, given the direction into the land. At most QuayReach. Empty: QuayDepth everywhere. */
	FQuayRoom Depth;
	/** Another quay stands here already with its wall and QuayDepth of paving: only the paving behind that. */
	bool bOnlyBehind = false;
};

/**
 * All parts of a quay along a line. Between two corners the modules are stretched a little so that they end where the wall ends.
 * Same line and seed, same quay.
 */
inline std::vector<FQuayPiece> LayoutQuay(const FKitRules& Kit, const FShoreLine& Line, int Seed, const FQuayRoom& Room, const FQuayPaving& Paving = {})
{
	std::vector<FQuayPiece> Out;
	const std::vector<FQuayPoint>& P = Line.Points;
	const int Last = static_cast<int>(P.size()) - 1;
	if (Last < 1)
	{
		return Out;
	}
	const auto TurnAt = [&](int Index)
	{
		if (Index > 0 && Index < Last)
		{
			return QuayTurn(P[static_cast<size_t>(Index - 1)], P[static_cast<size_t>(Index)], P[static_cast<size_t>(Index + 1)]);
		}
		return Line.bClosed ? QuayTurn(P[static_cast<size_t>(Last - 1)], P[0], P[1]) : 0.0;
	};
	// Points where a module begins or ends
	std::vector<FQuayPoint> Nodes = { P[0] };
	int Start = 0;
	while (Start < Last)
	{
		int End = Start + 1;
		double Length = QuayWay(P[static_cast<size_t>(Start)], P[static_cast<size_t>(End)]);
		while (End < Last && std::fabs(TurnAt(End)) <= QuayCornerAngle)
		{
			Length += QuayWay(P[static_cast<size_t>(End)], P[static_cast<size_t>(End + 1)]);
			++End;
		}
		const int Count = std::max(1, static_cast<int>(std::floor(Length / Kit.Width + 0.5)));
		int At = Start;
		double Passed = 0.0;
		for (int Index = 1; Index < Count; ++Index)
		{
			const double Wanted = Length * Index / Count;
			double Here = QuayWay(P[static_cast<size_t>(At)], P[static_cast<size_t>(At + 1)]);
			while (At + 1 < End && Passed + Here < Wanted)
			{
				Passed += Here;
				++At;
				Here = QuayWay(P[static_cast<size_t>(At)], P[static_cast<size_t>(At + 1)]);
			}
			const FQuayPoint& A = P[static_cast<size_t>(At)];
			const FQuayPoint& B = P[static_cast<size_t>(At + 1)];
			const double Part = std::clamp((Wanted - Passed) / std::max(Here, 1e-6), 0.0, 1.0);
			Nodes.push_back({ A.X + (B.X - A.X) * Part, A.Y + (B.Y - A.Y) * Part });
		}
		Nodes.push_back(P[static_cast<size_t>(End)]);
		Start = End;
	}
	const int Count = static_cast<int>(Nodes.size()) - 1;
	const auto Bend = [&](int Index)
	{
		if (Index > 0 && Index < Count)
		{
			return QuayTurn(Nodes[static_cast<size_t>(Index - 1)], Nodes[static_cast<size_t>(Index)], Nodes[static_cast<size_t>(Index + 1)]);
		}
		return Line.bClosed ? QuayTurn(Nodes[static_cast<size_t>(Count - 1)], Nodes[0], Nodes[1]) : 0.0;
	};
	const auto Put = [&](ESlot Slot, double X, double Y, double Z, double Yaw, double Along, double Depth)
	{
		Out.push_back({ Slot, X, Y, Z, Yaw, Along, Depth, Hash01(static_cast<int64_t>(Out.size()), Seed, 23) });
	};
	// Deeper paving overlaps with more of its neighbors at a corner. All levels stay above the ground below
	const int Levels = Paving.Depth ? std::max(4, 2 * static_cast<int>(std::ceil(QuayReach / Kit.Width))) : 4;
	const double Level = std::min(1.0, 9.0 / Levels);
	for (int Index = 0; Index < Count; ++Index)
	{
		const FQuayPoint& A = Nodes[static_cast<size_t>(Index)];
		const FQuayPoint& B = Nodes[static_cast<size_t>(Index + 1)];
		const double Length = QuayWay(A, B);
		if (Length < 1.0)
		{
			continue;
		}
		const double TX = (B.X - A.X) / Length, TY = (B.Y - A.Y) / Length;
		// The front looks to the water, the right side of the module to the next one
		const double Yaw = std::atan2(-TX, TY);
		const double X = (A.X + B.X) * 0.5, Y = (A.Y + B.Y) * 0.5;
		const double Along = Length / Kit.Width;
		const double Before = Bend(Index), After = Bend(Index + 1);
		// A ladder that is stretched too much looks wrong
		const bool bOther = Along > 0.75 && Along < 1.3 && Hash01(Index, Seed, 5) < 0.2;
		if (!Paving.bOnlyBehind)
		{
			Put(bOther ? ESlot::QuayWallB : ESlot::QuayWall, X, Y, Kit.Height, Yaw, Along, 1.0);
		}
		if (!Paving.bOnlyBehind && Along > 0.6 && Index % 3 == 1)
		{
			Put(ESlot::QuayTop, X, Y, Kit.Height, Yaw, 1.0, 1.0);
		}
		if (!Paving.bOnlyBehind && std::fabs(Before) > QuayCornerAngle)
		{
			Put(ESlot::QuayCorner, A.X, A.Y, Kit.Height, Yaw - Before * 0.5, 1.0, 1.0);
		}
		const FQuayPoint Into{ -TY, TX };
		// On a pointed headland the land is narrower at one end of a module than at the other, so it is looked at in strips
		const int Strips = std::max(1, static_cast<int>(std::ceil(Length / QuayStrip)));
		std::vector<double> Free;
		std::vector<double> Reach;
		for (int Number = 0; Number <= Strips; ++Number)
		{
			const double Place = Length * std::clamp(static_cast<double>(Number) / Strips, 0.01, 0.99);
			const FQuayPoint From{ A.X + TX * Place, A.Y + TY * Place };
			double Here = std::min(QuayReach * 2.0, Room(From, Into));
			Reach.push_back(Paving.Depth ? std::clamp(Paving.Depth(From, Into), QuayDepth, QuayReach) : QuayDepth);
			// Right at a sharp tip the other wall is too close for Room
			const double FromA = Before > 1.5708 ? Place * std::tan(3.14159265 - Before) : 1000.0;
			const double FromB = After > 1.5708 ? (Length - Place) * std::tan(3.14159265 - After) : 1000.0;
			Here = FromA < 150.0 ? std::min(Here, FromA) : Here;
			Here = FromB < 150.0 ? std::min(Here, FromB) : Here;
			Free.push_back(Here);
		}
		// Where water comes again behind it, the other side covers its own half
		const auto DepthOf = [&Free, &Reach](int Number)
		{
			const double Low = std::min(Free[static_cast<size_t>(Number)], Free[static_cast<size_t>(Number + 1)]);
			const double High = std::max(Free[static_cast<size_t>(Number)], Free[static_cast<size_t>(Number + 1)]);
			const double Most = std::min(Reach[static_cast<size_t>(Number)], Reach[static_cast<size_t>(Number + 1)]);
			const double Wanted = High < QuayReach * 2.0 ? High * 0.5 + 10.0 : Most;
			return Low < QuayReach * 2.0 ? std::max(Low * 0.5 + 10.0, std::min(Wanted, Low + 30.0)) : Most;
		};
		const double DeepAtA = DepthOf(0), DeepAtB = DepthOf(Strips - 1);
		for (int First = 0; First < Strips;)
		{
			double Least = DepthOf(First), Deep = Least;
			int Next = First + 1;
			for (; Next < Strips; ++Next)
			{
				const double Here = DepthOf(Next);
				if (std::max(Deep, Here) > std::min(Least, Here) * 1.1)
				{
					break;
				}
				Least = std::min(Least, Here);
				Deep = std::max(Deep, Here);
			}
			const double Wide = Length * (Next - First) / Strips, Middle = Length * (Next + First) / Strips * 0.5;
			// A little below the paving that is there already, so no gap opens between them
			const double Begin = Paving.bOnlyBehind ? QuayDepth - 20.0 : 0.0;
			if (Paving.bOnlyBehind && Deep < QuayDepth + 50.0)
			{
				First = Next;
				continue;
			}
			const int Rows = std::max(1, static_cast<int>(std::ceil((Deep - Begin) / Kit.Width - 0.25)));
			const double Row = (Deep - Begin) / Rows;
			for (int Number = 0; Number < Rows; ++Number)
			{
				// In a bay the paving of two walls drifts apart towards the land, there it is wider
				const double Far = Begin + (Number + 1) * Row;
				const double Left = Before < 0.0 && First == 0 ? Far * std::tan(std::min(-Before, 1.5708) * 0.5) : 0.0;
				const double Right = After < 0.0 && Next == Strips ? Far * std::tan(std::min(-After, 1.5708) * 0.5) : 0.0;
				const double Shift = Middle + (Right - Left) * 0.5;
				const double Back = Begin + Number * Row;
				// Paving that overlaps lies a little lower each time, otherwise it would flicker
				Put(ESlot::QuayDeck, A.X + TX * Shift + Into.X * Back, A.Y + TY * Shift + Into.Y * Back, Kit.Height - 1.0 - Index % Levels * Level, Yaw, (Wide + Left + Right) / Kit.Width, Row / Kit.Width);
			}
			First = Next;
		}
		// Where the quay ends, a wall runs back into the land as far as the paving
		const auto Close = [&](const FQuayPoint& At, double Side, double Deep)
		{
			const int Walls = std::max(1, static_cast<int>(std::floor(Deep / Kit.Width + 0.5)));
			const double Long = Deep / Walls;
			for (int Number = 0; Number < Walls; ++Number)
			{
				const double Back = (Number + 0.5) * Long;
				Put(ESlot::QuayWall, At.X + Into.X * Back, At.Y + Into.Y * Back, Kit.Height, std::atan2(TY * Side, TX * Side), Long / Kit.Width, 1.0);
			}
			Put(ESlot::QuayCorner, At.X, At.Y, Kit.Height, std::atan2(TY * Side - TX, TX * Side + TY), 1.0, 1.0);
		};
		if (!Paving.bOnlyBehind && Line.bEndsAtStart && Index == 0)
		{
			Close(A, -1.0, DeepAtA);
		}
		if (!Paving.bOnlyBehind && Line.bEndsAtEnd && Index == Count - 1)
		{
			Close(B, 1.0, DeepAtB);
		}
	}
	return Out;
}

/** A piece of quay that shows everything: a bay, a headland and a wall of Wide modules between them. Its front looks to +X. */
inline FShoreLine SampleShore(double Width, int Wide)
{
	const double Half = Wide * Width * 0.5, Side = Width * 3.0;
	return { { { -Side, -Half - Side }, { -Side, -Half }, { 0.0, -Half }, { 0.0, Half }, { -Side, Half } }, false };
}
}
