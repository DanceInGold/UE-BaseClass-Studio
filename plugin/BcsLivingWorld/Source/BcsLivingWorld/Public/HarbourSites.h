// Where harbours fit along a shore: straight pieces with open water before them and land behind. Plain C++ without engine types,
// scripts/test/building-kit.cpp tests it.
#pragma once

#include "DockLayout.h"

namespace BcsLiving
{
/** What a harbour needs, in cm. */
struct FHarbourRules
{
	/** At most so many harbours. */
	int Most = 1;
	double LeastLength = 12000.0;
	double MostLength = 40000.0;
	/** The shore stays this close to a straight line. */
	double Bend = 1000.0;
	/** Open water before the whole length. */
	double Water = BigCraneWater;
	double Land = 5000.0;
	/** Between the ends of two harbours. */
	double Gap = 12000.0;
	/** Middle and size of the area. The first harbour stands near the middle, the others spread over the area. */
	FQuayPoint Middle;
	double Radius = 100000.0;
};

/** A place for a harbour. X and Y: middle of the front, Yaw: to the water, in radians. */
struct FHarbourSite
{
	double X = 0.0;
	double Y = 0.0;
	double Yaw = 0.0;
	double Length = 0.0;
	/** Open water before it, at most three times what it needs. */
	double Water = 0.0;
};

/** Finds the pieces of the shore along a way without looking at all of them. */
class FShoreIndex
{
public:
	explicit FShoreIndex(const std::vector<FShorePiece>& InPieces) : Pieces(InPieces)
	{
		for (size_t Index = 0; Index < Pieces.size(); ++Index)
		{
			const FShorePiece& Piece = Pieces[Index];
			const int Count = 1 + static_cast<int>(QuayWay(Piece.A, Piece.B) / (Cell * 0.5));
			for (int Step = 0; Step <= Count; ++Step)
			{
				std::vector<size_t>& List = Cells[KeyOf(Piece.A.X + (Piece.B.X - Piece.A.X) * Step / Count, Piece.A.Y + (Piece.B.Y - Piece.A.Y) * Step / Count, 0, 0)];
				if (List.empty() || List.back() != Index)
				{
					List.push_back(Index);
				}
			}
		}
	}

	/** How far it is from a place in this direction until the shore comes, at most Most. */
	double WayTo(const FQuayPoint& From, const FQuayPoint& Into, double Most) const
	{
		for (double Way = 0.0; Way <= Most + Cell; Way += Cell)
		{
			std::vector<FShorePiece> Near;
			for (int DX = -1; DX <= 1; ++DX)
			{
				for (int DY = -1; DY <= 1; ++DY)
				{
					const auto Found = Cells.find(KeyOf(From.X + Into.X * Way, From.Y + Into.Y * Way, DX, DY));
					if (Found != Cells.end())
					{
						for (const size_t Index : Found->second)
						{
							Near.push_back(Pieces[Index]);
						}
					}
				}
			}
			const double Here = LandBehind(Near, From, Into, Most);
			if (Here < Most)
			{
				return Here;
			}
		}
		return Most;
	}

private:
	static constexpr double Cell = 5000.0;
	const std::vector<FShorePiece>& Pieces;
	std::unordered_map<int64_t, std::vector<size_t>> Cells;

	static int64_t KeyOf(double X, double Y, int DX, int DY)
	{
		return (static_cast<int64_t>(std::floor(X / Cell)) + DX) * 4294967311LL + static_cast<int64_t>(std::floor(Y / Cell)) + DY;
	}
};

/**
 * The best places for harbours, the first one near the middle of the area. Mine: the shore where a harbour may stand. All: also the shore
 * around it, because the other bank counts. The same shore always gives the same places.
 */
inline std::vector<FHarbourSite> FindHarbourSites(const std::vector<FShorePiece>& Mine, const std::vector<FShorePiece>& All, const FHarbourRules& Rules)
{
	constexpr double Step = 1200.0;
	const FShoreIndex Index(All);
	std::vector<FHarbourSite> Found;
	for (const FShoreLine& Line : ChainShore(Mine, 50.0))
	{
		const int Count = static_cast<int>(ShoreLength(Line) / Step);
		std::vector<FQuayPoint> Points;
		for (int Number = 0; Number <= Count; ++Number)
		{
			Points.push_back(PlaceOnShore(Line, Number * Step));
		}
		const auto IsStraight = [&Points, &Rules](int First, int Last)
		{
			const FQuayPoint& A = Points[static_cast<size_t>(First)];
			const FQuayPoint& B = Points[static_cast<size_t>(Last)];
			const double Length = QuayWay(A, B);
			if (Length < (Last - First) * Step * 0.9)
			{
				return false;
			}
			for (int Number = First + 1; Number < Last; ++Number)
			{
				const FQuayPoint& Here = Points[static_cast<size_t>(Number)];
				if (std::fabs((Here.X - A.X) * (B.Y - A.Y) - (Here.Y - A.Y) * (B.X - A.X)) > Rules.Bend * Length)
				{
					return false;
				}
			}
			return true;
		};
		const int Least = std::max(1, static_cast<int>(std::ceil(Rules.LeastLength / Step)));
		const int Longest = std::max(Least, static_cast<int>(Rules.MostLength / Step));
		for (int First = 0; First + Least <= Count;)
		{
			int Last = First + Least;
			if (!IsStraight(First, Last))
			{
				++First;
				continue;
			}
			while (Last < Count && Last - First < Longest && IsStraight(First, Last + 1))
			{
				++Last;
			}
			// Without room before or behind a part of it, the rest may still be long enough
			const FQuayPoint& A = Points[static_cast<size_t>(First)];
			const FQuayPoint& B = Points[static_cast<size_t>(Last)];
			const double Length = QuayWay(A, B), OutX = (B.Y - A.Y) / Length, OutY = -(B.X - A.X) / Length;
			double Water = Rules.Water * 3.0;
			int Blocked = -1;
			for (int Number = First; Number <= Last && Blocked < 0; ++Number)
			{
				const FQuayPoint& Here = Points[static_cast<size_t>(Number)];
				// Not from the shore itself, it bends a little
				constexpr double Off = 600.0;
				const double Open = Index.WayTo({ Here.X + OutX * (Rules.Bend + Off), Here.Y + OutY * (Rules.Bend + Off) }, { OutX, OutY }, Rules.Water * 3.0);
				const double Land = Index.WayTo({ Here.X - OutX * Off, Here.Y - OutY * Off }, { -OutX, -OutY }, Rules.Land);
				Water = std::min(Water, Open);
				Blocked = Open < Rules.Water || Land < Rules.Land ? Number : -1;
			}
			if (Blocked >= 0)
			{
				if (Blocked - 1 - First < Least)
				{
					First = Blocked + 1;
					continue;
				}
				Last = Blocked - 1;
			}
			const FQuayPoint& End = Points[static_cast<size_t>(Last)];
			const FQuayPoint Middle = Points[static_cast<size_t>((First + Last) / 2)];
			Found.push_back({ Middle.X, Middle.Y, std::atan2(-(End.X - A.X), End.Y - A.Y), QuayWay(A, End), Water });
			// They may overlap, the choice below takes only some of them
			First += Least / 2 + 1;
		}
	}

	std::vector<FHarbourSite> Out;
	while (static_cast<int>(Out.size()) < Rules.Most)
	{
		int Best = -1;
		double Most = 0.0;
		for (size_t Number = 0; Number < Found.size(); ++Number)
		{
			const FHarbourSite& Site = Found[Number];
			double Score = Site.Length + Site.Water * 0.3;
			if (Out.empty())
			{
				Score *= 1.5 - std::min(std::hypot(Site.X - Rules.Middle.X, Site.Y - Rules.Middle.Y) / std::max(Rules.Radius, 1.0), 1.4);
			}
			for (const FHarbourSite& Other : Out)
			{
				const double Way = std::hypot(Site.X - Other.X, Site.Y - Other.Y);
				if (Way < (Site.Length + Other.Length) * 0.5 + Rules.Gap)
				{
					Score = 0.0;
					break;
				}
				Score = std::min(Score, (Site.Length + Site.Water * 0.3) * std::min(Way / (Rules.Radius * 0.5), 1.0));
			}
			if (Score > Most)
			{
				Most = Score;
				Best = static_cast<int>(Number);
			}
		}
		if (Best < 0)
		{
			break;
		}
		Out.push_back(Found[static_cast<size_t>(Best)]);
	}
	return Out;
}

/** How many harbours an area of this size gets at most, in cm. */
inline int HarboursFor(double Radius)
{
	return std::clamp(1 + static_cast<int>(Radius / 40000.0), 1, 14);
}
}
