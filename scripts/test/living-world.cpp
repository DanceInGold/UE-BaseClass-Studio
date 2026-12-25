// Prüft den reinen Rechenkern der lebendigen Welt ohne Unreal. Aufruf durch living-world.test.mjs.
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

int main()
{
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
		for (const FPart& Part : Plan.Parts)
		{
			Check(std::isfinite(Part.X + Part.Y + Part.Z + Part.Yaw), "Teil hat einen Platz", Part.X);
		}
	}
	if (Failed == 0)
	{
		std::printf("Alles richtig\n");
	}
	return Failed == 0 ? 0 : 1;
}
