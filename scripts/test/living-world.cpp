// Prüft den reinen Rechenkern der lebendigen Welt ohne Unreal. Aufruf durch living-world.test.mjs.
#include "LivingBow.h"
#include "TownPlanner.h"
#include <cstdio>
#include <set>
#include <string>

using namespace BcsLiving;

static int Failed = 0;
static void Check(bool bOk, const char* What, double Value)
{
	if (!bOk)
	{
		std::printf("FEHLER %s: %f\n", What, Value);
		++Failed;
	}
}

/** Zahlen für die App: app/src/living/seaWaves.ts rechnet dieselben Wellen, siehe seaWaves.fixture.json. */
static int PrintSeas()
{
	std::printf("[");
	bool bFirst = true;
	for (const double Wind : { 0.0, 3.5, 9.0, 25.0 })
	{
		for (const double Fetch : { 5.0, 30.0, 300.0 })
		{
			for (const double Scale : { 0.0, 0.4, 1.0, 3.0 })
			{
				const std::vector<FWave> Waves = ComputeWaves(Wind, 1.309, Fetch, 1.1 * Smooth(15.0, 220.0, Fetch), 2.2, Scale);
				std::printf("%s\n  { \"wind\": %g, \"fetch\": %g, \"scale\": %g, \"height\": %.6f, \"length\": %.4f, \"amplitude\": %.6f }", bFirst ? "" : ",", Wind, Fetch, Scale, HeightOf(Waves), Waves[0].Length, Waves[0].Amplitude);
				bFirst = false;
			}
		}
	}
	std::printf("\n]\n");
	return 0;
}

/** Zahlen für die App: app/src/living/shipWater.ts, siehe shipWater.fixture.json. Alles in cm wie im Plugin. */
static int PrintShips()
{
	std::printf("[");
	bool bFirst = true;
	for (const double Speed : { 0.0, 200.0, 770.0, 1543.0 })
	{
		for (const double Turn : { 0.0, 0.05 })
		{
			for (const double Rough : { 0.0, 0.7 })
			{
				const FFoamMaker Hull = HullFoam(Speed, 400.0, Rough);
				const FFoamMaker Trail = TrailFoam(Speed, 400.0, 80.0, Rough);
				std::printf("%s\n  { \"speed\": %g, \"turn\": %g, \"rough\": %g, \"push\": %.5f, \"hull\": [%.5f, %.5f, %.5f, %.5f, %.5f, %.5f, %.5f], \"trail\": [%.5f, %.5f, %.5f, %.5f, %.5f, %.5f, %.5f] }", bFirst ? "" : ",", Speed, Turn, Rough, BowPush(Speed, 400.0, 1500.0, Turn),
					Hull.WideBow, Hull.WideStern, Hull.Strength, Hull.Share, Hull.Loss, Hull.Spread, Hull.Tear, Trail.WideBow, Trail.WideStern, Trail.Strength, Trail.Share, Trail.Loss, Trail.Spread, Trail.Tear);
				bFirst = false;
			}
		}
	}
	std::printf("\n]\n");
	return 0;
}

/** Zahlen für die App: app/src/living/weather.ts, siehe weather.fixture.json. Bis zur neunten Zeile der Himmel, danach das Wetter. */
static int PrintWeathers()
{
	std::printf("[");
	for (const double Day : { 1.0, 121.0, 250.0 })
	{
		for (const double Latitude : { -20.0, 15.0, 54.0 })
		{
			const FSky Sky = ComputeSky(1767268800.0 + Day * 86400.0 + Latitude * 1000.0, Latitude, 10.0);
			std::printf("%s\n  { \"day\": %g, \"latitude\": %g, \"sky\": [%.5f, %.5f, %.5f, %.5f, %.5f, %.5f] }", Day > 1.0 || Latitude > -20.0 ? "," : "", Day, Latitude, Sky.SunHeight, Sky.MoonHeight, Sky.MoonLight, Sky.SolarHour, Sky.Sun.X, Sky.Sun.Y);
		}
	}
	for (int Kind = 1; Kind < static_cast<int>(EWeatherPreset::Count); ++Kind)
	{
		for (const double Clouds : { -0.5, 0.0, 0.3 })
		{
			FWeatherScale Scale;
			Scale.Clouds = Clouds;
			Scale.Rain = Scale.Fog = 0.5;
			Scale.Wind = 2.0;
			Scale.Thunder = 3.0;
			const FWeather W = ScaleWeather(PresetWeather(static_cast<EWeatherPreset>(Kind), FWeather()), Scale);
			std::printf(",\n  { \"kind\": \"%s\", \"clouds\": %g, \"weather\": [%.5f, %.5f, %.5f, %.5f, %.5f, %.5f, %.5f, %.5f] }", PresetName(static_cast<EWeatherPreset>(Kind)), Clouds, W.Clouds, W.Kind, W.Rain, W.Snow, W.Fog, W.Haze, W.Thunder, W.Wind);
		}
	}
	std::printf("\n]\n");
	return 0;
}

/** Beispielküste: das Land liegt bei positivem X, das Ufer schwingt um 90 m. Rechnet genauso in app/src/living/land.ts. */
static double SampleShore(double X, double Y)
{
	return X - 9000.0 * std::sin(Y / 60000.0);
}

static FGroundGrid SampleGround(const FTownInput& In)
{
	FGroundGrid Ground;
	Ground.Reset(0.0, 0.0, TownExtent(In.Population) * 1.3 + 20000.0, 1200.0);
	for (int J = 0; J < Ground.CountY; ++J)
	{
		for (int I = 0; I < Ground.CountX; ++I)
		{
			const double D = SampleShore(Ground.MinX + I * Ground.Step, Ground.MinY + J * Ground.Step);
			Ground.Height[static_cast<size_t>(J * Ground.CountX + I)] = static_cast<float>(D < 0.0 ? std::fmax(-3000.0, D * 0.08) : std::fmin(260.0, D * 0.09) + Smooth(6000.0, 90000.0, D) * 3000.0);
			Ground.Shore[static_cast<size_t>(J * Ground.CountX + I)] = static_cast<float>(Limit(D, -60000.0, 60000.0));
		}
	}
	return Ground;
}

/** Städte für die App, siehe towns.fixture.json: ein Hafenort mit 20.000 Einwohnern in sieben Größen. Alles in m. Teile außer Häusern haben eine Art: 0 Kai, 1 Kran, 2 Kirche oder Turm, 3 Halle, 4 Steg, 5 Container. */
static int PrintTowns()
{
	std::printf("[");
	bool bFirst = true;
	for (const double Size : { 0.3, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0 })
	{
		FTownInput In;
		In.Population = 20000.0 * Size;
		In.bPort = true;
		In.Seed = 4;
		const FGroundGrid Ground = SampleGround(In);
		const FTownPlan Plan = FTownPlanner(In, Ground).Build();
		// Alle Teile eines Hauses haben dieselbe Zahl, seine Ecken geben den Umriss
		struct FHouse { double MinX = 1e9, MaxX = -1e9, MinY = 1e9, MaxY = -1e9, Yaw = 0.0, Low = 1e9, High = -1e9; };
		std::vector<std::pair<float, FHouse>> Houses;
		std::string Things;
		for (const FPart& Part : Plan.Parts)
		{
			const std::string& Name = Plan.Names[static_cast<size_t>(Part.Name)];
			const auto Has = [&Name](const char* Word) { return Name.find(Word) != std::string::npos; };
			if (Has("North_Foot"))
			{
				if (Houses.empty() || Houses.back().first != Part.House)
				{
					Houses.push_back({ Part.House, FHouse() });
					Houses.back().second.Yaw = Part.Yaw;
				}
				FHouse& House = Houses.back().second;
				const double C = std::cos(House.Yaw), S = std::sin(House.Yaw), LX = Part.X * C + Part.Y * S, LY = Part.Y * C - Part.X * S;
				House.MinX = std::min(House.MinX, LX);
				House.MaxX = std::max(House.MaxX, LX);
				House.MinY = std::min(House.MinY, LY);
				House.MaxY = std::max(House.MaxY, LY);
				House.Low = std::min(House.Low, Part.Z);
			}
			else if (Has("North_Roof") && !Houses.empty() && Houses.back().first == Part.House)
			{
				Houses.back().second.High = std::max(Houses.back().second.High, Part.Z);
			}
			const int Kind = Has("Quay") ? 0 : Has("Crane") ? 1 : Has("Church") || Has("Landmark") || Has("Lighthouse") ? 2 : Has("Warehouse") || Has("Silo") || Has("Tank") ? 3 : Has("Pier") ? 4 : Has("Containers") ? 5 : -1;
			if (Kind >= 0)
			{
				char Text[96];
				std::snprintf(Text, sizeof(Text), "%s%d,%.1f,%.1f,%.1f,%.2f", Things.empty() ? "" : ",", Kind, Part.X / 100.0, Part.Y / 100.0, Part.Z / 100.0, Part.Yaw);
				Things += Text;
			}
		}
		std::printf("%s\n  { \"size\": %g, \"count\": %d, \"houses\": [", bFirst ? "" : ",", Size, Plan.Houses);
		bFirst = false;
		bool bComma = false;
		for (const auto& [Key, House] : Houses)
		{
			const double C = std::cos(House.Yaw), S = std::sin(House.Yaw), LX = (House.MinX + House.MaxX) * 0.5, LY = (House.MinY + House.MaxY) * 0.5;
			std::printf("%s%.1f,%.1f,%.1f,%.2f,%.1f,%.1f,%.1f", bComma ? "," : "", (LX * C - LY * S) / 100.0, (LX * S + LY * C) / 100.0, House.Low / 100.0, House.Yaw, (House.MaxX - House.MinX) / 100.0, (House.MaxY - House.MinY) / 100.0, std::max(House.High - House.Low, 300.0) / 100.0);
			bComma = true;
		}
		std::printf("], \"things\": [%s], \"boats\": [", Things.c_str());
		bComma = false;
		for (const FBoatPlace& Boat : Plan.Boats)
		{
			std::printf("%s%.1f,%.1f,%.2f", bComma ? "," : "", Boat.X / 100.0, Boat.Y / 100.0, Boat.Yaw);
			bComma = true;
		}
		std::printf("] }");
	}
	std::printf("\n]\n");
	return 0;
}

/** Ein Schiff mit 9,2 m halber Breite und 8,5 m Tiefgang kommt vom Kai bis an den Rand: Boden wie im Weltsystem (BcsTerrain::GroundAt, Dig). */
/** Neu gewürfelt: Im Hafen steht alles woanders, die Stadt bleibt Haus für Haus gleich. */
static void CheckNewArrangement(FTownInput In, const FGroundGrid& Ground, const char* Name)
{
	const auto Split = [&In, &Ground](int Arrangement, int& OutOwn)
	{
		In.Arrangement = Arrangement;
		const FTownPlan Plan = FTownPlanner(In, Ground).Build();
		std::pair<std::set<std::string>, std::set<std::string>> Out;
		OutOwn = 0;
		for (const FPart& Part : Plan.Parts)
		{
			const std::string& Label = Plan.Names[static_cast<size_t>(Part.Name)];
			bool bHarbour = Label == "Bude";
			for (const char* Kind : { "Crane", "Containers", "Warehouse", "Silo", "Tank", "SM_LW_Lamp" })
			{
				bHarbour = bHarbour || Label.find(Kind) != std::string::npos;
			}
			OutOwn += Label == "Bude" ? 1 : 0;
			(bHarbour ? Out.first : Out.second).insert(Label + " " + std::to_string(Part.X) + " " + std::to_string(Part.Y) + " " + std::to_string(Part.Light));
		}
		return Out;
	};
	int Own = 0;
	const auto First = Split(0, Own);
	Check(Own == 0, Name, Own);
	Check(Split(0, Own) == First, "Dieselbe Nummer, derselbe Hafen", 0.0);
	const auto Next = Split(1, Own);
	Check(Next.first != First.first, "Neu gewürfelter Hafen", static_cast<double>(Next.first.size()));
	Check(Next.second == First.second, "Die Stadt bleibt beim Würfeln gleich", static_cast<double>(Next.second.size()) - static_cast<double>(First.second.size()));
	In.Extras = { { "Bude", -300.0, 300.0, -400.0, 400.0, 500.0, 1.0 } };
	Split(1, Own);
	Check(Own > 0, "Eigenes Modul steht im Hafen", Own);
}

static void CheckHarbour(const std::function<double(double, double)>& Shore, double Population, const char* Name)
{
	FTownInput In;
	In.Population = Population;
	In.bPort = true;
	In.Seed = 4;
	In.HarbourDepth = 1200.0;
	In.ShipHalfLength = 7125.0;
	In.ShipHalfWidth = 920.0;
	FGroundGrid Ground;
	const double Radius = TownExtent(Population) * 1.05 + 24000.0;
	Ground.Reset(0.0, 0.0, Radius, Limit(Radius / 130.0, 1000.0, 1700.0));
	for (int Cell = 0; Cell < Ground.CountX * Ground.CountY; ++Cell)
	{
		const double D = Limit(Shore(Ground.MinX + Cell % Ground.CountX * Ground.Step, Ground.MinY + Cell / Ground.CountX * Ground.Step), -60000.0, 60000.0);
		Ground.Height[static_cast<size_t>(Cell)] = static_cast<float>(D < 0.0 ? D * 0.035 : std::fmin(260.0, D * 0.09));
		Ground.Shore[static_cast<size_t>(Cell)] = static_cast<float>(D);
	}
	const FTownPlan Plan = FTownPlanner(In, Ground).Build();
	Check(!Plan.Basins.empty() && Plan.Basins.size() < 25, Name, static_cast<double>(Plan.Basins.size()));
	// Der ausgehobene Boden ändert den Plan nicht, sonst würde ein Ort sich selbst immer wieder neu bauen
	for (float& Height : Ground.Height)
	{
		Height = Height < 0.f ? Height - 900.f : Height;
	}
	CheckNewArrangement(In, Ground, "Hafen am eigenen Kai");
	const FTownPlan Again = FTownPlanner(In, Ground).Build();
	Check(Again.Basins.size() == Plan.Basins.size() && Again.Parts.size() == Plan.Parts.size(), "Tiefes Wasser ändert den Plan nicht", static_cast<double>(Again.Basins.size()));

	// Für ein Dock gräbt der Ort nur, die Mauer baut die Zone
	FTownInput Water = In;
	Water.bOnlyWater = true;
	const FTownPlan Dug = FTownPlanner(Water, Ground).Build();
	Check(!Dug.Basins.empty() && Dug.Basins.size() < 25 && Dug.Parts.empty() && Dug.Boats.empty(), "Nur tiefes Wasser für ein Dock", static_cast<double>(Dug.Basins.size()));

	const auto Depth = [&Plan, &Shore](double X, double Y)
	{
		const double Off = -Shore(X, Y);
		if (Off <= 0.0)
		{
			return -1000.0;
		}
		const double Far = std::min(Off, 60000.0) / 60000.0;
		double Best = std::min(Off * 0.035 + 3150.0 * Far * Far, 3000.0);
		for (const FBasin& Basin : Plan.Basins)
		{
			const double C = std::cos(Basin.Yaw), S = std::sin(Basin.Yaw), DX = X - Basin.X, DY = Y - Basin.Y;
			const double Along = std::max(std::fabs(DX * C + DY * S) - Basin.HalfLength, 0.0), Across = std::max(std::fabs(DY * C - DX * S) - Basin.HalfWidth, 0.0);
			Best = std::max(Best, Plan.HarbourDepth - std::hypot(Along, Across) * 0.5);
		}
		return Best;
	};
	double X = 0.0, Y = 0.0, Yaw = 0.0;
	const bool bBerth = FindBerth(Plan, 0.0, 0.0, 0.0, In.ShipHalfLength, In.ShipHalfWidth, [&Depth](double AtX, double AtY) { return Depth(AtX, AtY) > 900.0; }, X, Y, Yaw);
	Check(bBerth, "Tiefer Liegeplatz am Kai", 0.0);
	// Vom Liegeplatz aus alles, wo der Rumpf quer passt
	constexpr double Step = 500.0;
	const int Count = static_cast<int>(Radius * 2.0 / Step);
	std::vector<char> Seen(static_cast<size_t>(Count) * Count, 0);
	std::vector<int> Open = { static_cast<int>((Y + Radius) / Step) * Count + static_cast<int>((X + Radius) / Step) };
	bool bOut = false;
	while (bBerth && !Open.empty() && !bOut)
	{
		const int Cell = Open.back();
		Open.pop_back();
		const int IX = Cell % Count, IY = Cell / Count;
		if (Seen[static_cast<size_t>(Cell)])
		{
			continue;
		}
		Seen[static_cast<size_t>(Cell)] = 1;
		const double AtX = IX * Step - Radius, AtY = IY * Step - Radius;
		bool bFits = true;
		for (int Turn = 0; Turn < 8 && bFits; ++Turn)
		{
			bFits = Depth(AtX + std::cos(Turn * Pi / 4.0) * 920.0, AtY + std::sin(Turn * Pi / 4.0) * 920.0) > 900.0;
		}
		if (!bFits)
		{
			continue;
		}
		bOut = IX < 3 || IY < 3 || IX > Count - 4 || IY > Count - 4;
		for (const int Next : { Cell - 1, Cell + 1, Cell - Count, Cell + Count })
		{
			if (Next >= 0 && Next < Count * Count)
			{
				Open.push_back(Next);
			}
		}
	}
	Check(bOut, "Weg vom Kai aufs Meer ist tief genug", static_cast<double>(Plan.Basins.size()));
}

int main(int ArgumentCount, char** Arguments)
{
	if (ArgumentCount > 1)
	{
		if (Arguments[1][0] == 't')
		{
			return PrintTowns();
		}
		if (Arguments[1][0] == 'w')
		{
			return PrintWeathers();
		}
		return Arguments[1][0] == 's' && Arguments[1][1] == 'h' ? PrintShips() : PrintSeas();
	}
	// Höchststand der Sonne: 90 Grad minus Breite plus Neigung der Erdachse
	const FSky Summer = ComputeSky(1782040800.0, 53.55, 10.0); // 21.6.2026, 11:20 UTC
	Check(std::fabs(Summer.SunHeight - 59.9) < 0.2, "Hamburg im Juni", Summer.SunHeight);
	const FSky Winter = ComputeSky(1797852000.0, 53.55, 10.0); // 21.12.2026, 11:20 UTC
	Check(std::fabs(Winter.SunHeight - 13.0) < 0.2, "Hamburg im Dezember", Winter.SunHeight);
	Check(Winter.Sun.X < -0.9 && std::fabs(Winter.Sun.Y) < 0.1, "Mittagssonne steht im Süden", Winter.Sun.X);
	const FSky North = ComputeSky(1782079200.0, 78.0, 15.0); // Mitternacht im Juni auf Spitzbergen
	Check(North.SunHeight > 0.0, "Mitternachtssonne", North.SunHeight);
	const FSky South = ComputeSky(1797852000.0, -33.9, 10.0);
	Check(South.Sun.X > 0.0 || South.SunHeight > 75.0, "Auf der Südhalbkugel steht die Sonne hoch", South.SunHeight);

	// Vollmond am 24.12.2026 gegen 1:30 UTC, Neumond am 9.12.2026
	Check(ComputeSky(1798075800.0, 20.0, 0.0).MoonLight > 0.97, "Vollmond", ComputeSky(1798075800.0, 20.0, 0.0).MoonLight);
	Check(ComputeSky(1796774400.0, 20.0, 0.0).MoonLight < 0.03, "Neumond", ComputeSky(1796774400.0, 20.0, 0.0).MoonLight);

	// Wetter bleibt ein ganzes Jahr in seinen Grenzen und springt nicht
	const double Places[][2] = { { 53.9, 8.7 }, { 25.0, 55.0 }, { -8.7, 115.0 }, { -55.9, -67.2 }, { 78.0, 15.0 } };
	for (const auto& Place : Places)
	{
		double Before = -1.0;
		double Rainy = 0.0;
		int Count = 0;
		for (double Time = 1767225600.0; Time < 1767225600.0 + 365.0 * 86400.0; Time += 1800.0)
		{
			const FWeather W = ComputeWeather(Time, Place[0], Place[1], ComputeSky(Time, Place[0], Place[1]).SolarHour);
			Check(W.Clouds >= 0.0 && W.Clouds <= 1.0 && W.Rain >= 0.0 && W.Rain <= 1.0 && W.Snow >= 0.0 && W.Snow <= 1.0 && W.Fog >= 0.0 && W.Fog <= 1.0, "Wetter in Grenzen", W.Clouds);
			Check(W.Wind >= 0.0 && W.Wind < 45.0, "Wind in Grenzen", W.Wind);
			Check(Before < 0.0 || std::fabs(W.Clouds - Before) < 0.35, "Wolken springen nicht", W.Clouds - Before);
			Before = W.Clouds;
			Rainy += W.Rain + W.Snow > 0.1 ? 1.0 : 0.0;
			++Count;
			if (Failed > 5)
			{
				return 1;
			}
		}
		Check(Rainy / Count < 0.5, "Es regnet nicht immer", Rainy / Count);
	}

	// Vorgaben von außen, z. B. Zonen: Gewicht mischt, der höhere Rang liegt oben, bei gleichem Rang der spätere
	Check(MixWishes(1.0, {}) == 1.0, "Ohne Vorgabe gilt der eigene Wert", MixWishes(1.0, {}));
	Check(std::fabs(MixWishes(1.0, { { 3.0, 0.5, 0 } }) - 2.0) < 1e-9, "Halbes Gewicht liegt dazwischen", MixWishes(1.0, { { 3.0, 0.5, 0 } }));
	Check(MixWishes(1.0, { { 3.0, 1.0, 5 }, { 0.0, 1.0, 1 } }) == 3.0, "Der höhere Rang gewinnt", MixWishes(1.0, { { 3.0, 1.0, 5 }, { 0.0, 1.0, 1 } }));
	Check(MixWishes(1.0, { { 3.0, 1.0, 1 }, { 2.0, 1.0, 1 } }) == 2.0, "Bei gleichem Rang gewinnt der spätere", MixWishes(1.0, { { 3.0, 1.0, 1 }, { 2.0, 1.0, 1 } }));
	Check(MixWishes(1.0, { { 3.0, 7.0, 0 } }) == 3.0, "Mehr als ganz geht nicht", MixWishes(1.0, { { 3.0, 7.0, 0 } }));

	// Die Wellen im Wasser haben zusammen die Höhe, die zum Wind gehört
	double Smaller = 0.0;
	for (const double Wind : { 3.0, 8.0, 15.0, 25.0 })
	{
		double Energy = 0.0;
		for (const FWave& Wave : ComputeWaves(Wind, 1.0, 800.0, 0.0, 2.0, 1.0))
		{
			Energy += Wave.Amplitude * Wave.Amplitude * 0.5;
		}
		const double Height = 4.0 * std::sqrt(Energy) / 100.0;
		// Bei 3 m/s sind die Wellen so kurz, dass nur noch die Textur sie zeigt
		Check(Wind < 5.0 || std::fabs(Height / SignificantHeight(Wind, 800.0) - 1.0) < 0.3, "Wellenhöhe passt zum Wind", Height);
		Check(Height > Smaller, "Mehr Wind, höhere Wellen", Height);
		Smaller = Height;
	}

	// Eine Hafenstadt in jedem Baustil: Häuser stehen an Land, Boote im Wasser, zweimal dasselbe Ergebnis
	for (int Style = 0; Style < 8; ++Style)
	{
		FTownInput In;
		In.Style = Style;
		In.Population = 30000.0;
		In.bPort = true;
		In.Seed = 4;
		const FGroundGrid Ground = SampleGround(In);
		const FTownPlan Plan = FTownPlanner(In, Ground).Build();
		const FTownPlan Again = FTownPlanner(In, Ground).Build();
		Check(Plan.Houses > 40, "Häuser in der Stadt", Plan.Houses);
		Check(Plan.Parts.size() == Again.Parts.size() && Plan.Boats.size() == Again.Boats.size(), "Zweimal dieselbe Stadt", static_cast<double>(Plan.Parts.size()));
		Check(!Plan.Boats.empty(), "Boote im Hafen", 0.0);
		for (const FBoatPlace& Boat : Plan.Boats)
		{
			Check(SampleShore(Boat.X, Boat.Y) < 200.0, "Boot im Wasser", SampleShore(Boat.X, Boat.Y));
		}
		// Liegeplatz am Kai: der Rumpf schwimmt ganz, liegt dicht am Kai und zeigt mit dem Bug dorthin, wohin er schon zeigte
		const auto IsWater = [](double X, double Y) { return SampleShore(X, Y) < 0.0; };
		for (const double Length : { 1200.0, 7500.0 })
		{
			for (const double Heading : { 1.2, -1.9 })
			{
				double BerthX = 0.0, BerthY = 0.0, BerthYaw = 0.0;
				const double Width = Length * 0.14;
				Check(FindBerth(Plan, -20000.0, 3000.0, Heading, Length, Width, IsWater, BerthX, BerthY, BerthYaw), "Liegeplatz gefunden", Length);
				double Nearest = 1.0e9;
				for (const FPart& Part : Plan.Parts)
				{
					if (Plan.Names[static_cast<size_t>(Part.Name)] == "SM_LW_Quay")
					{
						Nearest = std::min(Nearest, (BerthX - Part.X) * std::cos(Part.Yaw) + (BerthY - Part.Y) * std::sin(Part.Yaw));
					}
				}
				Check(std::fabs(Nearest - Width - 150.0) < 1.0, "Rumpf liegt dicht am Kai", Nearest - Width);
				Check(std::cos(BerthYaw - Heading) >= 0.0, "Bug zeigt zur alten Seite", BerthYaw);
				Check(SampleShore(BerthX + std::cos(BerthYaw) * Length, BerthY + std::sin(BerthYaw) * Length) < 0.0, "Bug im Wasser", BerthX);
			}
		}
		double NoX = 0.0, NoY = 0.0, NoYaw = 0.0;
		Check(!FindBerth(Plan, 0.0, 0.0, 0.0, 7500.0, 1000.0, [](double, double) { return false; }, NoX, NoY, NoYaw), "Ohne Wasser kein Liegeplatz", NoX);
		Check(!FindBerth(FTownPlan(), 0.0, 0.0, 0.0, 7500.0, 1000.0, IsWater, NoX, NoY, NoYaw), "Ohne Kai kein Liegeplatz", NoX);
		for (const FPart& Part : Plan.Parts)
		{
			Check(std::isfinite(Part.X + Part.Y + Part.Z + Part.Yaw), "Teil hat einen Platz", Part.X);
		}
	}

	// Steht am Ufer schon eine Kaimauer, baut der Hafen keine zweite davor und stellt Kräne und Hallen auf die vorhandene
	{
		FTownInput In;
		In.Population = 30000.0;
		In.bPort = true;
		In.Seed = 4;
		In.HarbourDepth = 1200.0;
		FShoreLine Wall;
		for (double Y = -60000.0; Y <= 60000.0; Y += 500.0)
		{
			double Water = 40000.0, Land = -40000.0;
			for (int Step = 0; Step < 40; ++Step)
			{
				const double X = (Water + Land) * 0.5;
				(SampleShore(X, Y) < 0.0 ? Water : Land) = X;
			}
			Wall.Points.push_back({ Land, Y });
		}
		FGroundGrid Ground = SampleGround(In);
		for (size_t Cell = 0; Cell < Ground.Shore.size(); ++Cell)
		{
			// So flach macht das Weltsystem den Boden hinter der Mauer
			Ground.Height[Cell] = Ground.Shore[Cell] > 0.f && Ground.Shore[Cell] < 9000.f ? 308.f : Ground.Height[Cell];
		}
		AppendShore({ Wall }, In.Walls.Shore);
		In.Walls.Lines = { Wall };
		const FTownPlan Plan = FTownPlanner(In, Ground).Build();
		int Quays = 0, Cranes = 0, Halls = 0;
		for (const FPart& Part : Plan.Parts)
		{
			const std::string& Name = Plan.Names[static_cast<size_t>(Part.Name)];
			Quays += Name == "SM_LW_Quay" ? 1 : 0;
			Halls += Name == "SM_LW_Warehouse" || Name == "SM_LW_Silo" ? 1 : 0;
			if (Name.find("Crane") != std::string::npos)
			{
				++Cranes;
				Check(WayToShore(In.Walls.Shore, { Part.X, Part.Y }) < 200.0, "Kran steht auf der vorhandenen Mauer", Part.Y);
			}
		}
		Check(Quays == 0, "Keine zweite Kaimauer vor der vorhandenen", Quays);
		Check(Cranes >= 2 && Halls >= 1 && Plan.Houses > 40 && !Plan.Boats.empty() && !Plan.Basins.empty(), "Hafen auf der vorhandenen Mauer", Cranes * 100.0 + Halls);
		double Long = 0.0;
		for (const FShoreLine& Line : Plan.Walls)
		{
			Long += ShoreLength(Line);
		}
		Check(Long > 6000.0 && Long < 30000.0, "Hafen so lang wie sonst auch", Long);

		CheckNewArrangement(In, Ground, "Hafen auf der Mauer");

		// Endet die Mauer ein Stück weiter, baut der Hafen seinen Kai nur bis dorthin
		FShoreLine Beside;
		for (const FQuayPoint& Point : Wall.Points)
		{
			if (Point.Y > 5000.0)
			{
				Beside.Points.push_back(Point);
			}
		}
		In.Walls.Lines = { Beside };
		const FTownPlan Next = FTownPlanner(In, Ground).Build();
		std::vector<FShorePiece> There;
		AppendShore(In.Walls.Lines, There);
		int Own = 0;
		for (const FPart& Part : Next.Parts)
		{
			if (Next.Names[static_cast<size_t>(Part.Name)] == "SM_LW_Quay")
			{
				++Own;
				Check(WayToShore(There, { Part.X, Part.Y }) > 1000.0, "Eigener Kai endet vor der vorhandenen Mauer", Part.Y);
			}
		}
		Check(Own > 0, "Eigener Kai neben der Mauer", Own);
	}

	// Beim ersten Besuch ist oft erst grobes Gelände da: Der Hafen fehlt oder steht falsch. Kommt das feine, muss der Ort neu geplant werden
	{
		FTownInput In;
		In.Population = 30000.0;
		In.bPort = true;
		In.Seed = 4;
		const auto HasQuay = [](const FTownPlan& Plan) { return std::find(Plan.Names.begin(), Plan.Names.end(), "SM_LW_Quay") != Plan.Names.end(); };
		const auto ReadFine = [](double X, double Y, double& Shore) { Shore = Limit(SampleShore(X, Y), -60000.0, 60000.0); return true; };
		const FGroundGrid Fine = SampleGround(In);
		FGroundGrid Coarse = Fine;
		for (size_t Cell = 0; Cell < Coarse.Shore.size(); ++Cell)
		{
			// Draußen steht noch nichts
			if (Coarse.Shore[Cell] < -500.f)
			{
				Coarse.Height[Cell] = -99999.f;
				Coarse.Shore[Cell] = -60000.f;
			}
		}
		Check(HasQuay(FTownPlanner(In, Fine).Build()), "Hafen auf feinem Gelände", 0.0);
		Check(!HasQuay(FTownPlanner(In, Coarse).Build()), "Kein Hafen auf halbem Gelände", 0.0);
		Check(HasCoastChanged(TakeCoastChecks(Coarse, 0.0, 0.0), ReadFine), "Feines Gelände löst neuen Plan aus", 0.0);
		Check(!HasCoastChanged(TakeCoastChecks(Fine, 0.0, 0.0), ReadFine), "Gleiche Küste, kein neuer Plan", 0.0);
		Check(!HasCoastChanged(TakeCoastChecks(Fine, 0.0, 0.0), [](double, double, double&) { return false; }), "Ohne Gelände kein neuer Plan", 0.0);
	}

	// Kai kürzer als das Schiff, und daneben reicht flaches Ufer bis an den Rumpf: ein Stück weiter oder etwas weiter draußen ist Platz
	FTownPlan Short;
	Short.Names = { "SM_LW_Quay" };
	for (int Index = -4; Index <= 4; ++Index)
	{
		FPart Part;
		Part.Y = Index * 1200.0;
		Short.Parts.push_back(Part);
	}
	for (const bool bBoth : { false, true })
	{
		const auto Floats = [bBoth](double AtX, double AtY) { return AtX > 0.0 && (AtX > 900.0 || (AtY < 5600.0 && (!bBoth || AtY > -5600.0))); };
		double AtX = 0.0, AtY = 0.0, AtYaw = 0.0;
		Check(FindBerth(Short, 0.0, 0.0, 1.5, 7750.0, 920.0, Floats, AtX, AtY, AtYaw), "Liegeplatz an einem kurzen Kai", bBoth);
		Check(std::fabs(AtY) <= 2400.0 && AtX < 2300.0, "Das Schiff bleibt am kurzen Kai", AtX);
		Check(bBoth ? AtX > 1100.0 : std::fabs(AtX - 1070.0) < 1.0, "Weiter draußen nur, wenn es sonst nicht geht", AtX);
	}

	// Häfen sind tief: an offener Küste, in einem schmalen Meeresarm und in einer Bucht mit flacher Einfahrt
	for (const double Population : { 3000.0, 30000.0, 500000.0 })
	{
		CheckHarbour([](double X, double Y) { return SampleShore(X, Y); }, Population, "Offene Küste");
		CheckHarbour([](double X, double Y) { const double D = SampleShore(X, Y); return std::max(D, -24000.0 - D); }, Population, "Schmaler Meeresarm");
		CheckHarbour([](double X, double Y)
		{
			// Ein Riegel 200 m vor dem Ufer mit einer 140 m breiten Lücke
			const double Bar = 3000.0 - std::fabs(X + 23000.0), Gap = 7000.0 - std::fabs(Y - 15000.0);
			return std::max(X, std::min(Bar, -Gap));
		}, Population, "Bucht hinter einem Riegel");
	}

	// Der Kai ist gerade, das Ufer nicht: Er endet, wo es wegbiegt, und ragt nicht ins offene Wasser
	const std::vector<std::pair<const char*, std::function<double(double, double)>>> Bends = {
		{ "Kai am geraden Ufer", [](double X, double) { return -X; } },
		{ "Kai an einer Halbinsel", [](double X, double Y) { return 40000.0 - std::hypot(X + 40000.0, Y); } },
		{ "Kai in einer Bucht", [](double X, double Y) { return std::hypot(X - 20000.0, Y) - 20000.0; } },
		{ "Kai in einer weiten Bucht", [](double X, double Y) { return std::hypot(X - 60000.0, Y) - 60000.0; } },
		{ "Kai an welligem Ufer", [](double X, double Y) { return -(X - 3000.0 * std::sin(Y / 6000.0)) * 0.8; } },
		{ "Kai an langen Wellen", [](double X, double Y) { return -(X - 9000.0 * std::sin(Y / 15000.0)) * 0.75; } } };
	for (const auto& [Name, Shore] : Bends)
	{
		for (const double Population : { 20000.0, 200000.0, 1500000.0 })
		{
			FTownInput In;
			In.Population = Population;
			In.bPort = true;
			In.Seed = 4;
			FGroundGrid Ground;
			const double Radius = TownExtent(Population) * 1.05 + 24000.0;
			Ground.Reset(0.0, 0.0, Radius, Limit(Radius / 130.0, 1000.0, 1700.0));
			for (int Cell = 0; Cell < Ground.CountX * Ground.CountY; ++Cell)
			{
				const double D = Limit(Shore(Ground.MinX + Cell % Ground.CountX * Ground.Step, Ground.MinY + Cell / Ground.CountX * Ground.Step), -60000.0, 60000.0);
				Ground.Height[static_cast<size_t>(Cell)] = static_cast<float>(D < 0.0 ? D * 0.035 : std::fmin(260.0, D * 0.09));
				Ground.Shore[static_cast<size_t>(Cell)] = static_cast<float>(D);
			}
			const FTownPlan Plan = FTownPlanner(In, Ground).Build();
			int Quays = 0;
			double Farthest = 0.0;
			for (const FPart& Part : Plan.Parts)
			{
				if (Plan.Names[static_cast<size_t>(Part.Name)] == "SM_LW_Quay")
				{
					++Quays;
					Farthest = std::max(Farthest, -Shore(Part.X, Part.Y));
				}
			}
			Check(Quays >= 12, Name, Quays);
			Check(Farthest < 3700.0, Name, Farthest);
		}
	}

	// Liegt das nächste Ufer an einer schmalen Sandbank, zieht der Ort mit Hafen ans Festland (gesehen bei Cuxhaven)
	for (const auto& [HalfWidth, Population] : std::vector<std::pair<double, double>>{ { 2500.0, 20000.0 }, { 2500.0, 200000.0 }, { 4000.0, 20000.0 }, { 4000.0, 200000.0 } })
	{
		const double Half = HalfWidth;
		const auto Shore = [Half](double X, double Y) { return std::fmax(-X - 40000.0, std::fmin(Half - std::fabs(Y), -X)); };
		FTownInput In;
		In.Population = Population;
		In.bPort = true;
		In.Seed = 4;
		FGroundGrid Ground;
		const double Radius = TownExtent(In.Population) * 1.05 + 24000.0;
		Ground.Reset(0.0, 0.0, Radius, Limit(Radius / 130.0, 1000.0, 1700.0));
		for (int Cell = 0; Cell < Ground.CountX * Ground.CountY; ++Cell)
		{
			const double D = Limit(Shore(Ground.MinX + Cell % Ground.CountX * Ground.Step, Ground.MinY + Cell / Ground.CountX * Ground.Step), -60000.0, 60000.0);
			Ground.Height[static_cast<size_t>(Cell)] = static_cast<float>(D < 0.0 ? D * 0.035 : std::fmin(260.0, D * 0.09));
			Ground.Shore[static_cast<size_t>(Cell)] = static_cast<float>(D);
		}
		const FTownPlan Plan = FTownPlanner(In, Ground).Build();
		int Quays = 0, OnSpit = 0;
		for (const FPart& Part : Plan.Parts)
		{
			if (Plan.Names[static_cast<size_t>(Part.Name)] == "SM_LW_Quay")
			{
				++Quays;
				OnSpit += Part.X > -30000.0f ? 1 : 0;
			}
		}
		Check(Quays >= 40, "Kai am Festland statt auf der Sandbank", Quays);
		Check(OnSpit == 0, "Kein Kai auf der Sandbank", OnSpit);
	}

	// Freigehaltene Fläche, z. B. für eine Basis: Dort steht nichts, daneben schon noch
	FTownInput Kept;
	Kept.Population = 30000.0;
	Kept.bPort = true;
	Kept.Seed = 4;
	const FGroundGrid KeptGround = SampleGround(Kept);
	Kept.KeepFree.push_back({ 6000.0, 20000.0, 15000.0 });
	const FTownPlan Around = FTownPlanner(Kept, KeptGround).Build();
	Check(Around.Houses > 20, "Neben der freien Fläche stehen Häuser", Around.Houses);
	for (const FPart& Part : Around.Parts)
	{
		Check(std::hypot(Part.X - 6000.0, Part.Y - 20000.0) > 13500.0, "Freie Fläche bleibt frei", std::hypot(Part.X - 6000.0, Part.Y - 20000.0));
	}

	// Ein eigenes Modell statt eines Hauses: Nur dieses Haus geht weg, alle anderen bleiben Teil für Teil gleich
	Kept.KeepFree.clear();
	const FTownPlan Whole = FTownPlanner(Kept, KeptGround).Build();
	Check(static_cast<int>(Whole.Built.size()) >= Whole.Houses, "Jedes Haus eines Ortes ist zu finden", static_cast<double>(Whole.Built.size()));
	const auto PartsAt = [](const FTownPlan& Plan, const FTownHouse& House)
	{
		return std::count_if(Plan.Parts.begin(), Plan.Parts.end(), [&House](const FPart& Part) { return House.Contains(Part.X, Part.Y, 1.0); });
	};
	for (size_t Index = 0; Index < Whole.Built.size(); Index += 9)
	{
		const FTownHouse& Old = Whole.Built[Index];
		Check(Old.Last > Old.First && PartsAt(Whole, Old) > 0, "Haus hat Teile", static_cast<double>(Index));
		Kept.Gone = { { Old.X, Old.Y, 0.0, 0.0, 0.0, 0.0, 0.0 } };
		const FTownPlan Without = FTownPlanner(Kept, KeptGround).Build();
		Check(Whole.Parts.size() - Without.Parts.size() == Old.Last - Old.First, "Nur die Teile dieses Hauses gehen weg", static_cast<double>(Whole.Parts.size() - Without.Parts.size()));
		Check(Without.Built.size() == Whole.Built.size() && Without.Built[Index].bReplaced, "Ersetztes Haus bleibt zu finden", static_cast<double>(Index));
		const size_t Next = Old.First;
		Check(Next >= Without.Parts.size() || (Without.Parts[Next].X == Whole.Parts[Old.Last].X && Without.Parts[Next].Light == Whole.Parts[Old.Last].Light), "Die anderen Häuser bleiben gleich", static_cast<double>(Index));
	}
	Check(std::any_of(Whole.Built.begin(), Whole.Built.end(), [](const FTownHouse& House) { return std::string(House.Kind) == "Warehouse"; }), "Hallen am Hafen sind zu finden", 0.0);
	{
		// Ein großes Modell nimmt die Nachbarn in seinem Grundriss mit, und dort wächst nichts
		const FTownHouse& Old = Whole.Built[Whole.Built.size() / 2];
		Kept.Gone = { { Old.X, Old.Y, Old.X, Old.Y, Old.Yaw, 2500.0, 2500.0 } };
		const FTownPlan Big = FTownPlanner(Kept, KeptGround).Build();
		Check(Big.Built.size() < Whole.Built.size(), "Häuser unter dem Modell gehen weg", static_cast<double>(Big.Built.size()));
		Check(Big.Taken.count(FTownPlan::Cell(Old.X + 1500.0, Old.Y)) == 1, "Unter dem Modell wächst nichts", 0.0);
	}
	Kept.Gone.clear();

	// Wald: ohne Waldanteil kein Baum, mit mehr davon mehr, und die Größe ändert nur die Größe
	FScatterInput Woods;
	for (const double X : { 0.0, 60000.0 })
	{
		for (const double Y : { 0.0, 60000.0 })
		{
			FLandPoint Point;
			Point.X = static_cast<float>(X);
			Point.Y = static_cast<float>(Y);
			Point.Z = 2000.f;
			Point.NormalZ = 1.f;
			Point.Forest = 0.35f;
			Point.Shore = 400.f;
			Woods.Points.push_back(Point);
		}
	}
	Woods.Triangles = { 0, 1, 2, 1, 3, 2 };
	const auto Trees = [&Woods](double Forest, double Size, double Density)
	{
		Woods.Forest = Forest;
		Woods.Size = Size;
		Woods.Density = Density;
		Woods.Tier = EPlantTier::Middle;
		return ScatterPlants(Woods).Plants;
	};
	const size_t Usual = Trees(1.0, 1.0, 1.0).size();
	Check(Usual > 100, "Bäume im Wald", static_cast<double>(Usual));
	Check(Trees(0.0, 1.0, 1.0).empty(), "Kein Wald eingestellt", static_cast<double>(Trees(0.0, 1.0, 1.0).size()));
	Check(Trees(2.0, 1.0, 1.0).size() > Usual * 5 / 4, "Mehr Waldanteil, mehr Bäume", static_cast<double>(Trees(2.0, 1.0, 1.0).size()));
	Check(Trees(1.0, 1.0, 2.0).size() > Usual * 3 / 2, "Dichter Wald", static_cast<double>(Trees(1.0, 1.0, 2.0).size()));
	const std::vector<FPlant> Tall = Trees(1.0, 1.5, 1.0);
	Check(Tall.size() == Usual && std::fabs(Tall[0].Scale / Trees(1.0, 1.0, 1.0)[0].Scale - 1.5f) < 0.001f, "Größere Bäume, gleich viele", static_cast<double>(Tall.size()));

	// Rumpfform: gerades Heck, spitzer Bug, links und rechts gleich. Am Heck zählt der volle Abstand quer zum Schiff, sonst hinge dort ein Schaumstreifen
	constexpr int Columns = 128;
	constexpr int Rows = 16;
	std::vector<std::array<double, 2>> Widths;
	for (int Row = 0; Row < Rows; ++Row)
	{
		for (int Column = 0; Column < Columns; ++Column)
		{
			const double Bow = Limit((Column - 80) / 40.0);
			const double Half = Row >= 2 && Column >= 4 && Column <= 120 && (Column < 60 || Column > 62) ? 900.0 * std::sqrt(1.0 - 0.99 * Bow * Bow) : -1.0e9;
			Widths.push_back({ Half, Half });
		}
	}
	const std::vector<std::array<float, 4>> Hull = HullPixels(Widths, Columns, Rows, -6350.0, 100.0);
	Check(Hull.size() == static_cast<size_t>((Columns + 1) * Rows), "Ein Platz mehr je Höhe", static_cast<double>(Hull.size()));
	const auto At = [&Hull](int Column, int Row) { return Hull[static_cast<size_t>(Row * (Columns + 1) + Column)]; };
	for (int Column = 0; Column < Columns; ++Column)
	{
		Check(At(Column, 8)[0] == At(Column, 8)[1] && At(Column, 8)[2] == At(Column, 8)[3], "Rumpf links wie rechts", Column);
		Check(At(Column, 8)[0] > 0.f, "Kleine Lücke im Rumpf ist zu", Column);
	}
	Check(At(4, 8)[2] > 0.99f && At(0, 8)[2] > 0.99f, "Heck: voller Abstand quer zum Schiff", At(4, 8)[2]);
	Check(std::fabs(At(Columns, 8)[0] + 60.0f) < 0.01f && std::fabs(At(Columns, 8)[1] - 57.0f) < 0.01f, "Enden des Rumpfs", At(Columns, 8)[0]);
	Check(At(Columns, 0)[0] > At(Columns, 0)[1], "Kein Rumpf unter dem Kiel", At(Columns, 0)[0]);

	// Eingestelltes Wetter: Standard ändert nichts, ohne Wolken kein Regen, und nichts läuft über seine Grenze
	const FWeather Rainy = PresetWeather(EWeatherPreset::Rain, FWeather());
	const FWeather Same = ScaleWeather(Rainy, FWeatherScale());
	Check(Same.Rain == Rainy.Rain && Same.Clouds == Rainy.Clouds && Same.Wind == Rainy.Wind, "Standard ändert das Wetter nicht", Same.Rain);
	FWeatherScale Bare;
	Bare.Clouds = -1.0;
	Check(ScaleWeather(Rainy, Bare).Rain <= 0.0 && ScaleWeather(Rainy, Bare).Clouds <= 0.0, "Kein Regen aus blauem Himmel", ScaleWeather(Rainy, Bare).Rain);
	FWeatherScale Wild;
	Wild.Rain = 2.0;
	Wild.Wind = 2.0;
	Wild.Fog = 0.0;
	Check(ScaleWeather(Rainy, Wild).Rain <= 1.0 && std::fabs(ScaleWeather(Rainy, Wild).Wind - 22.0) < 0.01, "Mehr Regen und doppelter Wind", ScaleWeather(Rainy, Wild).Wind);
	Check(ScaleWeather(PresetWeather(EWeatherPreset::Fog, FWeather()), Wild).Fog <= 0.0, "Nebel abgeschaltet", 0.0);

	// Bugwelle: im Stand keine, mit Fahrt höher, bei schmalen Booten begrenzt, in der Kurve nicht höher als geradeaus
	Check(BowPush(0.0, 900.0, 4500.0, 0.0) <= 0.0, "Keine Bugwelle im Stand", BowPush(0.0, 900.0, 4500.0, 0.0));
	Check(std::fabs(BowPush(1543.0, 900.0, 4500.0, 0.0) - 170.0) < 1.0 && BowPush(770.0, 900.0, 4500.0, 0.0) < 80.0, "Bugwelle bei 30 und 15 Knoten", BowPush(1543.0, 900.0, 4500.0, 0.0));
	Check(BowPush(1543.0, 200.0, 1000.0, 0.0) <= 50.0, "Schmales Boot, kleine Bugwelle", BowPush(1543.0, 200.0, 1000.0, 0.0));
	Check(BowPush(1543.0, 900.0, 4500.0, 0.1) < 0.9 * BowPush(1543.0, 900.0, 4500.0, 0.0) && BowPush(1543.0, 900.0, 4500.0, 0.1) > 100.0, "In der Kurve drückt der Bug weniger hoch", BowPush(1543.0, 900.0, 4500.0, 0.1));
	const FBowBreak Ahead = BowBreak(1543.0, 900.0, 7100.0, 0.0);
	const FBowBreak Curve = BowBreak(1543.0, 900.0, 7100.0, 0.04);
	Check(Ahead.Rate <= 0.0, "Geradeaus bricht nichts, die Welle bleibt wie sie ist", Ahead.Rate);
	Check(Curve.Rate > 15.0 && Curve.Height <= BowPush(1543.0, 900.0, 7100.0, 0.0), "In der Kurve bricht, was höher steht als geradeaus", Curve.Rate);
	Check(std::fabs(BowBreak(1543.0, 900.0, 7100.0, -0.04).Rate - Curve.Rate) < 1.0e-9, "Links herum wie rechts herum", Curve.Rate);

	// Wasserband am Bug: 9,4 m Tiefgang und 10 Grad je Seite geben 1,3 m bei 15 und 3,7 m bei 30 Knoten. Nie höher, als das Tempo das Wasser trägt
	const double Sharp = 10.0 * Pi / 180.0;
	Check(BowWave(0.0, 940.0, Sharp).Height <= 0.0, "Kein Wasserband im Stand", BowWave(0.0, 940.0, Sharp).Height);
	Check(std::fabs(BowWave(772.0, 940.0, Sharp).Height - 130.0) < 20.0 && std::fabs(BowWave(1543.0, 940.0, Sharp).Height - 370.0) < 40.0, "Wasserband bei 15 und 30 Knoten", BowWave(1543.0, 940.0, Sharp).Height);
	const auto Drawn = [&](double Knots) { return BowWave(BowPace(Knots * 51.444), 940.0, Sharp).Height; };
	Check(std::fabs(Drawn(35.0) - BowWave(25.0 * 51.444, 940.0, Sharp).Height) < 0.1, "Bei 35 Knoten so hoch wie eine echte Bugwelle bei 25", Drawn(35.0));
	Check(Drawn(15.0) < Drawn(25.0) && Drawn(25.0) < Drawn(35.0) && std::fabs(Drawn(50.0) - Drawn(35.0)) < 0.1, "Wächst bis 35 Knoten, danach nicht mehr", Drawn(50.0));
	Check(BowWave(500.0, 200.0, 0.7).Height <= 500.0 * 500.0 / 1962.0 + 0.001, "Stumpfer Bug: Höhe begrenzt", BowWave(500.0, 200.0, 0.7).Height);
	Check(BowWave(1543.0, 940.0, 2.0 * Sharp).Height > BowWave(1543.0, 940.0, Sharp).Height, "Stumpferer Bug, höheres Band", BowWave(1543.0, 940.0, 2.0 * Sharp).Height);
	Check(std::fabs(BowDip(0.0, 400.0) - 1.0) < 0.001 && BowDip(-300.0, 400.0) > 1.3 && BowDip(400.0, 400.0) <= 0.0, "Eingetaucht höher, über dem Wasser weg", BowDip(-300.0, 400.0));

	// Einschlag: der Bug hebt und senkt sich in 6 s. Einmal je Welle, unter der Schwelle nie, in Fahrt stärker als im Stand
	const auto Pitch = [](double Height, double Speed, double Cooldown, double& OutStrongest)
	{
		FBowSide Side;
		int Hits = 0;
		OutStrongest = 0.0;
		for (double Time = 0.0; Time < 60.0; Time += 1.0 / 60.0)
		{
			const double Strength = Side.Step(Height * std::sin(TwoPi * Time / 6.0), Speed, 1.0 / 60.0, FBowLimits{ 120.0, Cooldown });
			Hits += Strength > 0.0 ? 1 : 0;
			OutStrongest = std::max(OutStrongest, Strength);
		}
		return Hits;
	};
	double Strongest = 0.0;
	double Still = 0.0;
	Check(Pitch(100.0, 1000.0, 1.5, Strongest) == 0, "Kleine Wellen: kein Einschlag", Strongest);
	const int Often = Pitch(300.0, 1000.0, 1.5, Strongest);
	Check(Often >= 9 && Often <= 10, "Ein Einschlag je Welle", Often);
	Check(Pitch(300.0, 1000.0, 7.0, Strongest) <= 5, "Pause nach einem Einschlag", Strongest);
	Pitch(300.0, 0.0, 1.5, Still);
	Check(Still > 0.0 && Still < Strongest, "In Fahrt stärker als im Stand", Still);
	FBowSide Kicked;
	Kicked.Step(0.0, 0.0, 0.1, FBowLimits());
	Kicked.Hit(1.0);
	double Top = 0.0;
	double TopAt = 0.0;
	double Jump = 0.0;
	for (int Frame = 1; Frame <= 240; ++Frame)
	{
		const double Before = Kicked.Kick;
		Kicked.Step(0.0, 0.0, 1.0 / 60.0, FBowLimits());
		Jump = std::max(Jump, std::fabs(Kicked.Kick - Before));
		TopAt = Kicked.Kick > Top ? Frame / 60.0 : TopAt;
		Top = std::max(Top, Kicked.Kick);
	}
	Check(std::fabs(Top - 1.0) < 0.06 && TopAt > 0.35 && TopAt < 0.65, "Einschlag schwillt in etwa einer halben Sekunde an", TopAt);
	Check(Jump < 0.07, "Kein Sprung von Bild zu Bild", Jump);
	Check(std::fabs(BowLimit(100.0, 500.0) - 100.0) < 0.001 && BowLimit(5000.0, 500.0) <= 500.0 && BowLimit(400.0, 500.0) > BowLimit(360.0, 500.0), "Wasser bleibt unter dem Deck", BowLimit(5000.0, 500.0));
	Check(Kicked.Kick < 0.02, "Nach vier Sekunden ist er vorbei", Kicked.Kick);
	Check(SprayFlight(1.0) >= 0.5 && SprayFlight(100000.0) <= 3.5, "Tropfen fliegen nicht ewig", SprayFlight(100000.0));

	// Schaum: im Stand keiner, bei mehr Fahrt breiter. Die Spur hält so lange wie eingestellt und viel länger als der Schaum am Rumpf
	Check(HullFoam(0.0, 900.0, 0.0).Strength <= 0.0 && TrailFoam(0.0, 900.0, 80.0, 0.0).Strength <= 0.0, "Kein Schaum im Stand", HullFoam(0.0, 900.0, 0.0).Strength);
	Check(HullFoam(1500.0, 900.0, 0.0).WideStern > HullFoam(700.0, 900.0, 0.0).WideStern, "Mehr Fahrt, breiterer Schaum", HullFoam(1500.0, 900.0, 0.0).WideStern);
	const auto Lasts = [](const FFoamMaker& Foam)
	{
		double Left = 1.0;
		double Time = 0.0;
		for (; Left > 0.25 && Time < 1000.0; Time += 0.1)
		{
			Left = std::min(Left, Mix(0.55, Left, std::exp(-Foam.Share * 0.1))) - Foam.Loss * 0.1;
		}
		return Time;
	};
	const double Trail = Lasts(TrailFoam(770.0, 900.0, 80.0, 0.0));
	Check(Trail > 60.0 && Trail < 100.0, "Die Spur hält etwa so lange wie eingestellt", Trail);
	Check(Lasts(HullFoam(770.0, 900.0, 0.0)) < Trail * 0.2, "Schaum am Rumpf vergeht schnell", Lasts(HullFoam(770.0, 900.0, 0.0)));
	// Wellen, Wind und Regen zerreißen ihn, im Sturm deutlich mehr und schneller, aber nicht sofort
	Check(Tearing(0.3, 4.0, 0.0) < 0.05 && Tearing(5.0, 21.0, 0.8) > 0.95, "Ruhige See lässt Schaum ganz, Sturm zerreißt ihn", Tearing(0.3, 4.0, 0.0));
	Check(Tearing(1.5, 10.0, 0.0) > 0.15 && Tearing(1.5, 10.0, 0.0) < 0.6, "Dazwischen geht es allmählich", Tearing(1.5, 10.0, 0.0));
	const double Rough = Lasts(TrailFoam(770.0, 900.0, 80.0, 1.0));
	Check(Rough > Trail * 0.5 && Rough < Trail * 0.8, "Im Sturm hält die Spur kürzer, aber nicht nur einen Augenblick", Rough);
	Check(TrailFoam(770.0, 900.0, 80.0, 1.0).Tear > TrailFoam(770.0, 900.0, 80.0, 0.0).Tear, "Im Sturm mehr Löcher", TrailFoam(770.0, 900.0, 80.0, 1.0).Tear);

	if (Failed == 0)
	{
		std::printf("Alles richtig\n");
	}
	return Failed == 0 ? 0 : 1;
}
