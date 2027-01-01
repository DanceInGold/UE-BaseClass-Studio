// Finds the shore that people have built: straight edges that meet in corners, as at basins, piers and river quays. Beaches, cliffs and
// marshes wind, or run straight for miles without a single corner. Plain C++ without engine types, scripts/test/quay-finder.cpp tests it.
#pragma once

#include "DockLayout.h"

#include <algorithm>
#include <array>

namespace BcsLiving
{
/** What counts as a quay. Lengths in cm on the ground, the map stretches them towards the poles. */
struct FQuayFinderRules
{
	/** Bends of the shore smaller than this do not matter. */
	double Tolerance = 200.0;
	/** An edge this long is straight on purpose, if there are enough of them. */
	double Straight = 3500.0;
	/** Both sides of a corner are at least this long. */
	double CornerSide = 2500.0;
	/** Sharper than this it is a corner. Radians. */
	double CornerAngle = 0.7;
	/** So far to both sides an edge looks at its neighbors. */
	double Window = 35000.0;
	/** This part of the shore around has to be straight. */
	double Share = 0.6;
	/** And so many corners have to be there. */
	int Corners = 2;
	/** One of the corners is at most this far away, or land lies across the water as in a basin. A dike beside a harbour has neither. */
	double NearCorner = 12000.0;
	double Basin = 40000.0;
	/** No beach is straight for so long: a container quay, also without corners. */
	double Long = 100000.0;
	/** So far around a harbour every straight edge is built, one that ends in a corner or is at least as long as LongBeside. */
	double Harbour = 60000.0;
	double LongBeside = 15000.0;
	/** Two straight edges of this length that meet in a corner are a harbour by themselves. */
	double Meeting = 10000.0;
	/** A rounded corner turns within this length. */
	double Round = 4000.0;
	/** And around a harbour every shore with so little land behind it or so little water before it: moles and narrow basins, also bent ones. */
	double Mole = 8000.0;
	double Channel = 10000.0;
	/** Between two quays everything is built that is not longer than this: round heads of piers, ramps, locks. */
	double Filled = 15000.0;
	/** Shorter quays are left out, and gaps up to this length are closed. */
	double Shortest = 6000.0;
	double Gap = 3000.0;
	/** Land that is narrower and not longer than this is a groyne on a beach or a small jetty. It says nothing about the shore behind it. */
	double GroyneWidth = 2500.0;
	double GroyneLength = 25000.0;
};

/** The same shore without groynes. */
inline std::vector<FQuayPoint> CutGroynes(const std::vector<FQuayPoint>& Points, double Width, double Length)
{
	std::vector<FQuayPoint> Out;
	for (size_t Index = 0; Index < Points.size(); ++Index)
	{
		Out.push_back(Points[Index]);
		const FQuayPoint& From = Points[Index];
		double Way = 0.0, Area = 0.0;
		size_t End = 0;
		for (size_t Next = Index + 1; Next < Points.size() && Way < Length * 2.0 + Width; ++Next)
		{
			const FQuayPoint& A = Points[Next - 1];
			const FQuayPoint& B = Points[Next];
			Way += QuayWay(A, B);
			// Above 0 as at a headland, see QuayTurn: the land lies inside
			Area += (A.X - From.X) * (B.Y - From.Y) - (A.Y - From.Y) * (B.X - From.X);
			const double Across = QuayWay(From, B);
			if (Across < Width && Way > Across * 3.0 && Way > Width && Area > 0.0)
			{
				End = Next;
			}
		}
		if (End > Index && End + 1 < Points.size())
		{
			Index = End - 1;
		}
	}
	return Out;
}

/** How far houses and harbours of a town reach from its middle, in cm on the ground. */
inline double TownReach(double Population)
{
	return Limit(std::sqrt(std::max(Population, 0.0) / (3.14159265 * 2000.0)) * 100000.0 + 100000.0, 150000.0, 2000000.0);
}

/** How far water or land reaches from a place on the shore, at most Most. Counts only where it really ends: the shore right at the place winds a little to both sides. */
inline double ReachTo(const std::vector<FShorePiece>& Shore, const FQuayPoint& From, const FQuayPoint& Into, double Most, bool bWater)
{
	double Nearest = Most;
	const FQuayPoint End{ From.X + Into.X * Most, From.Y + Into.Y * Most };
	const double LowX = std::min(From.X, End.X), HighX = std::max(From.X, End.X), LowY = std::min(From.Y, End.Y), HighY = std::max(From.Y, End.Y);
	for (const FShorePiece& Piece : Shore)
	{
		// Nearly all pieces lie far away
		if ((Piece.A.X < LowX && Piece.B.X < LowX) || (Piece.A.X > HighX && Piece.B.X > HighX) || (Piece.A.Y < LowY && Piece.B.Y < LowY) || (Piece.A.Y > HighY && Piece.B.Y > HighY))
		{
			continue;
		}
		const double WayX = Piece.B.X - Piece.A.X, WayY = Piece.B.Y - Piece.A.Y;
		// Above 0 the way crosses from the land into the water, the land lies to the right of every piece
		const double Cross = Into.X * WayY - Into.Y * WayX;
		if (std::fabs(Cross) < 1e-9 || (Cross > 0.0) == bWater)
		{
			continue;
		}
		const double ToX = Piece.A.X - From.X, ToY = Piece.A.Y - From.Y;
		const double Distance = (ToX * WayY - ToY * WayX) / Cross;
		const double Part = (ToX * Into.Y - ToY * Into.X) / Cross;
		if (Distance > 1.0 && Distance < Nearest && Part >= 0.0 && Part <= 1.0)
		{
			Nearest = Distance;
		}
	}
	return Nearest;
}

/**
 * The built parts of the shore. Pieces: with the land on the right, also the shore Window around the places that matter, otherwise their
 * edges look different from the next place. Stretch: how much larger the map is than the ground. Fits: in a town and low above the sea.
 */
inline std::vector<FShoreLine> FindQuays(const std::vector<FShorePiece>& Pieces, double Stretch, const FShoreTest& Fits, const FQuayFinderRules& Rules = {})
{
	struct FEdge
	{
		FQuayPoint A;
		FQuayPoint B;
		double Length = 0.0;
		/** A corner between this edge and the next one. */
		bool bCorner = false;
		bool bQuay = false;
		/** Straight enough for a quay if a harbour is near. */
		bool bMaybe = false;
		/** Nothing but straight, without a corner: may be a beach too, so it has to go on from another quay. */
		bool bOnlyStraight = false;
	};
	struct FChain
	{
		FShoreLine Shore;
		std::vector<FEdge> Edges;
	};
	std::vector<FChain> Chains;
	// What is surely a quay, over the whole shore
	std::vector<FShorePiece> Sure;
	for (const FShoreLine& Found : ChainShore(Pieces, Rules.Tolerance * Stretch))
	{
		FShoreLine Shore = Found;
		Shore.Points = StraightenShore(CutGroynes(Found.Points, Rules.GroyneWidth * Stretch, Rules.GroyneLength * Stretch), Found.bClosed ? 0.0 : Rules.Tolerance * Stretch);
		std::vector<FEdge> Edges;
		for (size_t Index = 0; Index + 1 < Shore.Points.size(); ++Index)
		{
			Edges.push_back({ Shore.Points[Index], Shore.Points[Index + 1], QuayWay(Shore.Points[Index], Shore.Points[Index + 1]) / Stretch });
		}
		const int Count = static_cast<int>(Edges.size());
		const auto Next = [Count, &Shore](int Index, int Step)
		{
			const int Here = Index + Step;
			return Shore.bClosed ? (Here + Count) % Count : Here < Count ? Here : -1;
		};
		for (int Index = 0; Index < Count; ++Index)
		{
			FEdge& Edge = Edges[static_cast<size_t>(Index)];
			const int After = Next(Index, 1);
			Edge.bCorner = After >= 0 && After != Index && Edge.Length >= Rules.CornerSide && Edges[static_cast<size_t>(After)].Length >= Rules.CornerSide
				&& std::fabs(QuayTurn(Edge.A, Edge.B, Edges[static_cast<size_t>(After)].B)) > Rules.CornerAngle;
		}
		for (int Index = 0; Index < Count; ++Index)
		{
			FEdge& Edge = Edges[static_cast<size_t>(Index)];
			double Whole = Edge.Length, Straight = Edge.Length >= Rules.Straight ? Edge.Length : 0.0;
			double ToCorner = Rules.Window;
			int Corners = 0;
			for (const int Step : { -1, 1 })
			{
				double Way = 0.0;
				int Here = Index;
				for (int Seen = 1; Seen < Count && Way < Rules.Window; ++Seen)
				{
					const int Before = Here;
					Here = Next(Here, Step);
					if (Here < 0)
					{
						break;
					}
					if (Edges[static_cast<size_t>(Step > 0 ? Before : Here)].bCorner)
					{
						++Corners;
						ToCorner = std::min(ToCorner, Way);
					}
					const double Part = std::min(Edges[static_cast<size_t>(Here)].Length, Rules.Window - Way);
					Way += Part;
					Whole += Part;
					Straight += Edges[static_cast<size_t>(Here)].Length >= Rules.Straight ? Part : 0.0;
				}
			}
			const FQuayPoint Middle{ (Edge.A.X + Edge.B.X) * 0.5, (Edge.A.Y + Edge.B.Y) * 0.5 };
			const double Way = std::max(QuayWay(Edge.A, Edge.B), 1.0);
			const FQuayPoint ToWater{ (Edge.B.Y - Edge.A.Y) / Way, (Edge.A.X - Edge.B.X) / Way };
			const bool bBuilt = Straight >= Whole * Rules.Share && Corners >= Rules.Corners
				&& (ToCorner <= Rules.NearCorner || LandBehind(Pieces, Middle, ToWater, Rules.Basin * Stretch) < Rules.Basin * Stretch);
			const bool bFits = Fits(Middle);
			Edge.bQuay = (bBuilt || Edge.Length >= Rules.Long) && bFits;
			// How much the shore turns right after both ends
			double Turned = 0.0;
			bool bMeeting = false;
			for (const int Step : { -1, 1 })
			{
				double Turn = 0.0, Far = 0.0;
				int Here = Index;
				while (Far < Rules.Round)
				{
					const int Before = Here;
					Here = Next(Here, Step);
					if (Here < 0 || Here == Index)
					{
						break;
					}
					const FEdge& One = Edges[static_cast<size_t>(Step > 0 ? Before : Here)];
					const FEdge& Two = Edges[static_cast<size_t>(Step > 0 ? Here : Before)];
					Turn += QuayTurn(One.A, One.B, Two.B);
					Turned = std::max(Turned, std::fabs(Turn));
					bMeeting = bMeeting || (std::fabs(Turn) > Rules.CornerAngle && Edges[static_cast<size_t>(Here)].Length >= Rules.Meeting);
					Far += Edges[static_cast<size_t>(Here)].Length;
				}
			}
			const bool bStraight = Edge.Length >= Rules.LongBeside || (Edge.Length >= Rules.Straight && Turned > Rules.CornerAngle);
			const bool bNarrow = ReachTo(Pieces, Middle, { -ToWater.X, -ToWater.Y }, Rules.Mole * Stretch, false) < Rules.Mole * Stretch
				|| ReachTo(Pieces, Middle, ToWater, Rules.Channel * Stretch, true) < Rules.Channel * Stretch;
			Edge.bMaybe = bFits && !Edge.bQuay && (bStraight || bNarrow);
			Edge.bOnlyStraight = Edge.bMaybe && !bNarrow && Turned <= Rules.CornerAngle;
			bMeeting = bMeeting && Edge.Length >= Rules.Meeting;
			Edge.bQuay = Edge.bQuay || (bMeeting && bFits);
			if (bFits && (bBuilt || bMeeting))
			{
				Sure.push_back({ Edge.A, Edge.B });
			}
		}
		Chains.push_back({ Shore, Edges });
	}
	const auto IsNearSure = [&Sure, Near = Rules.Harbour * Stretch](const FQuayPoint& Place)
	{
		return std::any_of(Sure.begin(), Sure.end(), [&Place, Near](const FShorePiece& Piece) { return WayToShore({ Piece }, Place) < Near; });
	};
	std::vector<FShoreLine> Out;
	for (FChain& Chain : Chains)
	{
		const FShoreLine& Shore = Chain.Shore;
		std::vector<FEdge>& Edges = Chain.Edges;
		const int Count = static_cast<int>(Edges.size());
		for (FEdge& Edge : Edges)
		{
			if (Edge.bMaybe && !Edge.bQuay)
			{
				Edge.bQuay = IsNearSure(Edge.A) || IsNearSure(Edge.B);
			}
		}
		// Lines of edges that belong together. A ring starts after an edge without a quay
		int First = 0;
		while (Shore.bClosed && First < Count && Edges[static_cast<size_t>(First)].bQuay)
		{
			++First;
		}
		const bool bAll = First == Count;
		FShoreLine Line;
		double Length = 0.0, Missing = 0.0;
		bool bHarbour = false;
		std::vector<FQuayPoint> Between;
		const auto Close = [&]
		{
			if (bHarbour && Length >= Rules.Shortest)
			{
				Out.push_back(Line);
			}
			Line = {};
			Between.clear();
			Length = Missing = 0.0;
			bHarbour = false;
		};
		for (int Number = 0; Number < Count; ++Number)
		{
			const FEdge& Edge = Edges[static_cast<size_t>((bAll ? Number : First + Number) % Count)];
			if (!Edge.bQuay)
			{
				Missing += Edge.Length;
				Between.push_back(Edge.B);
				if (Missing > Rules.Filled)
				{
					Close();
				}
				continue;
			}
			if (Line.Points.empty())
			{
				Line.Points.push_back(Edge.A);
			}
			else
			{
				Line.Points.insert(Line.Points.end(), Between.begin(), Between.end());
				Length += Missing;
			}
			Between.clear();
			Missing = 0.0;
			Line.Points.push_back(Edge.B);
			Length += Edge.Length;
			bHarbour = bHarbour || !Edge.bOnlyStraight;
		}
		Line.bClosed = bAll && Shore.bClosed;
		Close();
	}
	return Out;
}

/**
 * The shore itself along the quays of FindQuays, whose edges are straighter than it. Around a pier that was left out there
 * the wall goes on, so it has no holes at both of its sides.
 */
inline std::vector<FShorePiece> ShoreAlong(const std::vector<FShoreLine>& Quays, const std::vector<FShorePiece>& Pieces, double Stretch, const FQuayFinderRules& Rules = {})
{
	constexpr double Step = 250.0;
	constexpr double Tolerance = 50.0;
	const double Near = (Rules.Tolerance + 100.0) * std::max(Stretch, 1.0) + 200.0;
	std::vector<FShorePiece> Edges, Out;
	AppendShore(Quays, Edges);
	// Only edges whose boxes touch are measured, a large harbour has thousands of pieces
	const auto Around = [&Edges, Near](const FQuayPoint& A, const FQuayPoint& B)
	{
		std::vector<FShorePiece> Some;
		for (const FShorePiece& Edge : Edges)
		{
			if (std::max(A.X, B.X) > std::min(Edge.A.X, Edge.B.X) - Near && std::min(A.X, B.X) < std::max(Edge.A.X, Edge.B.X) + Near
				&& std::max(A.Y, B.Y) > std::min(Edge.A.Y, Edge.B.Y) - Near && std::min(A.Y, B.Y) < std::max(Edge.A.Y, Edge.B.Y) + Near)
			{
				Some.push_back(Edge);
			}
		}
		return Some;
	};
	for (const FShoreLine& Shore : ChainShore(Pieces, 0.0))
	{
		std::vector<FQuayPoint> Points;
		std::vector<bool> Bits;
		for (size_t Index = 0; Index + 1 < Shore.Points.size(); ++Index)
		{
			const FQuayPoint& A = Shore.Points[Index];
			const FQuayPoint& B = Shore.Points[Index + 1];
			const int Count = std::max(1, static_cast<int>(std::ceil(QuayWay(A, B) / Step)));
			const std::vector<FShorePiece> Some = Around(A, B);
			for (int Number = 0; Number < Count; ++Number)
			{
				Points.push_back({ A.X + (B.X - A.X) * Number / Count, A.Y + (B.Y - A.Y) * Number / Count });
				Bits.push_back(!Some.empty() && WayToShore(Some, Points.back()) < Near);
			}
		}
		if (!Shore.bClosed)
		{
			Points.push_back(Shore.Points.back());
			Bits.push_back(WayToShore(Edges, Points.back()) < Near);
		}
		const size_t First = static_cast<size_t>(std::find(Bits.begin(), Bits.end(), true) - Bits.begin());
		if (First == Bits.size())
		{
			continue;
		}
		if (Shore.bClosed)
		{
			// Around a ring it starts and ends on the same quay
			std::rotate(Points.begin(), Points.begin() + static_cast<std::ptrdiff_t>(First), Points.end());
			std::rotate(Bits.begin(), Bits.begin() + static_cast<std::ptrdiff_t>(First), Bits.end());
			Points.push_back(Points.front());
			Bits.push_back(true);
		}
		std::vector<FQuayPoint> Line;
		const auto Close = [&Line, &Out]()
		{
			const std::vector<FQuayPoint> Wall = StraightenShore(Line, Tolerance);
			for (size_t Index = 0; Index + 1 < Wall.size(); ++Index)
			{
				Out.push_back({ Wall[Index], Wall[Index + 1] });
			}
			Line.clear();
		};
		size_t Last = Points.size();
		for (size_t Index = 0; Index < Points.size(); ++Index)
		{
			if (!Bits[Index])
			{
				continue;
			}
			if (Last < Points.size() && Index > Last + 1)
			{
				double Length = 0.0;
				for (size_t Gap = Last; Gap < Index; ++Gap)
				{
					Length += QuayWay(Points[Gap], Points[Gap + 1]);
				}
				const bool bPier = QuayWay(Points[Last], Points[Index]) < (Rules.GroyneWidth + Rules.Gap) * Stretch && Length < (Rules.GroyneLength * 2.0 + Rules.GroyneWidth) * Stretch;
				if (bPier || Length < 4000.0)
				{
					Line.insert(Line.end(), Points.begin() + static_cast<std::ptrdiff_t>(Last) + 1, Points.begin() + static_cast<std::ptrdiff_t>(Index));
				}
				else
				{
					Close();
				}
			}
			Line.push_back(Points[Index]);
			Last = Index;
		}
		Close();
	}
	return Out;
}

/** The part of an edge inside a square from Low to Low + Size in both directions, in cm. False: nothing of it. Neighboring squares share nothing. */
inline bool ClipToSquare(FShorePiece& Edge, const FQuayPoint& Low, double Size)
{
	const double WayX = Edge.B.X - Edge.A.X, WayY = Edge.B.Y - Edge.A.Y;
	double From = 0.0, To = 1.0;
	const auto Cut = [&From, &To](double Way, double Room, bool bMine)
	{
		// Room is how far the start lies inside of this side, Way how much the edge moves towards it
		if (std::fabs(Way) < 1e-9)
		{
			// Right on the line between two squares it belongs to the one in the north or east
			return Room > 0.0 || (bMine && Room == 0.0);
		}
		const double At = Room / Way;
		(Way > 0.0 ? To : From) = Way > 0.0 ? std::min(To, At) : std::max(From, At);
		return From < To;
	};
	if (!Cut(-WayX, Edge.A.X - Low.X, true) || !Cut(WayX, Low.X + Size - Edge.A.X, false) || !Cut(-WayY, Edge.A.Y - Low.Y, true) || !Cut(WayY, Low.Y + Size - Edge.A.Y, false))
	{
		return false;
	}
	const FQuayPoint Start = Edge.A;
	Edge = { { Start.X + WayX * From, Start.Y + WayY * From }, { Start.X + WayX * To, Start.Y + WayY * To } };
	return QuayWay(Edge.A, Edge.B) > 1.0;
}

/** The ground that belongs to one edge of a quay: a strip of water, and land as far as it goes without coming near another shore. Four corners in order.
 *  It reaches around corners and a little beyond the last wall, so no beach of the neighbor lies before it. */
inline std::array<FQuayPoint, 4> QuayGround(const FShorePiece& Edge, const std::vector<FShorePiece>& Shore)
{
	// Behind the paving the land of the map slowly begins again, farther away than this hardly anything of the level ground is left
	constexpr double MostLand = 30000.0;
	constexpr double MostWater = 3000.0;
	const double Long = std::max(QuayWay(Edge.A, Edge.B), 1.0);
	const double TX = (Edge.B.X - Edge.A.X) / Long, TY = (Edge.B.Y - Edge.A.Y) / Long;
	double Land = MostLand * 2.0, Water = MostWater * 2.0;
	for (const double Part : { 0.05, 0.5, 0.95 })
	{
		const FQuayPoint Here{ Edge.A.X + (Edge.B.X - Edge.A.X) * Part, Edge.A.Y + (Edge.B.Y - Edge.A.Y) * Part };
		Land = std::min(Land, ReachTo(Shore, Here, { -TY, TX }, MostLand * 2.0, false));
		Water = std::min(Water, ReachTo(Shore, Here, { TY, -TX }, MostWater * 2.0, true));
	}
	// The other shore may be a beach, it keeps 30 m. On a pier each side takes its half
	Land = std::min(MostLand, std::max(Land * 0.5, Land - 3000.0));
	Water = std::min(MostWater, Water * 0.5);
	const FQuayPoint A{ Edge.A.X - TX * MostWater, Edge.A.Y - TY * MostWater }, B{ Edge.B.X + TX * MostWater, Edge.B.Y + TY * MostWater };
	return { { { A.X + TY * Water, A.Y - TX * Water }, { B.X + TY * Water, B.Y - TX * Water }, { B.X - TY * Land, B.Y + TX * Land }, { A.X - TY * Land, A.Y + TX * Land } } };
}
}
