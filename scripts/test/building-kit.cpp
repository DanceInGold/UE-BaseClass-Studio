// Druckt Häuser und Orte aus eigenen Modulen, ohne Unreal. Aufruf durch building-kit.test.mjs.
#include "TownPlanner.h"
#include <cstdio>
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
		std::printf("slot %s %s\n", SlotName(static_cast<ESlot>(Slot)), SlotName(StandIn(static_cast<ESlot>(Slot))));
	}
	const std::vector<FKitRules> Kits = { MakeKit("Giebel", false), MakeKit("Flach", true) };
	for (const FKitRules& Kit : Kits)
	{
		for (int Seed = 0; Seed < 40; ++Seed)
		{
			const FHouseSpec House = SizeHouse(Kit, Hash01(Seed, 0, 7), Hash01(Seed, 1, 7), 1 + Seed % 7, Seed % 3 == 0, Seed * 37);
			std::printf("house %s %d %d %d\n", Kit.Name.c_str(), House.Wide, House.Deep, House.Floors);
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
					std::printf("%s %.3f %.3f %.3f %d\n", Module.c_str(), Piece.X + 0.0, Piece.Y + 0.0, Piece.Z, Piece.Turn);
				}
			}
		}
	}
	std::vector<FKitRules> Choice = Kits;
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

int main(int ArgumentCount, char** Arguments)
{
	if (ArgumentCount > 1 && std::strcmp(Arguments[1], "houses") == 0)
	{
		PrintHouses();
		return 0;
	}
	CheckTowns();
	return Failed;
}
