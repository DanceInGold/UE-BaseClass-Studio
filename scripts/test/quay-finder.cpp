// Findet QuayFinder.h an echten Küsten die Häfen und lässt Strände und Deiche in Ruhe? Ohne Unreal. Aufruf: quay-finder <ordner mit küsten>
#include "QuayFinder.h"
#include "TownPlanner.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

using namespace BcsLiving;

namespace
{
int Failed = 0;

void Check(bool bOk, const char* What, double Value)
{
	if (!bOk)
	{
		std::printf("FALSCH: %s (%.2f)\n", What, Value);
		++Failed;
	}
}

struct FCoast
{
	struct FTown
	{
		FQuayPoint Middle;
		double Reach = 0.0;
	};
	std::vector<FShorePiece> Shore;
	std::vector<FTown> Towns;
	double Stretch = 1.0;
};

/** m: Dehnung der Karte, t: Stadt mit Einwohnern, s: ein Stück Ufer, Land rechts. Alles in cm. */
FCoast Load(const std::string& File)
{
	FCoast Out;
	std::ifstream Stream(File);
	std::vector<double> People;
	std::string Line;
	while (std::getline(Stream, Line))
	{
		std::istringstream Values(Line);
		char Kind = ' ';
		Values >> Kind;
		if (Kind == 's')
		{
			FShorePiece Piece;
			Values >> Piece.A.X >> Piece.A.Y >> Piece.B.X >> Piece.B.Y;
			Out.Shore.push_back(Piece);
		}
		else if (Kind == 't')
		{
			FCoast::FTown Town;
			double Population = 0.0;
			Values >> Town.Middle.X >> Town.Middle.Y >> Population;
			Town.Reach = TownReach(Population);
			Out.Towns.push_back(Town);
		}
		else if (Kind == 'm')
		{
			Values >> Out.Stretch;
		}
	}
	return Out;
}

std::vector<FShorePiece> Find(const FCoast& Coast, bool bAnywhere = false)
{
	const auto Fits = [&Coast, bAnywhere](const FQuayPoint& Place)
	{
		bool bIn = bAnywhere;
		for (const FCoast::FTown& Town : Coast.Towns)
		{
			bIn = bIn || QuayWay(Town.Middle, Place) < Town.Reach * Coast.Stretch;
		}
		return bIn;
	};
	return ShoreAlong(FindQuays(Coast.Shore, Coast.Stretch, Fits), Coast.Shore, Coast.Stretch);
}

double Length(const std::vector<FShorePiece>& Pieces)
{
	double Sum = 0.0;
	for (const FShorePiece& Piece : Pieces)
	{
		Sum += QuayWay(Piece.A, Piece.B);
	}
	return Sum / 100000.0;
}
}

int main(int Count, char** Args)
{
	const std::string Folder = Count > 1 ? Args[1] : ".";
	const FCoast Cuxhaven = Load(Folder + "/cuxhaven.txt");
	Check(Cuxhaven.Shore.size() > 400 && !Cuxhaven.Towns.empty(), "Küste gelesen", static_cast<double>(Cuxhaven.Shore.size()));
	const std::vector<FShorePiece> Harbour = Find(Cuxhaven);
	Check(Length(Harbour) > 17.0 && Length(Harbour) < 25.0, "Cuxhaven: km Kaimauer", Length(Harbour));
	// Auf der Weltkarte sichtbar gerade: auch die Molen von beiden Seiten und die Ufer neben dem Hafen. Der Strand im Westen bleibt
	struct FSpot
	{
		const char* Name;
		FQuayPoint Place;
		bool bQuay;
	};
	for (const FSpot& Spot : { FSpot{ "Mole außen", { -120377.0, 73956.0 }, true }, FSpot{ "Mole innen", { -135154.0, 79444.0 }, true }, FSpot{ "Nordmole außen", { 6705.0, -38772.0 }, true },
		FSpot{ "Ufer am Strom", { -107289.0, 3448.0 }, true }, FSpot{ "Becken im Osten", { -143176.0, -12595.0 }, true }, FSpot{ "Mole im Südosten", { -126288.0, 49890.0 }, true },
		FSpot{ "Ufer im Norden", { 19371.0, -83103.0 }, true }, FSpot{ "Strand im Westen", { 40481.0, -206807.0 }, false } })
	{
		// Auf ein paar Meter genau abgelesen, darum zählt die nächste Stelle am Ufer
		const double Way = WayToShore(Harbour, Spot.Place), ToShore = WayToShore(Cuxhaven.Shore, Spot.Place);
		Check((Way < ToShore + 100.0) == Spot.bQuay && ToShore < 15000.0, Spot.Name, Way - ToShore);
	}
	int Places = 0, OnShore = 0;
	for (const FShorePiece& Piece : Harbour)
	{
		for (const double Part : { 0.1, 0.3, 0.5, 0.7, 0.9 })
		{
			++Places;
			OnShore += WayToShore(Cuxhaven.Shore, { Piece.A.X + (Piece.B.X - Piece.A.X) * Part, Piece.A.Y + (Piece.B.Y - Piece.A.Y) * Part }) < 60.0 ? 1 : 0;
		}
	}
	Check(OnShore == Places, "Cuxhaven: Mauer genau am Ufer der Karte", static_cast<double>(OnShore) / Places);

	// Vor jeder Mauer ist Platz für tiefes Wasser. Lag die Kante ein wenig hinter dem Ufer der Karte, blieb dort Sand
	double Narrow = 0.0;
	for (const FShorePiece& Piece : Harbour)
	{
		const std::array<FQuayPoint, 4> Ground = QuayGround(Piece, Cuxhaven.Shore);
		const double Long = QuayWay(Piece.A, Piece.B);
		const double Way = ((Ground[0].X - Piece.A.X) * (Piece.B.Y - Piece.A.Y) - (Ground[0].Y - Piece.A.Y) * (Piece.B.X - Piece.A.X)) / Long;
		Narrow += Way < 500.0 ? Long / 100000.0 : 0.0;
	}
	// In engen Durchfahrten nimmt jede Seite die Hälfte
	Check(Narrow < Length(Harbour) * 0.02, "Cuxhaven: km Mauer ohne tiefes Wasser davor", Narrow);
	// Um die kleinen Molen an den Einfahrten geht die Mauer herum, statt an ihrem Fuß zu enden
	int Ends = 0;
	for (const FShorePiece& Piece : Harbour)
	{
		bool bGoesOn = false;
		for (const FShorePiece& Next : Harbour)
		{
			bGoesOn = bGoesOn || QuayWay(Piece.B, Next.A) < 1.0;
		}
		Ends += bGoesOn ? 0 : 1;
	}
	Check(Ends <= 6, "Cuxhaven: Enden von Mauern", Ends);

	FCoast Nobody = Cuxhaven;
	Nobody.Towns.clear();
	Check(Find(Nobody).empty(), "ohne Stadt keine Mauer", 0.0);

	// Strand vor einer Stadt: nichts
	const double Wrong = Length(Find(Load(Folder + "/heiligendamm.txt")));
	Check(Wrong < 0.1, "Heiligendamm: km am Strand", Wrong);
	// Insel mit Hafen im Süden: nur dort, nicht an Strand und Dünen im Norden und Westen
	const std::vector<FShorePiece> Island = Find(Load(Folder + "/norderney.txt"));
	Check(Length(Island) > 5.0 && Length(Island) < 10.0, "Norderney: km Kaimauer", Length(Island));

	// Ein Becken von 400 x 200 m im Land, nach Norden offen. Mit dem Land rechts
	const std::vector<FShorePiece> Basin = { { { 0.0, -60000.0 }, { 0.0, -10000.0 } }, { { 0.0, -10000.0 }, { -40000.0, -10000.0 } }, { { -40000.0, -10000.0 }, { -40000.0, 10000.0 } }, { { -40000.0, 10000.0 }, { 0.0, 10000.0 } }, { { 0.0, 10000.0 }, { 0.0, 60000.0 } } };
	FCoast Simple;
	Simple.Shore = Basin;
	const double Found = Length(Find(Simple, true));
	Check(Found > 0.9, "Hafenbecken: km Kaimauer", Found);
	// Gerade Ufer von 300 m: schließt eines an den Hafen an, gehört es dazu, allein kann es auch ein Strand sein
	const auto With = [&Simple](double From)
	{
		FCoast Coast = Simple;
		Coast.Shore.pop_back();
		for (const FShorePiece& Piece : { FShorePiece{ { 0.0, 10000.0 }, { 0.0, From } }, FShorePiece{ { 0.0, From }, { -6000.0, From + 10000.0 } }, FShorePiece{ { -6000.0, From + 10000.0 }, { -18000.0, From + 34000.0 } } })
		{
			Coast.Shore.push_back(Piece);
		}
		return Length(Find(Coast, true));
	};
	Check(With(30000.0) > 1.0 + 0.2 + 0.25, "gerades Ufer schließt an den Hafen an", With(30000.0));
	const bool bLandRight = LandBehind(Basin, { -20000.0, -10000.0 }, { 0.0, -1.0 }, 30000.0) > 29000.0 && LandBehind(Basin, { -20000.0, -10000.0 }, { 0.0, 1.0 }, 30000.0) < 20100.0;
	Check(bLandRight, "Becken richtig herum gezeichnet", 0.0);

	// Boden hinter der Kante und Wasser davor
	for (const FShorePiece& Edge : { Basin[1], Basin[2], Basin[3] })
	{
		const std::array<FQuayPoint, 4> Ground = QuayGround(Edge, Basin);
		const double Long = QuayWay(Edge.A, Edge.B);
		const FQuayPoint Into{ -(Edge.B.Y - Edge.A.Y) / Long, (Edge.B.X - Edge.A.X) / Long };
		const auto Way = [&Edge, &Into](const FQuayPoint& Corner) { return (Corner.X - Edge.A.X) * Into.X + (Corner.Y - Edge.A.Y) * Into.Y; };
		Check(Way(Ground[0]) < -2000.0 && Way(Ground[1]) < -2000.0, "Wasserseite", Way(Ground[0]));
		// Um die Ecken herum, damit dort kein Strand bleibt
		Check(QuayWay(Ground[0], Ground[1]) > Long + 5000.0, "um die Ecke", QuayWay(Ground[0], Ground[1]) - Long);
		Check(Way(Ground[2]) > 10000.0 && Way(Ground[3]) > 10000.0, "Landseite", Way(Ground[2]));
	}
	// Mole von 60 m Breite: Jede Seite nimmt höchstens die Hälfte, damit das andere Ufer bleibt
	const std::vector<FShorePiece> Pier = { { { 0.0, 0.0 }, { 50000.0, 0.0 } }, { { 50000.0, 6000.0 }, { 0.0, 6000.0 } } };
	const double Half = QuayGround(Pier[0], Pier)[2].Y;
	Check(Half > 2900.0 && Half < 3100.0, "halbe Mole", Half);

	// Zuschnitt auf ein Feld: Nachbarn teilen eine Kante ohne Lücke und ohne Überlappung
	double Sum = 0.0;
	for (int North = -2; North < 3; ++North)
	{
		for (int East = -2; East < 3; ++East)
		{
			FShorePiece Part{ { -15000.0, -12000.0 }, { 17000.0, 9000.0 } };
			if (ClipToSquare(Part, { North * 10000.0, East * 10000.0 }, 10000.0))
			{
				Sum += QuayWay(Part.A, Part.B);
				Check((Part.B.X - Part.A.X) > 0.0, "Richtung bleibt", Part.B.X - Part.A.X);
			}
		}
	}
	Check(std::fabs(Sum - std::hypot(32000.0, 21000.0)) < 1.0, "Summe der Teile", Sum);
	FShorePiece Outside{ { 100.0, 100.0 }, { 200.0, 100.0 } };
	Check(!ClipToSquare(Outside, { 1000.0, 0.0 }, 500.0), "liegt daneben", 0.0);
	FShorePiece OnSide{ { 0.0, 100.0 }, { 0.0, 400.0 } };
	FShorePiece OnSideToo = OnSide;
	const int Shared = ClipToSquare(OnSide, { 0.0, 0.0 }, 500.0) + ClipToSquare(OnSideToo, { -500.0, 0.0 }, 500.0);
	Check(Shared == 1, "Kante genau auf der Grenze gehört einem Feld", Shared);

	std::printf("Cuxhaven %.1f km, Becken %.2f km\n", Length(Harbour), Found);
	return Failed == 0 ? 0 : 1;
}
