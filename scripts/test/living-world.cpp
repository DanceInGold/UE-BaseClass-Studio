// Prüft den reinen Rechenkern der lebendigen Welt ohne Unreal. Aufruf durch living-world.test.mjs.
#include "LivingBow.h"
#include "TownPlanner.h"
#include <cstdio>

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

int main(int ArgumentCount, char** Arguments)
{
	if (ArgumentCount > 1)
	{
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
		FGroundGrid Ground;
		Ground.Reset(0.0, 0.0, TownExtent(In.Population) * 1.3 + 20000.0, 1200.0);
		const auto Shore = [](double X, double Y) { return X - 9000.0 * std::sin(Y / 60000.0); };
		for (int J = 0; J < Ground.CountY; ++J)
		{
			for (int I = 0; I < Ground.CountX; ++I)
			{
				const double D = Shore(Ground.MinX + I * Ground.Step, Ground.MinY + J * Ground.Step);
				Ground.Height[static_cast<size_t>(J * Ground.CountX + I)] = static_cast<float>(D < 0.0 ? std::fmax(-3000.0, D * 0.08) : std::fmin(260.0, D * 0.09) + Smooth(6000.0, 90000.0, D) * 3000.0);
				Ground.Shore[static_cast<size_t>(J * Ground.CountX + I)] = static_cast<float>(Limit(D, -60000.0, 60000.0));
			}
		}
		const FTownPlan Plan = FTownPlanner(In, Ground).Build();
		const FTownPlan Again = FTownPlanner(In, Ground).Build();
		Check(Plan.Houses > 40, "Häuser in der Stadt", Plan.Houses);
		Check(Plan.Parts.size() == Again.Parts.size() && Plan.Boats.size() == Again.Boats.size(), "Zweimal dieselbe Stadt", static_cast<double>(Plan.Parts.size()));
		Check(!Plan.Boats.empty(), "Boote im Hafen", 0.0);
		for (const FBoatPlace& Boat : Plan.Boats)
		{
			Check(Shore(Boat.X, Boat.Y) < 200.0, "Boot im Wasser", Shore(Boat.X, Boat.Y));
		}
		// Liegeplatz am Kai: der Rumpf schwimmt ganz, liegt dicht am Kai und zeigt mit dem Bug dorthin, wohin er schon zeigte
		const auto IsWater = [&Shore](double X, double Y) { return Shore(X, Y) < 0.0; };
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
				Check(Shore(BerthX + std::cos(BerthYaw) * Length, BerthY + std::sin(BerthYaw) * Length) < 0.0, "Bug im Wasser", BerthX);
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
	const double Right = BowTurn(1286.0, 0.045);
	const FBowCurve Outside = BowCurve(Right, false);
	const FBowCurve Inside = BowCurve(Right, true);
	Check(Right > 0.8 && std::fabs(BowTurn(1286.0, 0.0)) < 0.001, "Kurve nach rechts", Right);
	Check(Outside.Spread > 2.0 && Outside.Height < 1.0 && Inside.Spread < 1.0 && Inside.Height < Outside.Height, "Kurve: außen flacher und weit, innen klein", Outside.Spread);
	Check(std::fabs(BowCurve(-Right, true).Spread - Outside.Spread) < 1.0e-9, "Bugwelle links herum wie rechts herum", Outside.Spread);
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
