// Druckt Häuser und Orte aus eigenen Modulen, ohne Unreal. Aufruf durch building-kit.test.mjs.
#include "QuayLayout.h"
#include "HarbourSites.h"
#include "TownPlanner.h"
#include <cstdio>
#include <set>
#include <cstring>
#include <map>

using namespace BcsLiving;

static int Failed = 0;
static void Check(bool bOk, const char* What, double Value = 0.0)
{
	if (!bOk)
	{
		std::printf("FEHLER %s: %f\n", What, Value);
		++Failed;
	}
}

/** Was für einen Platz einspringt, mit Komma dazwischen. */
static std::string Names(ESlot Slot)
{
	std::string Out;
	for (const ESlot Other : StandIns(Slot))
	{
		Out += (Out.empty() ? "" : ",") + std::string(SlotName(Other));
	}
	return Out.empty() ? "-" : Out;
}

static FKitRules MakeKit(const char* Name, bool bFlat)
{
	FKitRules Kit;
	Kit.Name = Name;
	Kit.Width = bFlat ? 400.0 : 300.0;
	Kit.Height = bFlat ? 360.0 : 340.0;
	Kit.bFlat = bFlat;
	Kit.MinWide = 2;
	Kit.MaxWide = 5;
	Kit.MinDeep = 2;
	Kit.MaxDeep = bFlat ? 6 : 4;
	Kit.MinFloors = 2;
	Kit.MaxFloors = 5;
	const auto Add = [&Kit](ESlot Slot, const char* Variant) { Kit.Modules[static_cast<size_t>(Slot)].push_back(std::string(SlotName(Slot)) + "_" + Variant); };
	for (const ESlot Slot : { ESlot::Wall, ESlot::Window, ESlot::Door, ESlot::Corner, ESlot::Foot, ESlot::Top })
	{
		Add(Slot, "A");
	}
	Add(ESlot::Window, "B");
	if (bFlat)
	{
		Add(ESlot::Shop, "A");
		Add(ESlot::Flat, "A");
		Add(ESlot::Edge, "A");
	}
	else
	{
		// Keine 3 tiefen Häuser: Der Giebel fehlt
		for (const ESlot Slot : { ESlot::Roof2, ESlot::Roof3, ESlot::Roof4, ESlot::RoofEnd2, ESlot::RoofEnd4 })
		{
			Add(Slot, "A");
		}
	}
	return Kit;
}

/** Eine Zeile je Teil, layout.py muss dieselben liefern. */
static void PrintHouses()
{
	for (int Slot = 0; Slot < SlotCount; ++Slot)
	{
		std::printf("slot %s %s\n", SlotName(static_cast<ESlot>(Slot)), Names(static_cast<ESlot>(Slot)).c_str());
	}
	std::vector<FKitRules> Kits = { MakeKit("Giebel", false), MakeKit("Flach", true), MakeKit("Geschosse", false) };
	// Eigenes Erdgeschoss, eigenes oberstes Geschoss und ein weiter Überstand
	for (const ESlot Slot : { ESlot::WindowB, ESlot::GroundWindow, ESlot::GroundCorner, ESlot::TopWall, ESlot::TopWindowB, ESlot::RoofEndOpen2, ESlot::RoofEndOpen4 })
	{
		Kits[2].Modules[static_cast<size_t>(Slot)] = { std::string(SlotName(Slot)) + "_A" };
	}
	Kits[2].Verge = 1.5;
	for (const FKitRules& Kit : Kits)
	{
		for (int Seed = 0; Seed < 40; ++Seed)
		{
			FHouseSpec House = SizeHouse(Kit, Hash01(Seed, 0, 7), Hash01(Seed, 1, 7), 1 + Seed % 7, Seed % 3 == 0, Seed * 37);
			std::printf("house %s %d %d %d\n", Kit.Name.c_str(), House.Wide, House.Deep, House.Floors);
			House.bFreeRight = Seed % 2 == 0;
			House.bFreeLeft = Seed % 3 == 0;
			House.bLowRight = Seed % 5 == 0;
			House.bLowLeft = Seed % 7 == 0;
			std::vector<FHousePiece> Pieces = LayoutHouse(House);
			FHousePiece Top;
			if (LayoutTop(House, Top))
			{
				Pieces.push_back(Top);
			}
			for (const FHousePiece& Piece : Pieces)
			{
				const std::string Module = PickModule(Kit, Piece.Slot, Piece.Pick);
				if (!Module.empty())
				{
					std::printf("%s %.3f %.3f %.3f %d %.2f\n", Module.c_str(), Piece.X + 0.0, Piece.Y + 0.0, Piece.Z, Piece.Turn, StretchOf(Kit, Piece.Slot, Piece.bTight));
				}
			}
		}
	}
	FRowSteps Steps;
	for (int Index = 0; Index < 40; ++Index)
	{
		std::printf("step %.1f\n", Steps.Next(Index < 20 ? 120.0 : -250.0, 4, Index % 11 != 7));
	}
	std::vector<FKitRules> Choice = { Kits[0], Kits[1] };
	Choice[0].Share = 0.3;
	Choice[0].Kinds = 1u << static_cast<int>(EHouseKind::Warehouse);
	Choice[1].Share = 0.9;
	Choice[1].Styles = 1u << 8 | 1u;
	for (int Style = 0; Style < 9; ++Style)
	{
		for (int Kind = 0; Kind < static_cast<int>(EHouseKind::Count); ++Kind)
		{
			for (int Index = 0; Index < 20; ++Index)
			{
				std::printf("pick %d %d %d %d\n", Style, Kind, Index, PickKit(Choice, Style, static_cast<EHouseKind>(Kind), Index / 20.0));
			}
		}
	}
}

/** Kaimauern an drei Ufern, die drei Sprachen müssen dieselben Teile liefern. */
static void PrintQuays()
{
	FKitRules Kit = BuiltInQuay();
	for (int Slot = static_cast<int>(ESlot::QuayWall); Slot <= static_cast<int>(ESlot::QuayTop); ++Slot)
	{
		Kit.Modules[static_cast<size_t>(Slot)] = { std::string(SlotName(static_cast<ESlot>(Slot))) + "_A", std::string(SlotName(static_cast<ESlot>(Slot))) + "_B" };
	}
	std::vector<FShoreLine> Lines = { SampleShore(Kit.Width, 7), { {}, true }, { {}, false, true, true } };
	for (int Index = 0; Index <= 40; ++Index)
	{
		const double Angle = -(Index % 40) * 6.283185307179586 / 40.0;
		Lines[1].Points.push_back({ std::cos(Angle) * 9000.0, std::sin(Angle) * 5000.0 });
		Lines[2].Points.push_back({ Index * 731.0, std::sin(Index * 0.9) * 1500.0 });
	}
	for (size_t Line = 0; Line < Lines.size(); ++Line)
	{
		const auto Room = [](const FQuayPoint& P, const FQuayPoint& Into) { return std::fabs(P.X) * 0.5 + std::fabs(Into.Y) * 700.0; };
		for (const FQuayPiece& Piece : LayoutQuay(Kit, Lines[Line], static_cast<int>(Line) * 11, Line == 0 ? FQuayRoom([](const FQuayPoint&, const FQuayPoint&) { return 1e9; }) : FQuayRoom(Room)))
		{
			std::printf("%s %.2f %.2f %.2f %.4f %.4f %.4f\n", PickModule(Kit, Piece.Slot, Piece.Pick).c_str(), Piece.X, Piece.Y, Piece.Z, Piece.Yaw, Piece.Along, Piece.Depth);
		}
	}
}

static FGroundGrid FlatCoast(double Population)
{
	FGroundGrid Ground;
	Ground.Reset(0.0, 0.0, TownExtent(Population) * 1.3 + 20000.0, 1200.0);
	for (size_t Index = 0; Index < Ground.Height.size(); ++Index)
	{
		const double Shore = Ground.MinX + static_cast<double>(static_cast<int>(Index) % Ground.CountX) * Ground.Step;
		Ground.Height[Index] = static_cast<float>(Shore < 0.0 ? std::fmax(-3000.0, Shore * 0.08) : 260.0);
		Ground.Shore[Index] = static_cast<float>(Limit(Shore, -60000.0, 60000.0));
	}
	return Ground;
}

static void CheckTowns()
{
	FTownInput In;
	In.Population = 30000.0;
	In.bPort = true;
	In.Seed = 4;
	const FGroundGrid Ground = FlatCoast(In.Population);
	const auto CountKit = [](const FTownPlan& Plan, const char* Word)
	{
		int Count = 0;
		for (const FPart& Part : Plan.Parts)
		{
			Count += Plan.Names[static_cast<size_t>(Part.Name)].find(Word) != std::string::npos ? 1 : 0;
		}
		return Count;
	};
	const FTownPlan Plain = FTownPlanner(In, Ground).Build();
	Check(Plain.Houses > 50, "Häuser ohne Bausatz", Plain.Houses);
	Check(CountKit(Plain, "Kit/") == 0, "ohne Bausatz keine eigenen Module");

	// Ein Bausatz, der hier nicht passt, ändert nichts
	FTownInput Other = In;
	Other.Kits = { MakeKit("Giebel", false) };
	Other.Kits[0].Styles = 1u << 8;
	const FTownPlan Same = FTownPlanner(Other, Ground).Build();
	Check(Same.Parts.size() == Plain.Parts.size(), "Bausatz einer anderen Region ändert nichts", static_cast<double>(Same.Parts.size()));

	Other.Kits[0].Styles = ~0u;
	const FTownPlan Full = FTownPlanner(Other, Ground).Build();
	const FTownPlan Again = FTownPlanner(Other, Ground).Build();
	Check(CountKit(Full, "Kit/Giebel/Door_A") > 50, "Häuser aus dem Bausatz", CountKit(Full, "Kit/Giebel/Door_A"));
	Check(CountKit(Full, "North_Door") == 0, "Anteil 1: keine eingebauten Häuser", CountKit(Full, "North_Door"));
	Check(CountKit(Full, "Roof3") == 0, "Tiefe ohne Giebel wird nicht gebaut");
	Check(Again.Parts.size() == Full.Parts.size(), "gleiche Zahl, gleicher Ort");

	Other.Kits[0].Share = 0.5;
	const FTownPlan Half = FTownPlanner(Other, Ground).Build();
	Check(CountKit(Half, "Kit/Giebel/Door_A") > 10 && CountKit(Half, "North_Door") > 10, "Anteil 0,5 mischt", CountKit(Half, "Kit/Giebel/Door_A"));

	Other.Kits[0].Share = 1.0;
	Other.Kits[0].Kinds = 1u << static_cast<int>(EHouseKind::Warehouse);
	const FTownPlan Harbour = FTownPlanner(Other, Ground).Build();
	Check(CountKit(Harbour, "Kit/Giebel/Door_A") > 0 && CountKit(Harbour, "North_Door") > CountKit(Harbour, "Kit/Giebel/Door_A"), "Speicher nur am Hafen", CountKit(Harbour, "Kit/Giebel/Door_A"));

	// Freie Giebel ragen über die Wand, in der geschlossenen Reihe nicht
	Check(CountKit(Plain, "North_RoofEndOpen") > 20 && CountKit(Plain, "North_RoofEnd2") + CountKit(Plain, "North_RoofEnd3") + CountKit(Plain, "North_RoofEnd4") > 20, "freie und verdeckte Giebel", CountKit(Plain, "North_RoofEndOpen"));
	Check(CountKit(Full, "RoofEndOpen") == 0, "ohne eigenes Modul bleibt der Giebel", CountKit(Full, "RoofEndOpen"));
	Other = In;
	Other.Kits = { MakeKit("Giebel", false) };
	for (const ESlot Slot : { ESlot::RoofEndOpen2, ESlot::RoofEndOpen4, ESlot::GroundWall, ESlot::TopWall })
	{
		Other.Kits[0].Modules[static_cast<size_t>(Slot)] = { std::string(SlotName(Slot)) + "_A" };
	}
	Other.Kits[0].Verge = 1.5;
	const FTownPlan Open = FTownPlanner(Other, Ground).Build();
	Check(Open.Parts.size() == Full.Parts.size(), "eigene Giebel und Geschosse ändern nichts an der Zahl der Teile", static_cast<double>(Open.Parts.size()));
	Check(CountKit(Open, "RoofEndOpen") > 20 && CountKit(Open, "GroundWall") > 20 && CountKit(Open, "TopWall") > 20, "eigene Giebel und Geschosse", CountKit(Open, "RoofEndOpen"));
	int Tight = 0;
	for (const FPart& Part : Open.Parts)
	{
		const bool bOpen = Open.Names[static_cast<size_t>(Part.Name)].find("RoofEndOpen") != std::string::npos;
		Check(Part.ScaleY == 1.0 ? !bOpen : bOpen && (Part.ScaleY == 1.5 || Part.ScaleY == TightVerge), "nur der Überstand wird gestreckt", Part.ScaleY);
		Tight += Part.ScaleY == TightVerge ? 1 : 0;
	}
	Check(Tight > 5, "am Nachbarhaus bleibt nur ein schmaler Überstand", Tight);
	// Beide Giebel eines Hauses sind gleich, auch wenn nur eine Seite frei ist
	int Different = 0;
	for (const FTownPlan* Plan : { &Plain, &Open })
	{
		for (const FTownHouse& House : Plan->Built)
		{
			int Ends = 0, OpenEnds = 0;
			for (size_t Index = House.First; Index < House.Last; ++Index)
			{
				const std::string& Name = Plan->Names[static_cast<size_t>(Plan->Parts[Index].Name)];
				Ends += Name.find("RoofEnd") != std::string::npos ? 1 : 0;
				OpenEnds += Name.find("RoofEndOpen") != std::string::npos ? 1 : 0;
			}
			Different += OpenEnds != 0 && OpenEnds != Ends ? 1 : 0;
		}
	}
	Check(Different == 0, "beide Giebel eines Hauses sind gleich", Different);
	// Ein Stockwerk höher reicht nur, wenn First und Treppengiebel des Nachbarn darunter bleiben
	Check(IsRoofAbove(900.0, 220.0, 0.5, 600.0, 220.0, 0.5), "über ein gleich tiefes, niedrigeres Haus ragt das Dach");
	Check(!IsRoofAbove(900.0, 220.0, 0.0, 600.0, 440.0, 1.0) && !IsRoofAbove(900.0, 220.0, 0.5, 900.0, 220.0, 0.5), "aber nicht in einen höheren First");

	// Versetzte Reihen: immer in dieselbe Richtung, von rechts nach links und von links nach rechts dasselbe Bild
	for (const double Step : { 0.0, 100.0, -100.0 })
	{
		FTownInput Rows = In;
		Rows.RowStep = Step;
		const FTownPlan Plan = FTownPlanner(Rows, Ground).Build();
		int Right = 0, Wrong = 0, Beside = 0;
		for (const FTownHouse& House : Plan.Built)
		{
			const double C = std::cos(House.Yaw), S = std::sin(House.Yaw);
			for (const FTownHouse& Next : Plan.Built)
			{
				const double Along = -(Next.X - House.X) * S + (Next.Y - House.Y) * C, Ahead = (Next.X - House.X) * C + (Next.Y - House.Y) * S + Next.HalfX - House.HalfX;
				if (Along < 1.0 || std::fabs(Along - House.HalfY - Next.HalfY - 30.0) > 20.0 || std::fabs(Ahead) > 700.0 || std::fabs(Next.Yaw - House.Yaw) > 0.05)
				{
					continue;
				}
				++Beside;
				// Auf 1 m genau steht ein Haus auf seiner Linie am Ufer
				Right += std::fabs(Ahead - Step) < 75.0 ? 1 : 0;
				Wrong += Step * Ahead < 0.0 && std::fabs(std::fabs(Ahead) - std::fabs(Step)) < 20.0 ? 1 : 0;
			}
		}
		Check(Beside > 30 && Right > Beside * 6 / 10 && Wrong <= Beside / 20, Step == 0.0 ? "Reihe in einer Linie" : "Reihe wie eine Treppe", Right * 1000.0 + Beside + Wrong * 0.001);
	}

	// Zwei Häuser aus dem Bausatz stehen nie ineinander
	struct FBox { double X, Y, Yaw, HalfX, HalfY; };
	std::map<float, std::vector<const FPart*>> Feet;
	for (const FPart& Part : Full.Parts)
	{
		if (Full.Names[static_cast<size_t>(Part.Name)] == "Kit/Giebel/Foot_A")
		{
			Feet[Part.House].push_back(&Part);
		}
	}
	std::vector<FBox> Boxes;
	for (const auto& [House, Parts] : Feet)
	{
		const double Yaw = Parts[0]->Yaw, C = std::cos(Yaw), S = std::sin(Yaw);
		double Low[2] = { 1e12, 1e12 }, High[2] = { -1e12, -1e12 };
		for (const FPart* Part : Parts)
		{
			const double Local[2] = { Part->X * C + Part->Y * S, Part->Y * C - Part->X * S };
			for (int Axis = 0; Axis < 2; ++Axis)
			{
				Low[Axis] = std::fmin(Low[Axis], Local[Axis]);
				High[Axis] = std::fmax(High[Axis], Local[Axis]);
			}
		}
		const double X = (Low[0] + High[0]) * 0.5, Y = (Low[1] + High[1]) * 0.5;
		Boxes.push_back({ X * C - Y * S, X * S + Y * C, Yaw, (High[0] - Low[0]) * 0.5, (High[1] - Low[1]) * 0.5 });
	}
	Check(Boxes.size() > 50, "Umrisse gefunden", static_cast<double>(Boxes.size()));
	int Hits = 0;
	for (size_t A = 0; A < Boxes.size(); ++A)
	{
		for (size_t B = 0; B < Boxes.size(); ++B)
		{
			const double DX = Boxes[A].X - Boxes[B].X, DY = Boxes[A].Y - Boxes[B].Y, C = std::cos(Boxes[B].Yaw), S = std::sin(Boxes[B].Yaw);
			Hits += A != B && std::fabs(DX * C + DY * S) < Boxes[B].HalfX && std::fabs(DY * C - DX * S) < Boxes[B].HalfY ? 1 : 0;
		}
	}
	Check(Hits == 0, "Haus steht in einem anderen", Hits);
}

/** Abstand eines Punkts von einer Linie. */
static double WayTo(const std::vector<FQuayPoint>& Line, double X, double Y)
{
	double Best = 1e18;
	for (size_t Index = 0; Index + 1 < Line.size(); ++Index)
	{
		const FQuayPoint &A = Line[Index], &B = Line[Index + 1];
		const double DX = B.X - A.X, DY = B.Y - A.Y;
		const double Part = std::clamp(((X - A.X) * DX + (Y - A.Y) * DY) / std::max(DX * DX + DY * DY, 1e-9), 0.0, 1.0);
		Best = std::min(Best, std::hypot(X - A.X - DX * Part, Y - A.Y - DY * Part));
	}
	return Best;
}

static bool IsPaved(const std::vector<FQuayPiece>& Parts, double Width, double X, double Y)
{
	for (const FQuayPiece& Part : Parts)
	{
		const double C = std::cos(Part.Yaw), S = std::sin(Part.Yaw), DX = X - Part.X, DY = Y - Part.Y;
		const double Front = DX * C + DY * S, Side = DY * C - DX * S;
		if (Part.Slot == ESlot::QuayDeck && Front <= 1.0 && Front >= -Part.Depth * Width - 1.0 && std::fabs(Side) <= Part.Along * Width * 0.5 + 1.0)
		{
			return true;
		}
	}
	return false;
}

static void CheckQuays()
{
	// Eine Insel von 60 x 24 m in Stücken, die durcheinander liegen: Wasser liegt außen, links herum gehört das Land hin
	const std::vector<FQuayPoint> Island = { { 0.0, 0.0 }, { 0.0, 2400.0 }, { -20.0, 4000.0 }, { 0.0, 6000.0 }, { -2400.0, 6000.0 }, { -2400.0, 0.0 } };
	std::vector<FShorePiece> Pieces;
	for (size_t Index = 0; Index < Island.size(); ++Index)
	{
		const size_t At = Index * 5 % Island.size();
		Pieces.push_back({ Island[At], Island[(At + 1) % Island.size()] });
	}
	const std::vector<FShoreLine> Lines = ChainShore(Pieces, 40.0);
	Check(Lines.size() == 1 && Lines[0].bClosed, "Insel ist ein Ring", static_cast<double>(Lines.size()));
	Check(Lines[0].Points.size() == 5, "kleine Beulen fallen weg", static_cast<double>(Lines[0].Points.size()));
	const FKitRules Kit = BuiltInQuay();
	const auto Room = [&Pieces](const FQuayPoint& From, const FQuayPoint& Into) { return LandBehind(Pieces, From, Into, QuayDepth * 2.0); };
	const std::vector<FQuayPiece> Parts = LayoutQuay(Kit, Lines[0], 3, Room);
	double Length = 0.0, Corners = 0.0, Out = 0.0;
	for (const FQuayPiece& Part : Parts)
	{
		const double C = std::cos(Part.Yaw), S = std::sin(Part.Yaw);
		if (Part.Slot == ESlot::QuayWall || Part.Slot == ESlot::QuayWallB)
		{
			Length += Part.Along * Kit.Width;
			Check(WayTo(Lines[0].Points, Part.X, Part.Y) < 1.0, "Mauer steht an der Uferlinie", WayTo(Lines[0].Points, Part.X, Part.Y));
			Check(Part.X + C * 100.0 > 0.0 || Part.X + C * 100.0 < -2400.0 || Part.Y + S * 100.0 < 0.0 || Part.Y + S * 100.0 > 6000.0, "Vorderseite zeigt zum Wasser");
		}
		Corners += Part.Slot == ESlot::QuayCorner ? 1.0 : 0.0;
		if (Part.Slot == ESlot::QuayDeck)
		{
			for (const double Side : { -0.5, 0.5 })
			{
				for (const double Back : { 0.0, 1.0 })
				{
					const double X = Part.X - C * Back * Part.Depth * Kit.Width - S * Side * Part.Along * Kit.Width;
					const double Y = Part.Y - S * Back * Part.Depth * Kit.Width + C * Side * Part.Along * Kit.Width;
					Out = std::max({ Out, X, -2400.0 - X, -Y, Y - 6000.0 });
				}
			}
		}
	}
	Check(std::fabs(Length - 16800.0) < 30.0, "Mauer rundherum ohne Lücke", Length);
	Check(Corners == 4.0, "vier Ecken", Corners);
	Check(Out < 1.0, "Pflaster ragt nicht über das Wasser", Out);

	// In einer Bucht reicht das Pflaster bis in die Ecke des Landes: kein Keil bleibt offen
	const FShoreLine Bay = { { { 0.0, 0.0 }, { 0.0, 4000.0 }, { 4000.0, 4000.0 } }, false };
	const std::vector<FQuayPiece> Around = LayoutQuay(Kit, Bay, 0, [](const FQuayPoint&, const FQuayPoint&) { return 1e9; });
	for (int Index = 0; Index < 400; ++Index)
	{
		const double X = -Hash01(Index, 1, 3) * 1590.0, Y = 4000.0 + Hash01(Index, 2, 3) * 1590.0;
		Check(IsPaved(Around, Kit.Width, X, Y), "Pflaster in der Bucht");
	}

	// Eine Landzunge, 50 m breit: ganz gepflastert, nichts über dem Wasser
	const std::vector<FShorePiece> Pier = { { { -20000.0, 0.0 }, { 0.0, 0.0 } }, { { 0.0, 0.0 }, { 0.0, 5000.0 } }, { { 0.0, 5000.0 }, { -20000.0, 5000.0 } } };
	const auto Wet = [&Pier](const FQuayPoint& From, const FQuayPoint& Into) { return LandBehind(Pier, From, Into, QuayReach * 2.0); };
	const std::vector<FQuayPiece> Full = LayoutQuay(Kit, ChainShore(Pier, 50.0)[0], 0, Wet);
	for (int Index = 0; Index < 400; ++Index)
	{
		Check(IsPaved(Full, Kit.Width, -Hash01(Index, 3, 3) * 15000.0, Hash01(Index, 4, 3) * 5000.0), "schmales Land ist ganz gepflastert");
	}

	// Am Rand der Zone läuft die Mauer ins Land zurück, kurze Lücken überbrückt sie, an der Grenze zweier Kacheln geht sie einfach weiter
	const std::vector<FShorePiece> Long = { { { 0.0, 0.0 }, { 0.0, 30000.0 } }, { { 0.0, 30000.0 }, { 0.0, 60000.0 } } };
	const auto Zone = [](const FQuayPoint& P) { return P.Y > 10000.0 && P.Y < 50000.0 && std::fabs(P.Y - 20000.0) > 1500.0 && std::fabs(P.Y - 40000.0) > 3000.0; };
	const std::vector<FShoreLine> Left = CutShore(Long, 800.0, 4000.0, 50.0, Zone, [](const FQuayPoint& P) { return P.Y < 30000.0; });
	const std::vector<FShoreLine> Right = CutShore(Long, 800.0, 4000.0, 50.0, Zone, [](const FQuayPoint& P) { return P.Y >= 30000.0; });
	Check(Left.size() == 1 && Left[0].bEndsAtStart && !Left[0].bEndsAtEnd && std::fabs(Left[0].Points.back().Y - 30000.0) < 1.0, "überbrückt die kurze Lücke und geht an der Kachelgrenze weiter", static_cast<double>(Left.size()));
	Check(Right.size() == 2 && !Right[0].bEndsAtStart && Right[0].bEndsAtEnd && Right[1].bEndsAtStart && Right[1].bEndsAtEnd, "lange Lücke bleibt offen und bekommt Enden", static_cast<double>(Right.size()));
	double Back = 0.0;
	for (const FQuayPiece& Part : LayoutQuay(Kit, Left[0], 0, [](const FQuayPoint&, const FQuayPoint&) { return 1e9; }))
	{
		const bool bSide = (Part.Slot == ESlot::QuayWall || Part.Slot == ESlot::QuayWallB) && std::fabs(Part.X) > 1.0;
		Back += bSide ? Part.Along * Kit.Width : 0.0;
		Check(!bSide || (std::fabs(Part.Y - Left[0].Points.front().Y) < 1.0 && std::sin(Part.Yaw) < -0.99 && Part.X < 0.0), "Seitenmauer steht am Ende und zeigt nach außen", Part.Y);
	}
	Check(std::fabs(Back - QuayDepth) < 1.0, "Seitenmauer so lang wie das Pflaster tief ist", Back);
	// Rund um eine Insel, von der nur ein Teil in der Zone liegt, und eine, die ganz darin liegt
	const auto All = [](const FQuayPoint&) { return true; };
	const std::vector<FShoreLine> Part = CutShore(Pieces, 800.0, 100.0, 40.0, [](const FQuayPoint& P) { return P.Y < 3000.0; }, All);
	Check(Part.size() == 1 && !Part[0].bClosed && Part[0].bEndsAtStart && Part[0].bEndsAtEnd, "halbe Insel ist ein Stück mit zwei Enden", static_cast<double>(Part.size()));
	const std::vector<FShoreLine> Whole = CutShore(Pieces, 800.0, 100.0, 40.0, All, All);
	Check(Whole.size() == 1 && Whole[0].bClosed && Whole[0].Points.size() == 5, "ganze Insel bleibt ein Ring", static_cast<double>(Whole.size()));

	// Eigene Bausätze: Region und Anteil entscheiden, Häuser zählen nicht
	std::vector<FKitRules> Kits = { MakeKit("Haus", false), Kit };
	Kits[1].Styles = 1u;
	Check(PickQuayKit(Kits, 0, 0.5) == 1 && PickQuayKit(Kits, 1, 0.5) == -1, "Kaimauer nach Region");
	Check(PickKit({ Kit }, 0, EHouseKind::Home, 0.0) == -1, "aus einer Kaimauer wird kein Haus");
}

static void CheckStructures()
{
	Check(StructureSlot("SM_LW_CraneBig") == ESlot::CraneBig && StructureSlot("SM_LW_Containers_B") == ESlot::Containers && StructureSlot("SM_LW_Landmark_North") == ESlot::LandmarkNorth, "Bauwerke haben einen Platz", 0.0);
	Check(StructureSlot("SM_LW_North_Wall") == ESlot::Count && StructureSlot("SM_LW_Quay_QuayWall") == ESlot::Count && StructureSlot("SM_LW_Tree") == ESlot::Count, "Hausteile sind keine Bauwerke", 0.0);
	FKitRules Extra;
	Extra.Modules[static_cast<size_t>(ESlot::HarbourExtra)] = { "HarbourExtra_Kantine", "HarbourExtra_Tor" };
	Check(IsStructureKit(Extra) && PickStructureKit({ &Extra }, 0, ESlot::Warehouse, 0.0) == -1, "Neues am Kai ersetzt keine Lagerhalle", 0.0);
	FKitRules Crane;
	Crane.Modules[static_cast<size_t>(ESlot::CraneBig)] = { "CraneBig_A" };
	Check(IsStructureKit(Crane) && !IsQuayKit(Crane) && !IsStructureKit(BuiltInQuay()) && !IsStructureKit(MakeKit("Haus", false)), "Bausatz für Bauwerke", 0.0);
	std::vector<FKitRules> Own = { MakeKit("Haus", false), Crane, Crane };
	const std::vector<const FKitRules*> Kits = { &Own[0], &Own[1], &Own[2] };
	Own[1].Styles = 1u;
	Own[1].Share = 0.5;
	Own[2].Styles = 2u;
	Check(PickStructureKit(Kits, 0, ESlot::CraneBig, 0.4) == 1 && PickStructureKit(Kits, 0, ESlot::CraneBig, 0.6) == -1, "Anteil", 0.0);
	Check(PickStructureKit(Kits, 1, ESlot::CraneBig, 0.9) == 2 && PickStructureKit(Kits, 1, ESlot::Tank, 0.1) == -1, "Region und Platz", 0.0);
	Check(PickKit({ Crane }, 0, EHouseKind::Home, 0.0) == -1 && PickQuayKit({ Crane }, 0, 0.0) == -1, "aus einem Kran wird kein Haus", 0.0);
}

static void CheckDocks()
{
	// 1,2 km Ufer mit einem Knick, dahinter viel Land. Das Dock nutzt alles davon und nicht nur ein Stück in der Mitte
	const std::vector<FShorePiece> Shore = { { { 0.0, -60000.0 }, { 0.0, 0.0 } }, { { 0.0, 0.0 }, { 30000.0, 52000.0 } } };
	const auto All = [](const FQuayPoint&) { return true; };
	const FKitRules Kit = BuiltInQuay();
	const std::vector<FShoreLine> Lines = CutShore(Shore, Kit.Width, 4000.0, 50.0, All, All);
	const auto Room = [&Shore](const FQuayPoint& From, const FQuayPoint& Into) { return LandBehind(Shore, From, Into, QuayReach * 2.0); };
	const FShoreTest InZone = [](const FQuayPoint& P) { return P.Y > -59000.0 && P.Y < 51000.0; };
	for (const bool bLarge : { false, true })
	{
		const std::vector<FDockPiece> Things = FDockPlanner(Shore, InZone, bLarge, 5).Build(Lines);
		double First = 1e9, Last = -1e9, Widest = 0.0, Before = -60000.0;
		int Cranes = 0, Sheds = 0, Stacks = 0;
		std::vector<double> Places;
		for (const FDockPiece& Thing : Things)
		{
			const std::string Name = Thing.Name;
			if (Name.find("Crane") != std::string::npos)
			{
				++Cranes;
				Places.push_back(Thing.Y);
				Check(WayToShore(Shore, { Thing.X, Thing.Y }) < 200.0, "Kran steht an der Kante", WayToShore(Shore, { Thing.X, Thing.Y }));
				Check(LandBehind(Shore, { Thing.X + std::cos(Thing.Yaw) * 500.0, Thing.Y + std::sin(Thing.Yaw) * 500.0 }, { -std::cos(Thing.Yaw), -std::sin(Thing.Yaw) }, 9000.0) < 1000.0, "Kran schaut aufs Wasser");
			}
			Sheds += Name.find("Warehouse") != std::string::npos || Name.find("Silo") != std::string::npos ? 1 : 0;
			Stacks += Name.find("Containers") != std::string::npos ? 1 : 0;
		}
		std::sort(Places.begin(), Places.end());
		for (const double Place : Places)
		{
			First = std::min(First, Place);
			Last = std::max(Last, Place);
			Widest = std::max(Widest, Place - Before);
			Before = Place;
		}
		Check(First < -50000.0 && Last > 41000.0 && Widest < 13000.0, "Kräne stehen am ganzen Ufer", Widest);
		Check(Cranes >= 12 && Sheds >= 10 && Stacks >= 15, "Kräne, Hallen und Container", Cranes * 10000.0 + Sheds * 100.0 + Stacks);
	}

	// Auch ein kurzes Stück bekommt einen Kran, eine schmale Mole keine Hallen
	const std::vector<FShorePiece> Mole = { { { -20000.0, 0.0 }, { 0.0, 0.0 } }, { { 0.0, 0.0 }, { 0.0, 2600.0 } }, { { 0.0, 2600.0 }, { -20000.0, 2600.0 } } };
	const FShoreTest Anywhere = All;
	int Cranes = 0;
	for (const FDockPiece& Thing : FDockPlanner(Mole, Anywhere, true, 1).Build(ChainShore(Mole, 50.0)))
	{
		const std::string Name = Thing.Name;
		Cranes += Name == "SM_LW_CraneSmall" ? 1 : 0;
		Check(Name == "SM_LW_CraneSmall" || Name == "SM_LW_Lamp", "auf der schmalen Mole nur Kräne und Lampen");
	}
	Check(Cranes >= 1, "Kran auf der schmalen Mole", Cranes);
	const std::vector<FShorePiece> Short = { { { 0.0, 0.0 }, { 0.0, 1500.0 } } };
	const std::vector<FDockPiece> Few = FDockPlanner(Short, Anywhere, false, 1).Build(ChainShore(Short, 50.0));
	Check(std::any_of(Few.begin(), Few.end(), [](const FDockPiece& Thing) { return std::string(Thing.Name) == "SM_LW_CraneSmall"; }), "Kran auch auf 15 m Ufer");

	// Tieferes Pflaster als hinter einer Kaimauer, und höchstens so tief wie die Zone
	FQuayPaving Paving;
	Paving.Depth = [](const FQuayPoint& From, const FQuayPoint&) { return From.Y < -30000.0 ? 1000.0 : DockDepth; };
	const FShoreLine Straight = { { { 0.0, -60000.0 }, { 0.0, 0.0 } }, false };
	const std::vector<FQuayPiece> Deep = LayoutQuay(Kit, Straight, 0, Room, Paving);
	Check(IsPaved(Deep, Kit.Width, -2900.0, -10000.0) && !IsPaved(Deep, Kit.Width, -1700.0, -40000.0) && IsPaved(Deep, Kit.Width, -1500.0, -40000.0), "Pflaster so tief wie die Zone");

	// Steht schon eine Kaimauer, kommt keine zweite dazu: nur das Pflaster dahinter, ohne Lücke
	Paving.Depth = [](const FQuayPoint&, const FQuayPoint&) { return DockDepth; };
	Paving.bOnlyBehind = true;
	std::vector<FQuayPiece> Behind = LayoutQuay(Kit, Straight, 0, Room, Paving);
	Check(!Behind.empty() && std::all_of(Behind.begin(), Behind.end(), [](const FQuayPiece& Piece) { return Piece.Slot == ESlot::QuayDeck && Piece.X < -1500.0; }), "keine zweite Mauer vor der vorhandenen");
	const std::vector<FQuayPiece> There = LayoutQuay(Kit, Straight, 0, Room);
	Behind.insert(Behind.end(), There.begin(), There.end());
	for (int Index = 0; Index < 400; ++Index)
	{
		Check(IsPaved(Behind, Kit.Width, -Hash01(Index, 5, 3) * 2990.0, -Hash01(Index, 6, 3) * 60000.0), "Pflaster schließt an die vorhandene Mauer an");
	}

	// Schiffe finden an jedem geraden Stück einen Platz, Bug und Heck am Wasser
	const std::vector<FTownPlan> Berths = DockBerths(Lines[0]);
	Check(Berths.size() == 2, "zwei gerade Stücke", static_cast<double>(Berths.size()));
	double X = 0.0, Y = 0.0, Yaw = 0.0;
	Check(!Berths.empty() && FindBerth(Berths[0], 0.0, -50000.0, 0.0, 7000.0, 900.0, [](double AtX, double) { return AtX > 0.0; }, X, Y, Yaw), "Liegeplatz am Dock");
	Check(X > 900.0 && X < 1400.0 && std::fabs(Y + 50000.0) < 1500.0 && std::fabs(std::fabs(std::sin(Yaw)) - 1.0) < 0.01, "längsseits am nächsten Platz", X);
}

struct FTestBox
{
	double X = 0.0, Y = 0.0, Yaw = 0.0, HalfX = 0.0, HalfY = 0.0;
};

/** Grundfläche der Modelle aus scripts/living-world/harbor.mjs, unabhängig vom Planer. */
static FTestBox BoxOf(const FDockPiece& Thing, const std::vector<FDockExtra>& Extras)
{
	double LowX = -10.0, HighX = 10.0, LowY = -10.0, HighY = 10.0;
	const std::string& Name = Thing.Name;
	const auto Set = [&](double AX, double BX, double AY, double BY) { LowX = AX; HighX = BX; LowY = AY; HighY = BY; };
	Thing.Extra >= 0 ? Set(Extras[static_cast<size_t>(Thing.Extra)].LowX, Extras[static_cast<size_t>(Thing.Extra)].HighX, Extras[static_cast<size_t>(Thing.Extra)].LowY, Extras[static_cast<size_t>(Thing.Extra)].HighY)
		: Name == "SM_LW_CraneBig" ? Set(-2000.0, 0.0, -1310.0, 1310.0)
		: Name == "SM_LW_CraneSmall" ? Set(-781.0, 0.0, -331.0, 331.0)
		: Name.rfind("SM_LW_Containers", 0) == 0 ? Set(-744.0, 0.0, -1230.0, 1229.0)
		: Name == "SM_LW_Warehouse" ? Set(-1060.0, 1060.0, -1840.0, 1840.0)
		: Name == "SM_LW_Tank" ? Set(-915.0, 970.0, -915.0, 970.0)
		: Name == "SM_LW_Silo" ? Set(-1240.0, 410.0, -1651.0, 2300.0) : Set(-10.0, 10.0, -10.0, 10.0);
	const double C = std::cos(Thing.Yaw), S = std::sin(Thing.Yaw), MX = (LowX + HighX) * 0.5, MY = (LowY + HighY) * 0.5;
	return { Thing.X + C * MX - S * MY, Thing.Y + S * MX + C * MY, Thing.Yaw, (HighX - LowX) * 0.5, (HighY - LowY) * 0.5 };
}

static bool Contains(const FTestBox& Box, double X, double Y)
{
	const double C = std::cos(Box.Yaw), S = std::sin(Box.Yaw), DX = X - Box.X, DY = Y - Box.Y;
	return std::fabs(DX * C + DY * S) < Box.HalfX && std::fabs(DY * C - DX * S) < Box.HalfY;
}

/** Jede Nummer eine andere Anordnung, aber immer ordentlich. */
static void CheckArrangements()
{
	const std::vector<FShorePiece> Shore = { { { 0.0, -60000.0 }, { 0.0, 0.0 } }, { { 0.0, 0.0 }, { 30000.0, 52000.0 } } };
	const auto All = [](const FQuayPoint&) { return true; };
	const std::vector<FShoreLine> Lines = CutShore(Shore, BuiltInQuay().Width, 4000.0, 50.0, All, All);
	const FShoreTest InZone = [](const FQuayPoint& P) { return P.Y > -59000.0 && P.Y < 51000.0; };
	// Schmal für die Reihe der Container, tief und schief um den Nullpunkt für die Reihe der Hallen, und eines, das nie kommt
	const std::vector<FDockExtra> Extras = { { "Bude", -300.0, 300.0, -400.0, 400.0, 500.0, 1.0 }, { "Werft", -2200.0, 0.0, -500.0, 3300.0, 2500.0, 0.5 }, { "Nie", -300.0, 300.0, -400.0, 400.0, 500.0, 0.0 } };
	const auto Same = [](const std::vector<FDockPiece>& A, const std::vector<FDockPiece>& B)
	{
		return A.size() == B.size() && std::equal(A.begin(), A.end(), B.begin(), [](const FDockPiece& X, const FDockPiece& Y) { return X.Name == Y.Name && X.X == Y.X && X.Y == Y.Y && X.Yaw == Y.Yaw && X.Pick == Y.Pick && X.Extra == Y.Extra; });
	};
	for (const bool bLarge : { false, true })
	{
		std::vector<FDockPiece> Before;
		std::set<std::string> Names;
		for (int Arrangement = 0; Arrangement < 40; ++Arrangement)
		{
			const int Seed = DockSeed(77, Arrangement);
			const std::vector<FDockExtra> Own = Arrangement % 2 ? Extras : std::vector<FDockExtra>();
			const std::vector<FDockPiece> Things = FDockPlanner(Shore, InZone, bLarge, Seed, Own).Build(Lines);
			Check(Same(Things, FDockPlanner(Shore, InZone, bLarge, Seed, Own).Build(Lines)), "Dieselbe Nummer, dieselbe Anordnung", Arrangement);
			const auto Stays = std::count_if(Things.begin(), Things.end(), [&Before](const FDockPiece& Thing) { return Thing.Name != "SM_LW_Lamp" && std::any_of(Before.begin(), Before.end(), [&Thing](const FDockPiece& Old) { return Old.Name == Thing.Name && std::hypot(Old.X - Thing.X, Old.Y - Thing.Y) < 50.0; }); });
			Check(Stays * 5 < static_cast<int>(Things.size()), "Eine andere Nummer ordnet alles anders an", static_cast<double>(Stays));
			Before = Things;

			std::vector<double> Cranes;
			int Sheds = 0, Stacks = 0;
			std::vector<int> Found(3, 0);
			std::vector<FTestBox> Boxes;
			for (const FDockPiece& Thing : Things)
			{
				Names.insert(Thing.Name);
				if (Thing.Name.find("Crane") != std::string::npos)
				{
					Cranes.push_back(Thing.Y);
				}
				Sheds += Thing.Name == "SM_LW_Warehouse" || Thing.Name == "SM_LW_Silo" || Thing.Name == "SM_LW_Tank" ? 1 : 0;
				Stacks += Thing.Name.find("Containers") != std::string::npos ? 1 : 0;
				if (Thing.Extra >= 0)
				{
					++Found[static_cast<size_t>(Thing.Extra)];
					Check(Thing.Name == Extras[static_cast<size_t>(Thing.Extra)].Name, "Eigenes Modul trägt seinen Namen", Thing.Extra);
				}
				const FTestBox Box = BoxOf(Thing, Extras);
				const double C = std::cos(Box.Yaw), S = std::sin(Box.Yaw);
				for (int Row = 0; Row <= 8; ++Row)
				{
					for (int Column = 0; Column <= 8; ++Column)
					{
						const double LX = Box.HalfX * (Row / 4.0 - 1.0), LY = Box.HalfY * (Column / 4.0 - 1.0);
						const double X = Box.X + LX * C - LY * S, Y = Box.Y + LX * S + LY * C;
						Check(std::none_of(Boxes.begin(), Boxes.end(), [X, Y](const FTestBox& Other) { return Contains(Other, X, Y); }), "Nichts steht ineinander", Arrangement * 1000.0 + static_cast<double>(Boxes.size()));
						Check(X < std::max(Y, 0.0) * 30000.0 / 52000.0 + (Thing.Name.find("Crane") != std::string::npos ? 130.0 : 1.0), "Nichts steht im Wasser", X);
					}
				}
				Boxes.push_back(Box);
			}
			std::sort(Cranes.begin(), Cranes.end());
			double Widest = 0.0;
			for (size_t Index = 1; Index < Cranes.size(); ++Index)
			{
				Widest = std::max(Widest, Cranes[Index] - Cranes[Index - 1]);
			}
			Check(Cranes.size() >= 12 && Cranes.front() < -50000.0 && Cranes.back() > 41000.0 && Widest < 13000.0, "Kräne am ganzen Ufer, egal wie gewürfelt", Widest);
			Check(Sheds >= 8 && Stacks >= 12, "Hallen und Container, egal wie gewürfelt", Sheds * 100.0 + Stacks);
			Check(Own.empty() ? Found[0] + Found[1] == 0 : Found[0] > 0 && Found[1] > 0, "Eigene Module stehen da", Found[0] * 100.0 + Found[1]);
			Check(Found[2] == 0, "Anteil 0 steht nie da", Found[2]);
		}
		Check(Names.count("SM_LW_Warehouse") && Names.count("SM_LW_Silo") && Names.count("SM_LW_Lamp") && Names.count("SM_LW_CraneBig") == (bLarge ? 1u : 0u) && Names.count("SM_LW_Tank") == (bLarge ? 1u : 0u), "Alle Bauwerke kommen vor");
	}
}

/** Der ganze Kran von oben: Portal, Ausleger und Gegengewicht. Maße aus scripts/living-world/harbor.mjs. */
static std::vector<FTestBox> CraneBoxes(const FDockPiece& Crane)
{
	const double C = std::cos(Crane.Yaw), S = std::sin(Crane.Yaw);
	const auto Box = [&](double Back, double Front, double Half) { return FTestBox{ Crane.X + C * (Back + Front) * 0.5, Crane.Y + S * (Back + Front) * 0.5, Crane.Yaw, (Front - Back) * 0.5, Half }; };
	return Crane.Name == "SM_LW_CraneBig" ? std::vector<FTestBox>{ Box(-2000.0, 0.0, 1310.0), Box(-3690.0, 5290.0, 420.0) } : std::vector<FTestBox>{ Box(-781.0, 0.0, 331.0), Box(-700.0, 1560.0, 150.0) };
}

/** Große Kräne brauchen freies Wasser und eine gerade Kante, und kein Kran steht in einem anderen. */
static void CheckCranes()
{
	const auto All = [](const FQuayPoint&) { return true; };
	// Wasser im Osten. Ein schmales Becken reicht ins Land (wie im Hafen von Hamburg), daneben lange Kanten und ein breites Becken mit Ecken
	const std::vector<std::pair<const char*, std::vector<FQuayPoint>>> Shores = {
		{ "schmales Becken", { { 0.0, -40000.0 }, { 0.0, -2500.0 }, { -9000.0, -2200.0 }, { -11000.0, 0.0 }, { -9000.0, 2200.0 }, { 0.0, 2500.0 }, { 0.0, 40000.0 } } },
		{ "breites Becken", { { 0.0, -40000.0 }, { 0.0, -12000.0 }, { -30000.0, -12000.0 }, { -30000.0, 12000.0 }, { 0.0, 12000.0 }, { 0.0, 40000.0 } } },
		{ "Zacken", { { 0.0, -30000.0 }, { -4000.0, -24000.0 }, { 0.0, -18000.0 }, { -4000.0, -12000.0 }, { 0.0, -6000.0 }, { -4000.0, 0.0 }, { 0.0, 6000.0 } } } };
	for (const auto& [Name, Points] : Shores)
	{
		std::vector<FShorePiece> Shore;
		for (size_t Index = 0; Index + 1 < Points.size(); ++Index)
		{
			Shore.push_back({ Points[Index], Points[Index + 1] });
		}
		const std::vector<FShoreLine> Lines = CutShore(Shore, BuiltInQuay().Width, 4000.0, 50.0, All, All);
		int Big = 0, InBasin = 0;
		for (int Seed = 0; Seed < 120; ++Seed)
		{
			std::vector<FDockPiece> Cranes;
			for (const FDockPiece& Thing : FDockPlanner(Shore, All, true, Seed).Build(Lines))
			{
				if (Thing.Name.find("Crane") != std::string::npos)
				{
					Cranes.push_back(Thing);
				}
			}
			for (size_t Index = 0; Index < Cranes.size(); ++Index)
			{
				const FDockPiece& Crane = Cranes[Index];
				if (Crane.Name == "SM_LW_CraneBig")
				{
					++Big;
					InBasin += Crane.X < -1000.0 ? 1 : 0;
					for (const double Along : { -5000.0, 0.0, 5000.0 })
					{
						const FQuayPoint Out{ std::cos(Crane.Yaw), std::sin(Crane.Yaw) };
						Check(LandBehind(Shore, { Crane.X + Out.X * 600.0 - Out.Y * Along, Crane.Y + Out.Y * 600.0 + Out.X * Along }, Out, 10000.0) >= 9900.0, Name, Seed);
					}
				}
				for (size_t Other = 0; Other < Index; ++Other)
				{
					for (const FTestBox& A : CraneBoxes(Crane))
					{
						for (const FTestBox& B : CraneBoxes(Cranes[Other]))
						{
							for (int Row = 0; Row <= 40; ++Row)
							{
								for (int Column = 0; Column <= 10; ++Column)
								{
									const double C = std::cos(A.Yaw), S = std::sin(A.Yaw), LX = A.HalfX * (Row / 20.0 - 1.0), LY = A.HalfY * (Column / 5.0 - 1.0);
									Check(!Contains(B, A.X + LX * C - LY * S, A.Y + LX * S + LY * C), "Kein Kran ragt in einen anderen", Seed);
								}
							}
						}
					}
				}
			}
			Check(!Cranes.empty(), "Kräne stehen auch hier", Seed);
		}
		const std::string Which = Name;
		Check(Which == "Zacken" ? Big == 0 : Big >= 240, "Große Kräne nur an langen geraden Kanten", Big);
		Check(Which == "breites Becken" ? InBasin >= 60 : InBasin == 0, "Große Kräne nur, wo ein Schiff hineinpasst", InBasin);
	}
}

/** Mehrere Häfen in einem großen Gebiet: an geraden Ufern mit freiem Wasser, verteilt, und immer dieselben. */
static void CheckHarbourSites()
{
	// Ein breiter Fluss von Süd nach Nord, am Westufer ein schmaler Kanal, am Ostufer Zacken, zu kurz für einen Hafen
	std::vector<FShorePiece> Shore = { { { 0.0, -200000.0 }, { 0.0, -3000.0 } }, { { 0.0, -3000.0 }, { -60000.0, -3000.0 } }, { { -60000.0, -3000.0 }, { -60000.0, 3000.0 } }, { { -60000.0, 3000.0 }, { 0.0, 3000.0 } }, { { 0.0, 3000.0 }, { 0.0, 200000.0 } } };
	for (double Y = 200000.0; Y > -200000.0; Y -= 10000.0)
	{
		Shore.push_back({ { 50000.0, Y }, { 46000.0, Y - 5000.0 } });
		Shore.push_back({ { 46000.0, Y - 5000.0 }, { 50000.0, Y - 10000.0 } });
	}
	FHarbourRules Rules;
	Rules.Radius = 200000.0;
	Rules.Most = HarboursFor(Rules.Radius);
	const std::vector<FHarbourSite> Sites = FindHarbourSites(Shore, Shore, Rules);
	Check(Rules.Most == 6 && Sites.size() >= 5 && Sites.size() <= 6, "Mehrere Häfen in einem großen Gebiet", static_cast<double>(Sites.size()));
	double South = 0.0, North = 0.0;
	for (size_t Index = 0; Index < Sites.size(); ++Index)
	{
		const FHarbourSite& Site = Sites[Index];
		Check(std::fabs(Site.X) < 1.0 && std::fabs(Site.Yaw) < 0.01, "Am geraden Ufer, Blick aufs Wasser", Site.X);
		Check(Site.Length >= Rules.LeastLength && Site.Length <= Rules.MostLength && Site.Water >= Rules.Water, "Lang genug und mit freiem Wasser", Site.Length);
		for (size_t Other = 0; Other < Index; ++Other)
		{
			Check(std::hypot(Site.X - Sites[Other].X, Site.Y - Sites[Other].Y) >= (Site.Length + Sites[Other].Length) * 0.5 + Rules.Gap, "Abstand zwischen zwei Häfen", static_cast<double>(Index));
		}
		South = std::min(South, Site.Y);
		North = std::max(North, Site.Y);
	}
	Check(!Sites.empty() && std::fabs(Sites[0].Y) < 60000.0, "Der erste nahe der Mitte", Sites.empty() ? 0.0 : Sites[0].Y);
	Check(South < -90000.0 && North > 90000.0, "Über das Gebiet verteilt", North - South);
	const std::vector<FHarbourSite> Again = FindHarbourSites(Shore, Shore, Rules);
	Check(Again.size() == Sites.size() && std::equal(Again.begin(), Again.end(), Sites.begin(), [](const FHarbourSite& A, const FHarbourSite& B) { return A.X == B.X && A.Y == B.Y; }), "Immer dieselben Orte");
	Check(HarboursFor(20000.0) == 1 && HarboursFor(500000.0) == 13 && HarboursFor(5.0e6) == 14, "Mehr Häfen in größeren Gebieten", HarboursFor(500000.0));

	// Nur ein Hafen ohne Häuser, so lang wie bestellt
	const FGroundGrid Ground = FlatCoast(20000.0);
	FTownInput In;
	In.Population = 2000.0;
	In.bPort = true;
	In.bOnlyHarbour = true;
	In.QuayLength = 24000.0;
	In.HarbourDepth = 1200.0;
	const FTownPlan Plan = FTownPlanner(In, Ground).Build();
	int Quays = 0, Cranes = 0;
	for (const FPart& Part : Plan.Parts)
	{
		const std::string& Name = Plan.Names[static_cast<size_t>(Part.Name)];
		Quays += Name == "SM_LW_Quay" ? 1 : 0;
		Cranes += Name == "SM_LW_CraneBig" ? 1 : 0;
		Check(Name != "SM_LW_Pier" && Name.find("Landmark") == std::string::npos, "Nur ein Hafen");
	}
	Check(Plan.Houses == 0 && Quays == 80 && Cranes >= 1 && !Plan.Basins.empty(), "Hafen ohne Häuser", Quays * 100.0 + Cranes);
}

int main(int ArgumentCount, char** Arguments)
{
	if (ArgumentCount > 1 && std::strcmp(Arguments[1], "houses") == 0)
	{
		PrintHouses();
		return 0;
	}
	if (ArgumentCount > 1 && std::strcmp(Arguments[1], "quays") == 0)
	{
		PrintQuays();
		return 0;
	}
	CheckTowns();
	CheckQuays();
	CheckStructures();
	CheckDocks();
	CheckCranes();
	CheckHarbourSites();
	CheckArrangements();
	return Failed;
}
