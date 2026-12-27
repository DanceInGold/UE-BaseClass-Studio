// Sun, moon, climate, weather and sea of the living world. Plain math without engine types, so the same code is tested without
// Unreal: scripts/test/living-world.test.mjs compiles it natively.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace BcsLiving
{
constexpr double Pi = 3.14159265358979323846;
constexpr double TwoPi = Pi * 2.0;
constexpr double DegToRad = Pi / 180.0;
constexpr double RadToDeg = 180.0 / Pi;
constexpr double EarthRadiusKm = 6371.0;

struct FVec3
{
	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
};

inline double Limit(double Value, double Low = 0.0, double High = 1.0) { return Value < Low ? Low : (Value > High ? High : Value); }
inline double Mix(double A, double B, double T) { return A + (B - A) * T; }
inline double Smooth(double From, double To, double Value)
{
	const double T = Limit((Value - From) / (To - From));
	return T * T * (3.0 - 2.0 * T);
}
/** Remainder that is never negative. */
inline double Wrap(double Value, double Size)
{
	const double R = std::fmod(Value, Size);
	return R < 0.0 ? R + Size : R;
}

inline uint64_t HashBits(uint64_t V)
{
	V ^= V >> 30;
	V *= 0xbf58476d1ce4e5b9ULL;
	V ^= V >> 27;
	V *= 0x94d049bb133111ebULL;
	V ^= V >> 31;
	return V;
}
/** Random number from 0 to 1 that belongs to a cell. Same cell, same number, on every machine. */
inline double Hash01(int64_t X, int64_t Y, uint32_t Seed)
{
	const uint64_t Bits = HashBits(static_cast<uint64_t>(X) * 0x9e3779b97f4a7c15ULL + HashBits(static_cast<uint64_t>(Y) + Seed * 0x632be59bd9b4e019ULL));
	return static_cast<double>(Bits >> 11) * (1.0 / 9007199254740992.0);
}

/** Smooth noise from -1 to 1. */
inline double Noise(double X, double Y, double Z, uint32_t Seed)
{
	const double FX = std::floor(X), FY = std::floor(Y), FZ = std::floor(Z);
	const auto Fade = [](double T) { return T * T * T * (T * (T * 6.0 - 15.0) + 10.0); };
	const double TX = Fade(X - FX), TY = Fade(Y - FY), TZ = Fade(Z - FZ);
	const int64_t IX = static_cast<int64_t>(FX), IY = static_cast<int64_t>(FY), IZ = static_cast<int64_t>(FZ);
	const auto At = [&](int64_t A, int64_t B, int64_t C) { return Hash01(IX + A, IY + B, Seed + static_cast<uint32_t>((IZ + C) * 7919)) * 2.0 - 1.0; };
	const double Low = Mix(Mix(At(0, 0, 0), At(1, 0, 0), TX), Mix(At(0, 1, 0), At(1, 1, 0), TX), TY);
	const double High = Mix(Mix(At(0, 0, 1), At(1, 0, 1), TX), Mix(At(0, 1, 1), At(1, 1, 1), TX), TY);
	return Mix(Low, High, TZ);
}
inline double Fbm(double X, double Y, double Z, uint32_t Seed, int Octaves = 4)
{
	double Sum = 0.0, Weight = 1.0, Total = 0.0;
	for (int Index = 0; Index < Octaves; ++Index)
	{
		Sum += Noise(X, Y, Z, Seed + static_cast<uint32_t>(Index) * 101u) * Weight;
		Total += Weight;
		Weight *= 0.5;
		X *= 2.03;
		Y *= 2.03;
		Z *= 1.7;
	}
	return Sum / Total * 1.6;
}

// Sky. All directions point to the body: X north, Y east, Z up.

struct FSky
{
	FVec3 Sun;
	FVec3 Moon;
	/** Height above the horizon in degrees. */
	double SunHeight = 0.0;
	double MoonHeight = 0.0;
	/** 0 new moon, 1 full moon. */
	double MoonLight = 0.0;
	/** Turns a direction of the world into one of the star map: north, east and up as seen from the stars. */
	FVec3 StarNorth;
	FVec3 StarEast;
	FVec3 StarUp;
	/** Hours by the sun, 12 is noon. */
	double SolarHour = 0.0;
};

inline FVec3 LocalDirection(double RightAscension, double Declination, double Sidereal, double Latitude)
{
	const double H = Sidereal - RightAscension;
	const double SinD = std::sin(Declination), CosD = std::cos(Declination), SinL = std::sin(Latitude), CosL = std::cos(Latitude);
	return { SinD * CosL - CosD * std::cos(H) * SinL, -CosD * std::sin(H), SinD * SinL + CosD * std::cos(H) * CosL };
}

/** Sun, moon and stars for a time (seconds since 1970, UTC) and place. Accurate to about 0.02 degrees (sun) and 0.3 degrees (moon). */
inline FSky ComputeSky(double UnixSeconds, double LatitudeDeg, double LongitudeDeg)
{
	const double Days = UnixSeconds / 86400.0 + 2440587.5 - 2451545.0;
	const double T = Days / 36525.0;
	const auto S = [](double Degrees) { return std::sin(Wrap(Degrees, 360.0) * DegToRad); };
	const double Tilt = (23.439 - 0.0000004 * Days) * DegToRad;
	const double Sidereal = Wrap(280.46061837 + 360.98564736629 * Days + LongitudeDeg, 360.0) * DegToRad;
	const double Latitude = LatitudeDeg * DegToRad;

	const double Anomaly = 357.528 + 0.9856003 * Days;
	const double SunLongitude = Wrap(280.460 + 0.9856474 * Days + 1.915 * S(Anomaly) + 0.020 * S(2.0 * Anomaly), 360.0) * DegToRad;
	const double SunRight = std::atan2(std::cos(Tilt) * std::sin(SunLongitude), std::cos(SunLongitude));
	const double SunDeclination = std::asin(std::sin(Tilt) * std::sin(SunLongitude));

	const double MoonLongitude = Wrap(218.32 + 481267.881 * T + 6.29 * S(135.0 + 477198.87 * T) - 1.27 * S(259.3 - 413335.36 * T)
		+ 0.66 * S(235.7 + 890534.22 * T) + 0.21 * S(269.9 + 954397.74 * T) - 0.19 * S(357.5 + 35999.05 * T) - 0.11 * S(186.5 + 966404.03 * T), 360.0) * DegToRad;
	const double MoonLatitude = (5.13 * S(93.3 + 483202.02 * T) + 0.28 * S(228.2 + 960400.89 * T) - 0.28 * S(318.3 + 6003.15 * T) - 0.17 * S(217.6 - 407332.21 * T)) * DegToRad;
	const FVec3 M = { std::cos(MoonLatitude) * std::cos(MoonLongitude), std::cos(MoonLatitude) * std::sin(MoonLongitude), std::sin(MoonLatitude) };
	const double MoonY = std::cos(Tilt) * M.Y - std::sin(Tilt) * M.Z;
	const double MoonZ = std::sin(Tilt) * M.Y + std::cos(Tilt) * M.Z;

	FSky Sky;
	Sky.Sun = LocalDirection(SunRight, SunDeclination, Sidereal, Latitude);
	Sky.Moon = LocalDirection(std::atan2(MoonY, M.X), std::asin(MoonZ), Sidereal, Latitude);
	Sky.SunHeight = std::asin(Limit(Sky.Sun.Z, -1.0, 1.0)) * RadToDeg;
	Sky.MoonHeight = std::asin(Limit(Sky.Moon.Z, -1.0, 1.0)) * RadToDeg;
	Sky.MoonLight = (1.0 - (Sky.Sun.X * Sky.Moon.X + Sky.Sun.Y * Sky.Moon.Y + Sky.Sun.Z * Sky.Moon.Z)) * 0.5;
	const double SinS = std::sin(Sidereal), CosS = std::cos(Sidereal), SinL = std::sin(Latitude), CosL = std::cos(Latitude);
	Sky.StarNorth = { -SinL * CosS, -SinL * SinS, CosL };
	Sky.StarEast = { -SinS, CosS, 0.0 };
	Sky.StarUp = { CosL * CosS, CosL * SinS, SinL };
	Sky.SolarHour = Wrap((Sidereal - SunRight) * 12.0 / Pi + 12.0, 24.0);
	return Sky;
}

// Regions

enum class EBiome : int
{
	Polar,
	Tundra,
	Boreal,
	Atlantic,
	Temperate,
	Mediterranean,
	Desert,
	Savanna,
	Rainforest,
	Atoll,
	EastAsia,
	Steppe,
	Count
};

inline const char* BiomeName(EBiome Biome)
{
	static const char* const Names[] = { "Polar", "Tundra", "Boreal", "Atlantic", "Temperate", "Mediterranean", "Desert", "Savanna", "Rainforest", "Atoll", "EastAsia", "Steppe" };
	const int Index = static_cast<int>(Biome);
	return Index >= 0 && Index < static_cast<int>(EBiome::Count) ? Names[Index] : "Unknown";
}

/** The landscape at a place, from coarse boxes. Good enough for what is seen from the sea. */
inline EBiome BiomeAt(double Lat, double Lon)
{
	struct FBox { double South, North, West, East; EBiome Biome; };
	static const FBox Boxes[] = {
		// The first hit counts, so small regions stand first
		{ 59.0, 84.0, -75.0, -10.0, EBiome::Polar },
		{ 76.0, 90.0, -180.0, 180.0, EBiome::Polar },
		{ -90.0, -60.0, -180.0, 180.0, EBiome::Polar },
		{ 63.0, 67.5, -25.0, -13.0, EBiome::Tundra },
		{ 49.8, 61.0, -11.0, 1.9, EBiome::Atlantic },
		{ 46.5, 49.8, -6.0, 0.5, EBiome::Atlantic },
		{ 42.0, 46.5, -10.0, -1.0, EBiome::Atlantic },
		{ 58.0, 71.5, 4.0, 42.0, EBiome::Boreal },
		{ 30.5, 45.6, -10.0, 36.5, EBiome::Mediterranean },
		{ 43.5, 58.0, -11.0, 42.0, EBiome::Temperate },
		{ 27.0, 29.6, -18.5, -13.0, EBiome::Mediterranean },
		{ 36.0, 47.5, 36.5, 55.0, EBiome::Steppe },
		{ 12.0, 31.0, -18.0, 60.0, EBiome::Desert },
		{ 22.0, 31.0, 60.0, 71.0, EBiome::Desert },
		{ -5.0, 12.0, 41.0, 52.0, EBiome::Desert },
		{ 5.0, 23.0, 68.0, 93.0, EBiome::Rainforest },
		{ -8.0, 12.0, 71.0, 75.0, EBiome::Atoll },
		{ -30.0, -5.0, 8.0, 17.0, EBiome::Desert },
		{ -27.0, -5.0, 30.0, 41.0, EBiome::Savanna },
		{ -26.0, -11.0, 43.0, 58.0, EBiome::Rainforest },
		{ -10.0, 12.0, -18.0, 41.0, EBiome::Rainforest },
		{ -35.5, -27.0, 14.0, 33.5, EBiome::Mediterranean },
		{ 20.0, 46.0, 108.0, 146.0, EBiome::EastAsia },
		{ -11.0, 28.0, 92.0, 142.0, EBiome::Rainforest },
		{ -20.0, -10.0, 121.0, 146.0, EBiome::Savanna },
		{ -30.0, -18.0, 112.0, 118.0, EBiome::Desert },
		{ -39.5, -28.0, 114.0, 142.0, EBiome::Mediterranean },
		{ -44.0, -20.0, 142.0, 154.5, EBiome::Savanna },
		{ -48.0, -34.0, 165.0, 179.5, EBiome::Atlantic },
		{ -28.0, 15.0, 142.0, 180.0, EBiome::Atoll },
		{ -28.0, 23.0, -180.0, -110.0, EBiome::Atoll },
		{ 46.0, 61.0, -170.0, -121.0, EBiome::Boreal },
		{ 42.0, 49.0, -128.0, -121.0, EBiome::Boreal },
		{ 32.0, 42.0, -126.0, -114.0, EBiome::Mediterranean },
		{ 18.0, 32.0, -118.0, -106.0, EBiome::Desert },
		{ 20.0, 28.0, -83.0, -72.0, EBiome::Atoll },
		{ 9.0, 23.0, -73.0, -58.0, EBiome::Atoll },
		{ 7.0, 31.0, -106.0, -73.0, EBiome::Rainforest },
		{ 30.0, 44.5, -100.0, -60.0, EBiome::Temperate },
		{ 44.5, 59.0, -98.0, -50.0, EBiome::Boreal },
		{ -30.0, -4.0, -82.0, -69.0, EBiome::Desert },
		{ -28.0, 12.0, -82.0, -34.0, EBiome::Rainforest },
		{ -39.0, -28.0, -76.0, -47.0, EBiome::Mediterranean },
		{ -57.0, -39.0, -77.0, -71.0, EBiome::Boreal },
		{ -57.0, -39.0, -71.0, -55.0, EBiome::Steppe },
	};
	for (const FBox& Box : Boxes)
	{
		if (Lat >= Box.South && Lat < Box.North && Lon >= Box.West && Lon < Box.East)
		{
			return Box.Biome;
		}
	}
	const double A = std::fabs(Lat);
	return A > 66.0 ? EBiome::Tundra : A > 55.0 ? EBiome::Boreal : A > 40.0 ? EBiome::Temperate : A > 24.0 ? EBiome::Mediterranean : EBiome::Atoll;
}

// Weather

struct FWeather
{
	/** 0 blue sky, 1 closed. */
	double Clouds = 0.3;
	/** 0 flat layers, 0.5 heaps, 1 thunder towers. */
	double Kind = 0.5;
	double Rain = 0.0;
	double Snow = 0.0;
	double Fog = 0.0;
	/** Dust and haze, 0 crystal clear. */
	double Haze = 0.15;
	double Thunder = 0.0;
	/** m/s at 10 m height. */
	double Wind = 6.0;
	/** Where the wind blows to, radians from north to east. */
	double WindDirection = 0.0;
	/** Degrees Celsius. */
	double Temperature = 15.0;
};

inline FWeather MixWeather(const FWeather& A, const FWeather& B, double T)
{
	FWeather R;
	R.Clouds = Mix(A.Clouds, B.Clouds, T);
	R.Kind = Mix(A.Kind, B.Kind, T);
	R.Rain = Mix(A.Rain, B.Rain, T);
	R.Snow = Mix(A.Snow, B.Snow, T);
	R.Fog = Mix(A.Fog, B.Fog, T);
	R.Haze = Mix(A.Haze, B.Haze, T);
	R.Thunder = Mix(A.Thunder, B.Thunder, T);
	R.Wind = Mix(A.Wind, B.Wind, T);
	// The short way around
	const double Turn = std::remainder(B.WindDirection - A.WindDirection, TwoPi);
	R.WindDirection = Wrap(A.WindDirection + Turn * T, TwoPi);
	R.Temperature = Mix(A.Temperature, B.Temperature, T);
	return R;
}

/** What somebody has set for the weather: clouds more or fewer, everything else times a factor. */
struct FWeatherScale
{
	double Clouds = 0.0;
	double Rain = 1.0;
	double Wind = 1.0;
	double Fog = 1.0;
	double Thunder = 1.0;
};

inline FWeather ScaleWeather(const FWeather& Now, const FWeatherScale& Scale)
{
	FWeather R = Now;
	R.Clouds = Limit(Now.Clouds + Scale.Clouds);
	// No rain out of a blue sky, whoever takes the clouds away
	const double Cover = Scale.Clouds < 0.0 ? Smooth(0.25, 0.6, R.Clouds) : 1.0;
	R.Rain = Limit(Now.Rain * Scale.Rain * Cover);
	R.Snow = Limit(Now.Snow * Scale.Rain * Cover);
	R.Thunder = Limit(Now.Thunder * Scale.Thunder * Cover);
	R.Fog = Limit(Now.Fog * Scale.Fog);
	R.Wind = std::min(Now.Wind * Scale.Wind, 45.0);
	return R;
}

struct FClimate
{
	double Clouds, Rain, Fog, Haze, Wind, Thunder;
};

inline FClimate ClimateOf(EBiome Biome)
{
	switch (Biome)
	{
	case EBiome::Polar: return { 0.05, 0.4, 0.5, 0.0, 1.0, 0.0 };
	case EBiome::Tundra: return { 0.12, 0.6, 0.5, 0.02, 1.15, 0.05 };
	case EBiome::Boreal: return { 0.08, 0.7, 0.55, 0.03, 0.95, 0.25 };
	case EBiome::Atlantic: return { 0.14, 0.95, 0.6, 0.08, 1.2, 0.25 };
	case EBiome::Temperate: return { 0.05, 0.75, 0.55, 0.12, 0.95, 0.5 };
	case EBiome::Mediterranean: return { -0.18, 0.4, 0.2, 0.18, 0.8, 0.45 };
	case EBiome::Desert: return { -0.36, 0.08, 0.25, 0.6, 0.85, 0.1 };
	case EBiome::Savanna: return { -0.1, 0.55, 0.15, 0.35, 0.75, 0.8 };
	case EBiome::Rainforest: return { 0.1, 1.0, 0.3, 0.3, 0.65, 1.0 };
	case EBiome::Atoll: return { -0.08, 0.7, 0.05, 0.1, 0.9, 0.7 };
	case EBiome::EastAsia: return { 0.02, 0.8, 0.45, 0.35, 0.9, 0.6 };
	default: return { -0.12, 0.35, 0.3, 0.2, 1.05, 0.4 };
	}
}

/** Weather of a place and time. Highs and lows as large as real ones move over the earth from west to east, in the tropics from east to west. */
inline FWeather ComputeWeather(double UnixSeconds, double Lat, double Lon, double SolarHour, uint32_t Seed = 1)
{
	const EBiome Biome = BiomeAt(Lat, Lon);
	const FClimate Climate = ClimateOf(Biome);
	const double Hours = UnixSeconds / 3600.0;
	const double CosLat = std::max(0.12, std::cos(Lat * DegToRad));
	const double Km = 111.2;
	const bool bTropics = std::fabs(Lat) < 25.0;
	// Wide systems, 35 km/h
	const double Drift = (bTropics ? 22.0 : -35.0) * Hours;
	const double X = Lon * Km * CosLat + Drift;
	const double Y = Lat * Km;
	const double Low = Fbm(X / 1500.0, Y / 1100.0, Hours / 70.0, Seed, 3);
	const double Band = Fbm(X / 320.0, Y / 260.0, Hours / 14.0, Seed + 40, 3);
	const double Local = Fbm(X / 60.0, Y / 60.0, Hours / 3.5, Seed + 80, 2);

	FWeather R;
	const double Season = std::cos((UnixSeconds / 86400.0 / 365.2425 - 0.55) * TwoPi) * (Lat >= 0.0 ? 1.0 : -1.0);
	const double A = std::fabs(Lat);
	const double Warm = 27.5 - 0.0062 * A * A + Season * Mix(1.0, 9.0, Smooth(10.0, 55.0, A));
	const double Day = std::cos((SolarHour - 14.5) / 24.0 * TwoPi);
	R.Temperature = Warm + Day * (Biome == EBiome::Desert ? 7.0 : 2.8) - 3.0 * std::max(0.0, Low);

	const double Wet = Smooth(-0.25, 0.75, Low + 0.35 * Band);
	R.Clouds = Limit(0.5 + Climate.Clouds + 0.72 * (Wet - 0.35) + 0.34 * Band + 0.12 * Local, 0.02, 1.0);
	const double Heat = Climate.Thunder * Smooth(14.0, 27.0, R.Temperature) * (0.55 + 0.45 * Day);
	R.Kind = Limit(0.5 + 0.55 * Heat * Smooth(0.0, 0.6, Band) - 0.45 * Smooth(0.55, 0.95, R.Clouds) * (1.0 - Heat), 0.0, 1.0);
	const double Falling = Smooth(0.74, 1.12, R.Clouds + 0.2 * Local) * Climate.Rain;
	const double Shower = Heat * Smooth(0.25, 0.7, Band + 0.35 * Local);
	const double Water = Limit(std::max(Falling * (0.35 + 0.65 * Smooth(-0.2, 0.6, Band)), Shower));
	const double Cold = 1.0 - Smooth(-0.5, 2.5, R.Temperature);
	R.Rain = Water * (1.0 - Cold);
	R.Snow = Water * Cold;
	R.Thunder = Limit(Shower * 1.3 - 0.35);

	// Trade winds and the roaring forties blow steadily, the horse latitudes hardly at all
	const double Belt = 0.65 + 0.35 * std::exp(-std::pow((A - 14.0) / 9.0, 2.0)) + 0.75 * std::exp(-std::pow((A - 52.0) / 13.0, 2.0)) + (Lat < -38.0 && Lat > -62.0 ? 0.5 : 0.0);
	R.Wind = Climate.Wind * Belt * (4.6 + 11.0 * Smooth(-0.2, 0.8, Low) + 3.0 * std::max(0.0, Band)) + 9.0 * R.Thunder;
	R.Wind = Limit(R.Wind, 0.6, 30.0);
	const double Main = bTropics ? (Lat >= 0.0 ? 225.0 : 315.0) : 75.0;
	R.WindDirection = Wrap(Main * DegToRad + 1.3 * Fbm(X / 1900.0, Y / 1500.0, Hours / 90.0, Seed + 120, 2) + 0.35 * Local, TwoPi);

	const double Calm = 1.0 - Smooth(3.0, 9.0, R.Wind);
	const double Morning = 0.35 + 0.65 * std::exp(-std::pow((Wrap(SolarHour + 12.0, 24.0) - 18.0) / 3.2, 2.0));
	R.Fog = Limit(Climate.Fog * Calm * Morning * Smooth(0.05, 0.6, Fbm(X / 140.0, Y / 140.0, Hours / 9.0, Seed + 160, 2)) * 1.6);
	R.Haze = Limit(Climate.Haze + 0.12 * Smooth(0.2, 0.9, -Low) + 0.35 * R.Rain + 0.3 * R.Snow);
	return R;
}

enum class EWeatherPreset : int
{
	Auto,
	Clear,
	Fair,
	Cloudy,
	Overcast,
	Drizzle,
	Rain,
	Thunder,
	Storm,
	Fog,
	Snow,
	Dust,
	Count
};

inline const char* PresetName(EWeatherPreset Preset)
{
	static const char* const Names[] = { "Auto", "Clear", "Fair", "Cloudy", "Overcast", "Drizzle", "Rain", "Thunder", "Storm", "Fog", "Snow", "Dust" };
	const int Index = static_cast<int>(Preset);
	return Index >= 0 && Index < static_cast<int>(EWeatherPreset::Count) ? Names[Index] : "Auto";
}

/** Fixed weather for a test. Wind direction and temperature stay as they are. */
inline FWeather PresetWeather(EWeatherPreset Preset, const FWeather& Now)
{
	FWeather R = Now;
	R.Rain = R.Snow = R.Fog = R.Thunder = 0.0;
	const auto Set = [&R](double Clouds, double Kind, double Haze, double Wind) { R.Clouds = Clouds; R.Kind = Kind; R.Haze = Haze; R.Wind = Wind; };
	switch (Preset)
	{
	case EWeatherPreset::Clear: Set(0.04, 0.5, 0.05, 3.5); break;
	case EWeatherPreset::Fair: Set(0.34, 0.55, 0.1, 6.5); break;
	case EWeatherPreset::Cloudy: Set(0.62, 0.5, 0.15, 9.0); break;
	case EWeatherPreset::Overcast: Set(0.96, 0.08, 0.25, 8.0); break;
	case EWeatherPreset::Drizzle: Set(0.95, 0.12, 0.4, 7.0); R.Rain = 0.22; R.Fog = 0.12; break;
	case EWeatherPreset::Rain: Set(0.98, 0.25, 0.4, 11.0); R.Rain = 0.7; break;
	case EWeatherPreset::Thunder: Set(0.86, 1.0, 0.3, 14.0); R.Rain = 0.9; R.Thunder = 1.0; break;
	case EWeatherPreset::Storm: Set(1.0, 0.7, 0.35, 25.0); R.Rain = 1.0; R.Thunder = 0.35; break;
	case EWeatherPreset::Fog: Set(0.5, 0.1, 0.4, 1.8); R.Fog = 1.0; break;
	case EWeatherPreset::Snow: Set(0.97, 0.15, 0.35, 6.0); R.Snow = 0.8; R.Temperature = std::min(R.Temperature, -3.0); break;
	case EWeatherPreset::Dust: Set(0.15, 0.3, 1.0, 13.0); break;
	default: break;
	}
	return R;
}

// Sea

struct FWave
{
	/** Direction the wave runs to, X north, Y east. */
	double DirectionX = 1.0;
	double DirectionY = 0.0;
	/** cm */
	double Length = 1000.0;
	double Amplitude = 0.0;
};

constexpr double GravityCm = 980.0;
constexpr int WaveCandidates = 90;
constexpr int WaveSlots = 32;

/** Height of the sea in m: mean of the highest third. Fetch is the open water upwind in km. */
inline double SignificantHeight(double Wind, double FetchKm)
{
	const double G = 9.81;
	const double U = std::max(Wind, 0.1);
	const double Grown = 0.21 * U * U / G;
	const double Young = 0.0016 * std::sqrt(G * FetchKm * 1000.0 / (U * U)) * U * U / G;
	return std::min(Grown, Young);
}

inline double PeakFrequency(double Wind, double FetchKm)
{
	const double G = 9.81;
	const double U = std::max(Wind, 0.5);
	return std::max(0.877 * G / U, 22.0 * std::pow(G * G / (U * std::max(FetchKm, 0.05) * 1000.0), 1.0 / 3.0));
}

/** Energy between two frequencies (rad/s) for a sea with this peak, 0 to 1. */
inline double EnergyShare(double Peak, double From, double To)
{
	const auto Below = [Peak](double W) { return W <= 0.0 ? 0.0 : std::exp(-1.25 * std::pow(Peak / W, 4.0)); };
	return Below(To) - Below(From);
}

/**
 * The large waves (12 to 450 m) of a sea: wind sea plus swell. Length and direction of every candidate are fixed, only the
 * heights change, so waves never jump while the weather changes. The most visible ones come back, at most WaveSlots.
 */
inline std::vector<FWave> ComputeWaves(double Wind, double WindDirection, double FetchKm, double SwellHeight, double SwellDirection, double Scale)
{
	struct FCandidate { FWave Wave; double Power; };
	std::vector<FCandidate> All;
	const double Shortest = 1200.0, Longest = 45000.0;
	const double Height = SignificantHeight(Wind, FetchKm);
	const double Peak = PeakFrequency(Wind, FetchKm);
	double WindSum = 0.0, SwellSum = 0.0;
	std::vector<double> WindShare, SwellShare;
	const double Low = std::sqrt(TwoPi / Longest * GravityCm), High = std::sqrt(TwoPi / Shortest * GravityCm);
	for (int Index = 0; Index < WaveCandidates; ++Index)
	{
		// The order is mixed, so neighbours in length run in different directions
		const double T = (Index + 0.5 + 0.6 * (Hash01(Index, 7, 3) - 0.5)) / WaveCandidates;
		FWave Wave;
		Wave.Length = Shortest * std::pow(Longest / Shortest, T);
		const double Angle = Wrap(Index * 2.399963229728653, TwoPi);
		Wave.DirectionX = std::cos(Angle);
		Wave.DirectionY = std::sin(Angle);
		const double W = std::sqrt(TwoPi / Wave.Length * GravityCm);
		const double Step = W * std::log(Longest / Shortest) / WaveCandidates * 0.5;
		const auto Spread = [Angle](double Direction, double Power)
		{
			const double C = std::cos(Angle - Direction);
			return C <= 0.0 ? 0.0 : std::pow(C, Power);
		};
		WindShare.push_back(EnergyShare(Peak, W - Step, W + Step) * Spread(WindDirection, Mix(6.0, 2.5, Smooth(Peak, Peak * 2.5, W))));
		SwellShare.push_back(EnergyShare(0.56, W - Step, W + Step) * Spread(SwellDirection, 14.0));
		WindSum += WindShare.back();
		SwellSum += SwellShare.back();
		All.push_back({ Wave, 0.0 });
	}
	// Energy is height squared / 16, an amplitude carries half its square
	const double WindEnergy = Height * Height / 16.0 * EnergyShare(Peak, Low, High);
	const double SwellEnergy = SwellHeight * SwellHeight / 16.0;
	for (int Index = 0; Index < WaveCandidates; ++Index)
	{
		const double Energy = (WindSum > 0.0 ? WindEnergy * WindShare[Index] / WindSum : 0.0) + (SwellSum > 0.0 ? SwellEnergy * SwellShare[Index] / SwellSum : 0.0);
		All[Index].Power = Energy;
		All[Index].Wave.Amplitude = std::sqrt(2.0 * Energy) * 100.0 * Scale;
		// No wave steeper than nature allows
		All[Index].Wave.Amplitude = std::min(All[Index].Wave.Amplitude, All[Index].Wave.Length * 0.02);
	}
	// The long ones carry the energy, but the eye sees steep ones: with energy alone a storm would be a smooth landscape of hills
	const auto Seen = [](const FCandidate& Candidate) { return Candidate.Power / Candidate.Wave.Length; };
	std::stable_sort(All.begin(), All.end(), [&Seen](const FCandidate& A, const FCandidate& B) { return Seen(A) > Seen(B); });
	std::vector<FWave> Result;
	const double Least = All.size() > static_cast<size_t>(WaveSlots) ? Seen(All[WaveSlots]) : 0.0;
	double Whole = 0.0, Kept = 0.0;
	for (int Index = 0; Index < static_cast<int>(All.size()); ++Index)
	{
		FWave Wave = All[Index].Wave;
		Whole += Wave.Amplitude * Wave.Amplitude;
		if (Index >= WaveSlots)
		{
			continue;
		}
		// The weakest fade out before another one takes their place
		Wave.Amplitude *= Smooth(Least, Least * 1.8 + 1e-12, Seen(All[Index]));
		Kept += Wave.Amplitude * Wave.Amplitude;
		Result.push_back(Wave);
	}
	// What the others would have carried
	const double Missing = Kept > 0.0 ? std::min(1.3, std::sqrt(Whole / Kept)) : 1.0;
	for (FWave& Wave : Result)
	{
		Wave.Amplitude = std::min(Wave.Amplitude * Missing, Wave.Length * 0.022);
	}
	return Result;
}

/** Mean height of the highest third of these waves in m, their amplitudes are in cm. */
inline double HeightOf(const std::vector<FWave>& Waves)
{
	double Energy = 0.0;
	for (const FWave& Wave : Waves)
	{
		Energy += Wave.Amplitude * Wave.Amplitude * 0.5;
	}
	return 4.0 * std::sqrt(Energy) / 100.0;
}

/** A value that somebody wants from outside, e.g. a zone: 0 no effect, 1 replaces what is below. */
struct FWish
{
	double Value = 0.0;
	double Weight = 1.0;
	int Priority = 0;
};

/** Lays the values over each other, the highest priority on top. With the same priority the later one lies above. */
inline double MixWishes(double Base, std::vector<FWish> Wishes)
{
	std::stable_sort(Wishes.begin(), Wishes.end(), [](const FWish& A, const FWish& B) { return A.Priority < B.Priority; });
	for (const FWish& Wish : Wishes)
	{
		Base = Mix(Base, Wish.Value, Limit(Wish.Weight, 0.0, 1.0));
	}
	return Base;
}

/** A hull that is not there: below this half width there is no ship at a place. */
constexpr double NoHull = -1.0e8;

/**
 * The picture of a hull for hull.hlsl. Widths: half widths to the right and to the left in cm, for Columns places along the ship times Rows heights.
 * From and Step: where the first place is and how far they are apart, in cm. The result has one more place per height, there stand the ends of the ship.
 */
inline std::vector<std::array<float, 4>> HullPixels(const std::vector<std::array<double, 2>>& Widths, int Columns, int Rows, double From, double Step)
{
	std::vector<std::array<float, 4>> Pixels(static_cast<size_t>((Columns + 1) * Rows), { -100.f, -100.f, 1.f, 1.f });
	for (int Row = 0; Row < Rows; ++Row)
	{
		const auto Width = [&](int Column) -> const std::array<double, 2>& { return Widths[static_cast<size_t>(Row * Columns + Column)]; };
		const auto IsThere = [&](int Column) { return Width(Column)[0] > NoHull; };
		std::array<float, 4>* const Out = &Pixels[static_cast<size_t>(Row * (Columns + 1))];
		int First = 0;
		int Last = Columns - 1;
		while (First < Columns && !IsThere(First))
		{
			++First;
		}
		while (Last > First && !IsThere(Last))
		{
			--Last;
		}
		if (First == Columns)
		{
			// No ship at this height, its ends are a kilometer away
			Out[Columns] = { 1000.f, -1000.f, 1.f, 1.f };
			continue;
		}
		Out[Columns] = { static_cast<float>((From + (First - 0.5) * Step) / 100.0), static_cast<float>((From + (Last + 0.5) * Step) / 100.0), 1.f, 1.f };
		// Small holes, a ladder or a window, are closed. In larger ones stands the way back to the hull, as a negative width
		std::vector<std::array<double, 2>> Line(static_cast<size_t>(Columns));
		for (int Column = First; Column <= Last; ++Column)
		{
			int Before = Column;
			int After = Column;
			while (!IsThere(Before))
			{
				--Before;
			}
			while (!IsThere(After))
			{
				++After;
			}
			for (size_t Side = 0; Side < 2; ++Side)
			{
				Line[static_cast<size_t>(Column)][Side] = After == Before ? Width(Column)[Side]
					: After - Before <= 6 ? Mix(Width(Before)[Side], Width(After)[Side], static_cast<double>(Column - Before) / (After - Before))
					: -std::min(Column - Before, After - Column) * Step;
			}
		}
		const auto Inside = [First, Last](int Column) { return Column < First ? First : (Column > Last ? Last : Column); };
		const auto Clean = [&Line, &Inside](int Column, size_t Side)
		{
			// The middle one of three, so that a fender or a rope is no part of the hull
			const double A = Line[static_cast<size_t>(Inside(Column - 1))][Side];
			const double B = Line[static_cast<size_t>(Inside(Column))][Side];
			const double C = Line[static_cast<size_t>(Inside(Column + 1))][Side];
			return std::max(std::min(A, B), std::min(std::max(A, B), C));
		};
		for (int Column = 0; Column < Columns; ++Column)
		{
			// Beyond its ends the ship goes on as wide as it ends, hull.hlsl knows how far away the end is
			const int Here = Inside(Column);
			for (size_t Side = 0; Side < 2; ++Side)
			{
				const int Behind = Inside(Here - 1);
				const int Ahead = Inside(Here + 1);
				const double A = Clean(Behind, Side);
				const double B = Clean(Ahead, Side);
				// How much shorter the way to a leaning side is than the way straight across the ship. Only between two places of the hull: at the end of
				// the ship the step to nothing once counted as a very flat side, and everything abeam of the stern seemed to be close to the hull
				const double Rise = Ahead > Behind && A > 0.0 && B > 0.0 ? (B - A) / ((Ahead - Behind) * Step) : 0.0;
				Out[Column][Side] = static_cast<float>(Clean(Here, Side) / 100.0);
				Out[Column][Side + 2] = static_cast<float>(Limit(1.0 / std::sqrt(1.0 + Rise * Rise), 0.3, 1.0));
			}
		}
	}
	return Pixels;
}

/** How a ship makes foam and what becomes of it, for foam.hlsl. Lengths in cm, times in s. Along the ship 0 is the stern and 1 the bow. */
struct FFoamMaker
{
	/** How far the foam reaches beside the hull at the bow and at the stern. */
	double WideBow = 0.0;
	double WideStern = 0.0;
	/** This part of the ship makes foam, also this far inside of the hull. The water there comes out behind the stern. */
	double From = 0.0;
	double To = 1.0;
	double Under = 100.0;
	/** 0 to 1, how closed the foam is when it is made. */
	double Strength = 0.0;
	/** What it loses per second: fresh white water a share, all foam a fixed amount. */
	double Share = 0.0;
	double Loss = 0.0;
	/** How fast its edge moves outward and how fast its eddies turn, both in cm/s while it is fresh. */
	double Spread = 0.0;
	double Eddies = 0.0;
	/** 0 it goes evenly, 1 the sea tears it into patches. */
	double Tear = 0.0;
};

/**
 * How high the hull pushes the water up at the bow in cm. Speed in cm/s, half width and half length of the ship in cm, Turn in radians per second.
 * Real bow waves grow with the square of the speed, but then one would see nothing at half speed: 30 knots make 1.7 m, 15 knots 0.75 m.
 * In a curve the bow also sweeps sideways and pushes more water than straight ahead. The last factor takes back only a part of it, BowBreak does the rest.
 */
inline double BowPush(double Speed, double HalfWidth, double HalfLength, double Turn)
{
	const double Straight = std::min({ 170.0 * std::pow(std::max(Speed, 0.0) / 1543.0, 1.2) * Smooth(60.0, 300.0, Speed), HalfWidth * 0.25, 200.0 });
	return Straight / (1.0 + 0.7 * std::abs(Turn) * HalfLength / std::max(Speed, 100.0));
}

/**
 * In a curve the hull runs into water it has pushed up before, and the wave beside the bow would get half as high again as straight ahead. There it breaks
 * instead: everything above Height (cm) goes down by Rate (share per second), so it stays about as high as straight ahead. Straight ahead Rate is 0.
 */
struct FBowBreak
{
	double Height = 0.0;
	double Rate = 0.0;
};

inline FBowBreak BowBreak(double Speed, double HalfWidth, double HalfLength, double Turn)
{
	FBowBreak Break;
	Break.Height = 0.95 * BowPush(Speed, HalfWidth, HalfLength, 0.0);
	Break.Rate = 20.0 * Smooth(0.02, 0.12, std::abs(Turn) * HalfLength / std::max(Speed, 100.0));
	return Break;
}

/** How much the sea tears foam apart, 0 on calm water to 1 in a storm. Waves is the significant height in m, Wind in m/s, Rain 0 to 1. */
inline double Tearing(double Waves, double Wind, double Rain)
{
	return Limit(0.65 * Smooth(0.2, 4.5, Waves) + 0.35 * Smooth(4.0, 20.0, Wind) + 0.1 * Limit(Rain));
}

/** Foam that the bow throws aside. It lies beside the hull, the wider the further the ship has passed, and is gone after some seconds. */
inline FFoamMaker HullFoam(double Speed, double HalfWidth, double Rough)
{
	const double Fast = Smooth(150.0, 1400.0, Speed);
	FFoamMaker Foam;
	Foam.WideBow = HalfWidth * Mix(0.08, 0.2, Fast);
	Foam.WideStern = HalfWidth * Mix(0.35, 1.2, Fast);
	Foam.From = 0.0;
	Foam.To = 0.93;
	Foam.Strength = Smooth(120.0, 600.0, Speed);
	Foam.Share = 0.15;
	Foam.Loss = 0.06;
	Foam.Spread = 0.05 * Speed;
	Foam.Eddies = 0.05 * Speed;
	Foam.Tear = Mix(0.1, 0.35, Rough);
	return Foam;
}

/** The white water behind the propellers. It stays where it was made and gets wider, thinner and more torn until Time has passed, in a rough sea sooner. */
inline FFoamMaker TrailFoam(double Speed, double HalfWidth, double Time, double Rough)
{
	FFoamMaker Foam;
	Foam.WideBow = Foam.WideStern = HalfWidth * 0.3;
	Foam.From = -0.02;
	Foam.To = 0.12;
	Foam.Under = 1.0e6;
	Foam.Strength = Smooth(120.0, 700.0, Speed);
	Foam.Share = Mix(0.05, 0.09, Rough);
	Foam.Loss = 0.45 / std::max(Time, 1.0) * Mix(1.0, 1.5, Rough);
	Foam.Spread = 0.06 * Speed;
	Foam.Eddies = 0.06 * Speed;
	Foam.Tear = Mix(0.6, 1.0, Rough);
	return Foam;
}
}
