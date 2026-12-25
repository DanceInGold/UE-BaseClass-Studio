// Fährt Schiffe mit dem echten Steuermann der Schiffs-KI (BcsShipPilot aus ai_core) über echte Küsten. Nur für world-cpp.test.mjs.
#pragma once
#include <map>

/** Kachel, wie das Weltsystem sie herausgibt (BcsWorldService in ws_core), nur mit dem, was die Seekarte des Schiffs braucht. */
struct FBcsTileView
{
	FVector Corner;
	double Edge = 0.0;
	TSharedPtr<const FBcsLandTile> Land;
	bool bFinal = true;
};

#include "BcsShipMotion.h"
#include "BcsShipPilot.h"

/** Die Karte aus der Datei, ohne Warten auf Kacheln. */
class FTestSea
{
public:
	FTestSea(std::ifstream& InFile, const FBcsMapIndex& InIndex, double InWidth) : File(InFile), Index(InIndex), Width(InWidth) {}

	void GetTiles(const FVector& Center, double Radius, int32 Stage, TArray<FBcsTileView>& Out)
	{
		TArray<FBcsMapTile> Tiles;
		BcsWorldMath::TilesInCircle(Center, Radius, Stage, Width, Tiles);
		std::vector<uint64> Done;
		for (const FBcsMapTile& Tile : Tiles)
		{
			const FBcsMapLookup Known = Index.Lookup(Tile);
			if (Known.bPlain && !Known.bLand)
			{
				continue;
			}
			FBcsTileView View;
			FBcsMapTile Source = Tile;
			if (Known.bPlain)
			{
				auto Full = std::make_shared<FBcsLandTile>();
				BcsWorldMath::FillTile(*Full);
				View.Land = TSharedPtr<const FBcsLandTile>(Full);
			}
			else
			{
				const FBcsMapEntry* Entry = Known.Path[Known.PathNum - 1];
				if (std::find(Done.begin(), Done.end(), Entry->Key) != Done.end())
				{
					continue;
				}
				Done.push_back(Entry->Key);
				std::shared_ptr<FBcsLandTile>& Land = Cache[Entry->Key];
				if (!Land)
				{
					Land = std::make_shared<FBcsLandTile>();
					TArray<uint8> Bytes;
					Bytes.SetNumUninitialized(static_cast<int32>(Entry->Size));
					File.seekg(static_cast<std::streamoff>(Entry->Offset));
					File.read(reinterpret_cast<char*>(Bytes.GetData()), static_cast<std::streamsize>(Entry->Size));
					BcsWorldMath::ReadLand(Bytes, *Land);
				}
				View.Land = TSharedPtr<const FBcsLandTile>(Land);
				Source.Stage = static_cast<int32>(Entry->Key >> 32);
				Source.Row = static_cast<int32>((Entry->Key >> 16) & 0xFFFF);
				Source.Column = static_cast<int32>(Entry->Key & 0xFFFF);
			}
			View.Edge = BcsWorldMath::TileEdge(Source.Stage, Width);
			View.Corner = BcsWorldMath::TileCorner(Source, Center, Width);
			Out.Add(View);
		}
	}

	/** Abstand zur Küste in cm, gerechnet mit der feinen Karte und nicht mit der des Schiffs. -1 an Land. */
	double GetShore(const FVector& Place)
	{
		TArray<FBcsTileView> Tiles;
		GetTiles(Place, 100000.0, 15, Tiles);
		double Best = 100000.0 * 100000.0;
		for (const FBcsTileView& View : Tiles)
		{
			const double X = (Place.Y - View.Corner.Y) / View.Edge;
			const double Y = (View.Corner.X - Place.X) / View.Edge;
			if (X >= 0.0 && X < 1.0 && Y >= 0.0 && Y < 1.0 && BcsWorldMath::IsLandInTile(*View.Land, X, Y))
			{
				return -1.0;
			}
			for (int32 Line = 0; Line + 1 < View.Land->Coast.Num(); Line += 2)
			{
				const FVector2f& A = View.Land->Points[View.Land->Coast[Line]];
				const FVector2f& B = View.Land->Points[View.Land->Coast[Line + 1]];
				Best = FMath::Min(Best, BcsWorldMath::PointToWay(X, Y, A.X, A.Y, B.X, B.Y) * View.Edge * View.Edge);
			}
		}
		return FMath::Sqrt(Best);
	}

private:
	std::ifstream& File;
	const FBcsMapIndex& Index;
	double Width;
	std::map<uint64, std::shared_ptr<FBcsLandTile>> Cache;
};

/** Fahrmodell der Schiffsbewegung (StepShip in sm_core) mit seinen Standardwerten, ohne Krängung. */
struct FTestShip
{
	static constexpr double MaxSpeed = 35.0 * 51.4444;
	static constexpr double Radius = 675.0 * 50.0;
	static constexpr double Thrust = 1.472 * MaxSpeed / 100.0;
	static constexpr double Drag = Thrust / (MaxSpeed * MaxSpeed);

	FVector Place;
	/** Grad, Grad je Sekunde, cm/s. */
	double Heading = 0.0, YawRate = 0.0, Speed = 0.0, Drift = 0.0;
	double Engine = 0.0, Rudder = 0.0;
	float OrderedThrottle = 0.f, OrderedRudder = 0.f;
	FBcsShipPilot Pilot;

	FBcsShipMotion GetMotion() const
	{
		FBcsShipMotion Motion;
		Motion.Speed = Speed;
		Motion.MaxSpeed = MaxSpeed;
		Motion.YawRate = YawRate;
		Motion.TurnRadius = Radius;
		Motion.MaxRudder = 35.0;
		Motion.Length = 15000.0;
		const double Ahead = FMath::Max(Speed, 0.0);
		Motion.StopDistance = Ahead * 20.0 + FMath::Loge(1.0 + Drag * Ahead * Ahead / (Thrust * 0.2)) / (2.0 * Drag);
		return Motion;
	}

	FVector GetVelocity() const
	{
		return FBcsShipPilot::Direction(Heading) * Speed + FBcsShipPilot::Direction(Heading + 90.0) * Drift;
	}

	static double Follow(double Value, double Wanted, double Step)
	{
		return Value + FMath::Clamp(Wanted - Value, -Step, Step);
	}

	void Step(double Time)
	{
		const bool bUp = FMath::Abs(OrderedThrottle) > FMath::Abs(Engine) && OrderedThrottle * Engine >= 0.0;
		Engine = Follow(Engine, OrderedThrottle, Time / (bUp ? 20.0 : 10.0));
		Rudder = Follow(Rudder, OrderedRudder, 5.0 * Time);
		const double Share = Rudder / 35.0;
		const double Ahead = Engine * Thrust * (Engine >= 0.0 ? 1.0 : 0.2) - Drag * (1.0 + 0.8 * FMath::Abs(Share)) * Speed * FMath::Abs(Speed) - 0.004 * Speed;
		const double Across = -Drag * 30.0 * Drift * FMath::Abs(Drift) - 0.5 * Drift;
		const double Wanted = Share * (FMath::Abs(Speed) + 0.15 * FMath::Abs(Engine) * MaxSpeed) / Radius * (Speed >= -10.0 ? 1.0 : -1.0) / BcsWorldMath::DegToRad;
		const FVector Velocity = GetVelocity() + (FBcsShipPilot::Direction(Heading) * Ahead + FBcsShipPilot::Direction(Heading + 90.0) * Across) * Time;
		YawRate += (Wanted - YawRate) / 6.0 * Time;
		Place = Place + Velocity * Time;
		Heading += YawRate * Time;
		const FVector Bow = FBcsShipPilot::Direction(Heading);
		Speed = Velocity.X * Bow.X + Velocity.Y * Bow.Y;
		Drift = Velocity.Y * Bow.X - Velocity.X * Bow.Y;
	}

	/** Wie UpdateChart in ai_land und StepAI in ai_core. */
	void Think(FTestSea& Sea, const FBcsPilotOrder& Order, const TArray<FBcsShipTraffic>& Ships, double Now, double Width)
	{
		if (!Pilot.Chart.IsReady() || FBcsShipPilot::FlatLength(Place, Pilot.Chart.Center) > Pilot.Chart.GetRange() * 0.3)
		{
			Pilot.Chart.Begin(Place, 480000.0);
			TArray<FBcsTileView> Tiles;
			Sea.GetTiles(Place, 480000.0 * 1.42 + 40000.0, BcsWorldMath::StageForRange(480000.0, Width), Tiles);
			for (const FBcsTileView& Tile : Tiles)
			{
				Pilot.Chart.AddTile(Tile, 40000.0);
			}
		}
		Pilot.Steer(Order, Place, Heading, GetMotion(), Ships, Now, true, OrderedThrottle, OrderedRudder);
	}
};
