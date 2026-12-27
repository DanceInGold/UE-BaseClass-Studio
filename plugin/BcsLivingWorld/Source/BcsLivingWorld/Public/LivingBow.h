#pragma once

// What a bow does to the water, without the engine so it can be tested alone (scripts/test/living-world.cpp). Lengths in cm, speeds in cm/s, angles in radians.
#include "LivingMath.h"

namespace BcsLiving
{
/** The wave at a bow while the ship sails straight through calm water. */
struct FBowShape
{
	/** Highest point of the water above the calm sea. */
	double Height = 0.0;
	/** How far behind the stem it stands. */
	double Way = 100.0;
	/** Until here the ridge can be seen. */
	double Length = 2500.0;
};

/**
 * Height and place of a bow wave after Noblesse, Delhommeau and others, "Bow waves of a family of fine ruled ship hulls with rake and flare": measured hulls
 * fit it well. Angle: between one side of the bow and the course, Draft: how deep the hull goes. Water can not rise higher than its speed carries it.
 */
inline FBowShape BowWave(double Speed, double Draft, double Angle)
{
	const double V = std::max(Speed, 0.0);
	const double Lift = V * V / 981.0;
	const double Froude = V / std::sqrt(981.0 * std::max(Draft, 20.0));
	const double Lean = Limit(Angle, 0.03, 0.75);
	FBowShape Shape;
	Shape.Height = std::min(2.2 * std::tan(Lean) / std::cos(Lean) / (1.0 + Froude) * Lift, 0.5 * Lift);
	Shape.Way = std::max(1.1 / (1.0 + Froude) * Lift, 60.0);
	Shape.Length = std::max(7.0 * Shape.Way, 2500.0);
	return Shape;
}

/**
 * Speed the wave is drawn with. At its real size it soon hides the bow of a fast ship, so a ship at 35 kn gets the wave it would really have at 25 kn, and
 * beyond that it does not grow any more.
 */
inline double BowPace(double Speed)
{
	constexpr double Knot = 51.444;
	return std::min(std::max(Speed, 0.0), 35.0 * Knot) * 25.0 / 35.0;
}

/** Share of the wave that is left when the water at the bow does not stand where it does on a calm sea. Gap: how far the waterline of the hull is above the water. */
inline double BowDip(double Gap, double Draft)
{
	const double Deep = std::max(Draft, 50.0);
	return (1.0 - 0.6 * Limit(Gap / Deep, -1.0, 1.0)) * (1.0 - Smooth(0.5 * Deep, Deep, Gap));
}

/** Height of a crest that has to stay below Most: the last part of the way there gets harder and harder. */
inline double BowLimit(double Height, double Most)
{
	const double Free = 0.7 * std::max(Most, 1.0);
	return Height <= Free ? Height : Free + (Most - Free) * (1.0 - std::exp(-(Height - Free) / (Most - Free)));
}

/** What a curve does to the wave of one side, as factors: the hull pushes the water away on the outer side, so it gets flat but goes far out. */
struct FBowCurve
{
	double Height = 1.0;
	double Spread = 1.0;
	/** 0 to 1, more foam. */
	double Foam = 0.0;
};

/** How hard a ship turns, -1 to 1, positive to the right. Turn: radians per second. */
inline double BowTurn(double Speed, double Turn)
{
	const double Push = std::max(Speed, 0.0) * Turn;
	return (Push < 0.0 ? -1.0 : 1.0) * Smooth(4.0, 55.0, std::fabs(Push));
}

/** Hard: from BowTurn, bRight: the right side of the ship. */
inline FBowCurve BowCurve(double Hard, bool bRight)
{
	const double Outer = Limit(bRight ? -Hard : Hard);
	const double Inner = Limit(bRight ? Hard : -Hard);
	FBowCurve Curve;
	Curve.Height = (1.0 - 0.28 * Outer) * (1.0 - 0.45 * Inner);
	Curve.Spread = (1.0 + 1.8 * Outer) * (1.0 - 0.3 * Inner);
	Curve.Foam = Outer;
	return Curve;
}

/** Seconds that drops fly which are thrown to this height. bow_spray_wpo.hlsl uses the same numbers. */
inline double SprayFlight(double Height)
{
	return Limit(2.0 * std::sqrt(2.0 * 981.0 * std::max(Height, 1.0)) / 981.0, 0.5, 3.5);
}

/** From when on the bow hits the water hard enough to be seen. */
struct FBowLimits
{
	/** How fast bow and water have to meet. */
	double Threshold = 120.0;
	/** The same side stays quiet for so many seconds. */
	double Cooldown = 1.5;
};

/** One side of the bow and how it meets the waves. */
struct FBowSide
{
	/** 0 to 1, how much of the last impact is to be seen: it swells for about half a second and then runs out. */
	double Kick = 0.0;
	/** What drives it. Both follow each other, so the wave never jumps. */
	double Power = 0.0;
	double Swell = 0.0;
	/** How fast bow and water come together, smoothed. */
	double Closing = 0.0;
	double Gap = 0.0;
	double Quiet = 0.0;
	bool bKnown = false;

	/** Forgets the last frame, e.g. after a jump over the map. */
	void Forget()
	{
		*this = FBowSide();
	}

	/**
	 * One frame. NewGap: how far the waterline of the hull is above the water now. Returns the strength of an impact in this frame, 0 to 1, or 0.
	 * It counts once per wave, when the waterline dips in. Without speed ahead the same fall throws less water.
	 */
	double Step(double NewGap, double Speed, double Time, const FBowLimits& Limits)
	{
		if (Time <= 0.0)
		{
			return 0.0;
		}
		// With 1.75 the top is as high as the impact was strong
		const double Follow = 1.0 - std::exp(-Time / 0.16);
		Swell += (1.75 * Power - Swell) * Follow;
		Kick += (Swell - Kick) * Follow;
		Power *= std::exp(-Time / 0.8);
		Quiet = std::max(Quiet - Time, 0.0);
		const double Before = Gap;
		Gap = NewGap;
		if (!bKnown)
		{
			bKnown = true;
			return 0.0;
		}
		Closing += ((Before - NewGap) / Time - Closing) * (1.0 - std::exp(-Time / 0.08));
		const double Least = std::max(Limits.Threshold, 1.0);
		if (Before <= 0.0 || NewGap > 0.0 || Quiet > 0.0 || Closing < Least)
		{
			return 0.0;
		}
		Quiet = Limits.Cooldown;
		return Mix(0.2, 1.0, Limit((Closing - Least) / 300.0)) * Mix(0.5, 1.0, Smooth(100.0, 800.0, Speed));
	}

	void Hit(double Strength)
	{
		Power = std::max(Power, Limit(Strength));
	}
};
}
