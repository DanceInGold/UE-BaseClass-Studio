// Birds near the coast, families of dolphins and whales
#include "BcsLivingWorldActor.h"

#include "BcsLivingSea.h"
#include "BcsLivingWorldLog.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace BcsLivingAnimals
{
	constexpr int32 MaxSplashes = 24;
	/** Seconds in which birds arrive and leave. */
	constexpr double Arrival = 14.0;

	/** The graphics card counts from the place of the component, far away from it the animals would tremble. */
	void KeepNear(UInstancedStaticMeshComponent* Mesh, const FVector& Location)
	{
		if (FVector::DistSquared(Mesh->GetComponentLocation(), Location) > FMath::Square(100000.0))
		{
			Mesh->SetWorldLocation(Location);
		}
	}
}

void ABcsLivingWorldActor::StartAnimals()
{
	AnimalMaterial = MakeMaterial(TEXT("M_LW_Animal"));
	SplashMaterial = MakeMaterial(TEXT("M_LW_Splash"));
	TArray<FTransform> Hidden;
	Hidden.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.001)), BcsLivingAnimals::MaxSplashes);
	TArray<float> Data;
	Data.Init(1.f, BcsLivingAnimals::MaxSplashes * 2);
	SplashMesh = AddInstances(TEXT("SM_LW_Splash"), SplashMaterial, ShipLocation, Hidden, &Data, 2);
	if (SplashMesh)
	{
		SplashMesh->SetCastShadow(false);
		SplashMesh->RegisterComponent();
	}
}

void ABcsLivingWorldActor::ClearAnimals()
{
	for (const FBcsFlock& Flock : Flocks)
	{
		if (Flock.Mesh.IsValid())
		{
			Flock.Mesh->DestroyComponent();
		}
	}
	Flocks.Reset();
	for (const FBcsPod& Pod : Pods)
	{
		if (Pod.Mesh.IsValid())
		{
			Pod.Mesh->DestroyComponent();
		}
	}
	Pods.Reset();
	Splashes.Reset();
}

void ABcsLivingWorldActor::AddFlock(const FString& MeshName, int32 Count, double WingTime, double Glide, double Low, double High, double Wide)
{
	TArray<FTransform> Places;
	Places.Init(FTransform::Identity, Count);
	TArray<float> Data;
	// Half the span of the model in cm, the material turns the wings around the shoulder
	const float HalfSpan = MeshName.Contains(TEXT("Albatross")) ? 160.f : MeshName.Contains(TEXT("Frigate")) ? 112.f : MeshName.Contains(TEXT("Tern")) ? 46.f : 67.f;
	FBcsFlock Flock;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FBcsBird Bird;
		Bird.Radius = Wide * FMath::FRandRange(0.35, 1.0);
		Bird.Height = FMath::FRandRange(Low, High);
		// About 9 m/s, whatever the circle
		Bird.Speed = FMath::FRandRange(750.0, 1050.0) / Bird.Radius;
		Bird.Phase = FMath::FRand() * UE_DOUBLE_TWO_PI;
		Bird.Wobble = FMath::FRand() * 100.0;
		Bird.Scale = FMath::FRandRange(0.88, 1.12);
		Bird.Side = FMath::FRand() < 0.75 ? 1 : -1;
		Flock.Birds.Add(Bird);
		Data.Append({ static_cast<float>(FMath::FRand()), static_cast<float>(1.0 / WingTime), static_cast<float>(Glide), HalfSpan });
	}
	UInstancedStaticMeshComponent* Mesh = AddInstances(MeshName, AnimalMaterial, ShipLocation, Places, &Data, 4);
	if (!Mesh)
	{
		return;
	}
	Mesh->SetCastShadow(true);
	Mesh->SetBoundsScale(2.f);
	Mesh->RegisterComponent();
	Flock.Mesh = Mesh;
	Flock.WingTime = WingTime;
	Flock.Glide = Glide;
	Flock.Until = FMath::FRandRange(70.0, 160.0);
	Flocks.Add(MoveTemp(Flock));
}

void ABcsLivingWorldActor::CallBirds()
{
	if (Flocks.Num() >= 4)
	{
		return;
	}
	const double Mast = FMath::Clamp(ShipHalfWidth * 3.0, 900.0, 4500.0);
	const double Wide = ShipHalfLength + 3500.0;
	const bool bWarm = Biome == BcsLiving::EBiome::Atoll || Biome == BcsLiving::EBiome::Rainforest || Biome == BcsLiving::EBiome::Savanna;
	if (bWarm)
	{
		AddFlock(TEXT("SM_LW_Frigatebird"), 3 + FMath::RandRange(0, 3), 1.1, 0.88, Mast + 1500.0, Mast + 6000.0, Wide * 1.6);
		AddFlock(TEXT("SM_LW_Tern"), 8 + FMath::RandRange(0, 8), 0.36, 0.15, 500.0, Mast + 1200.0, Wide);
		return;
	}
	AddFlock(TEXT("SM_LW_Gull"), 12 + FMath::RandRange(0, 14), 0.5, 0.55, Mast * 0.6, Mast + 2600.0, Wide);
	if (FMath::Abs(ShipLatitude) > 48.0)
	{
		AddFlock(TEXT("SM_LW_Tern"), 5 + FMath::RandRange(0, 6), 0.36, 0.15, 400.0, Mast, Wide * 1.2);
	}
}

void ABcsLivingWorldActor::UpdateAnimals(float DeltaSeconds)
{
	if (!AnimalMaterial)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (bAnimalsVisit && Now >= NextBirds)
	{
		NextBirds = Now + FMath::FRandRange(50.0, 140.0);
		FVector Coast;
		const bool bCoast = FindCoast(Coast) && FVector::DistSquared2D(Coast, ShipLocation) < FMath::Square(700000.0);
		if (bCoast && GetSky().SunHeight > -5.0 && GetWeather().Wind < 21.0 && Flocks.Num() == 0)
		{
			CallBirds();
		}
		else if (!bCoast && GetSky().SunHeight > -3.0 && FMath::Abs(ShipLatitude) > 30.0 && Flocks.Num() == 0 && FMath::FRand() < 0.5)
		{
			// The companions of ships on the open ocean
			AddFlock(TEXT("SM_LW_Albatross"), 1 + FMath::RandRange(0, 2), 1.6, 0.94, 300.0, 1800.0, ShipHalfLength + 6000.0);
		}
	}
	if (bAnimalsVisit && Now >= NextPod)
	{
		NextPod = Now + FMath::FRandRange(100.0, 260.0);
		if (Pods.Num() == 0 && GetWeather().Wind < 17.0)
		{
			if (Sea->GetFetch() > 25.0 && FMath::FRand() < 0.35)
			{
				CallWhale(FMath::FRand() < 0.4);
			}
			else
			{
				CallDolphins();
			}
		}
	}
	UpdateFlocks(DeltaSeconds);
	UpdatePods(DeltaSeconds);
	UpdateSplashes();
}

void ABcsLivingWorldActor::UpdateFlocks(float DeltaSeconds)
{
	const FVector WindWay(FMath::Cos(GetWeather().WindDirection), FMath::Sin(GetWeather().WindDirection), 0.0);
	for (int32 FlockIndex = Flocks.Num() - 1; FlockIndex >= 0; --FlockIndex)
	{
		FBcsFlock& Flock = Flocks[FlockIndex];
		Flock.Age += DeltaSeconds;
		UInstancedStaticMeshComponent* Mesh = Flock.Mesh.Get();
		if (!Mesh || Flock.Age > Flock.Until + BcsLivingAnimals::Arrival)
		{
			if (Mesh)
			{
				Mesh->DestroyComponent();
			}
			Flocks.RemoveAt(FlockIndex);
			continue;
		}
		// Far away at the beginning and the end
		const double Away = 1.0 - BcsLiving::Smooth(0.0, BcsLivingAnimals::Arrival, Flock.Age) + BcsLiving::Smooth(Flock.Until, Flock.Until + BcsLivingAnimals::Arrival, Flock.Age);
		TArray<FTransform> Places;
		Places.Reserve(Flock.Birds.Num());
		const auto PlaceAt = [&](const FBcsBird& Bird, double Time)
		{
			const double Angle = Bird.Phase + Bird.Side * (Bird.Speed * Time + 0.5 * FMath::Sin(Time * 0.23 + Bird.Wobble));
			const double Radius = Bird.Radius * (1.0 + 0.22 * FMath::Sin(Time * 0.31 + Bird.Wobble * 2.0)) + Away * 45000.0;
			const double Height = Bird.Height * (1.0 + 0.25 * FMath::Sin(Time * 0.37 + Bird.Wobble * 3.0)) + Away * 5000.0;
			return FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, Height);
		};
		for (const FBcsBird& Bird : Flock.Birds)
		{
			const FVector Here = PlaceAt(Bird, Flock.Age);
			const FVector Next = PlaceAt(Bird, Flock.Age + 0.15);
			const FVector After = PlaceAt(Bird, Flock.Age + 0.3);
			// Birds look where they fly through the air, so the way of the ship counts and the wind does not
			const FVector Way = (Next - Here) / 0.15 + ShipVelocity * 0.6 - WindWay * GetWeather().Wind * 18.0;
			const FVector WayNext = (After - Next) / 0.15 + ShipVelocity * 0.6 - WindWay * GetWeather().Wind * 18.0;
			FRotator Facing = Way.Rotation();
			const double Turn = FRotator::NormalizeAxis(WayNext.Rotation().Yaw - Facing.Yaw) / 0.15;
			Facing.Roll = FMath::Clamp(Turn * 0.55, -48.0, 48.0);
			Facing.Pitch = FMath::Clamp(Facing.Pitch, -30.0, 25.0);
			Places.Emplace(Facing, FVector(ShipLocation.X, ShipLocation.Y, FMath::Max(ShipLocation.Z, SeaLevel)) + Here, FVector(Bird.Scale));
		}
		BcsLivingAnimals::KeepNear(Mesh, ShipLocation);
		Mesh->BatchUpdateInstancesTransforms(0, Places, true, true, true);
	}
}

bool ABcsLivingWorldActor::FindOpenWater(double Distance, FVector& OutLocation) const
{
	const double Course = ShipVelocity.Size2D() > 80.0 ? FMath::Atan2(ShipVelocity.Y, ShipVelocity.X) : FMath::DegreesToRadians(CameraRotation.Yaw);
	for (int32 Try = 0; Try < 14; ++Try)
	{
		// In view first, then all around
		const double Angle = Course + (Try % 2 ? -1.0 : 1.0) * (0.25 + 0.22 * Try);
		const FVector Place = FVector(ShipLocation.X, ShipLocation.Y, SeaLevel) + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (ShipHalfLength + Distance);
		bool bFree = true;
		for (int32 Look = 0; Look < 8 && bFree; ++Look)
		{
			const FVector At = Place + FVector(FMath::Cos(Look * 0.785), FMath::Sin(Look * 0.785), 0.0) * 9000.0;
			double Height = 0.0;
			double Shore = 0.0;
			bFree = !IsLand(At) && !(ReadGround(At, Height, Shore) && Shore > -2500.0);
		}
		if (bFree)
		{
			OutLocation = Place;
			return true;
		}
	}
	return false;
}

void ABcsLivingWorldActor::CallDolphins()
{
	FVector Place;
	if (Pods.Num() >= 3 || !FindOpenWater(5500.0, Place))
	{
		return;
	}
	FBcsPod Pod;
	Pod.Location = Place;
	Pod.Yaw = ShipVelocity.Size2D() > 80.0 ? FMath::Atan2(ShipVelocity.Y, ShipVelocity.X) : FMath::FRand() * UE_DOUBLE_TWO_PI;
	Pod.Speed = 520.0;
	Pod.Duration = FMath::FRandRange(80.0, 130.0);
	const int32 Count = 5 + FMath::RandRange(0, 4);
	TArray<FTransform> Places;
	TArray<float> Data;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FBcsSeaAnimal Animal;
		// Every third one is a calf close to the side of its mother
		const bool bCalf = Index % 3 == 2;
		Animal.Scale = bCalf ? FMath::FRandRange(0.5, 0.62) : FMath::FRandRange(0.92, 1.1);
		Animal.Offset = bCalf ? Pod.Animals.Last().Offset + FVector2D(-60.0, 140.0) : FVector2D(FMath::FRandRange(-900.0, 700.0), (Index - Count * 0.5) * 260.0 + FMath::FRandRange(-80.0, 80.0));
		Animal.Phase = bCalf ? Pod.Animals.Last().Phase - 0.035 : FMath::FRand();
		Pod.Animals.Add(Animal);
		Places.Emplace(FVector(0.0, 0.0, -1000.0));
		Data.Append({ static_cast<float>(FMath::FRand()), 1.5f, 0.f, 260.f });
	}
	UInstancedStaticMeshComponent* Mesh = AddInstances(TEXT("SM_LW_Dolphin"), AnimalMaterial, Place, Places, &Data, 4);
	if (Mesh)
	{
		Mesh->SetBoundsScale(2.f);
		Mesh->RegisterComponent();
		Pod.Mesh = Mesh;
		Pods.Add(MoveTemp(Pod));
	}
}

void ABcsLivingWorldActor::CallWhale(bool bWithBreach)
{
	FVector Place;
	if (Pods.Num() >= 3 || !FindOpenWater(FMath::FRandRange(9000.0, 17000.0), Place))
	{
		return;
	}
	FBcsPod Pod;
	Pod.bWhale = true;
	Pod.bBreach = bWithBreach;
	Pod.Location = Place;
	Pod.Yaw = (ShipVelocity.Size2D() > 80.0 ? FMath::Atan2(ShipVelocity.Y, ShipVelocity.X) : FMath::DegreesToRadians(CameraRotation.Yaw) + UE_DOUBLE_HALF_PI) + FMath::FRandRange(-0.3, 0.3);
	Pod.Speed = 170.0;
	Pod.Duration = bWithBreach ? 62.0 : 48.0;
	FBcsSeaAnimal Animal;
	Pod.Animals.Add(Animal);
	TArray<FTransform> Places;
	Places.Emplace(FVector(0.0, 0.0, -3000.0));
	const TArray<float> Data = { 0.f, 0.22f, 0.f, 1400.f };
	UInstancedStaticMeshComponent* Mesh = AddInstances(TEXT("SM_LW_Whale"), AnimalMaterial, Place, Places, &Data, 4);
	if (Mesh)
	{
		Mesh->SetBoundsScale(2.f);
		Mesh->RegisterComponent();
		Pod.Mesh = Mesh;
		Pods.Add(MoveTemp(Pod));
	}
}

void ABcsLivingWorldActor::UpdatePods(float DeltaSeconds)
{
	for (int32 PodIndex = Pods.Num() - 1; PodIndex >= 0; --PodIndex)
	{
		FBcsPod& Pod = Pods[PodIndex];
		Pod.Age += DeltaSeconds;
		UInstancedStaticMeshComponent* Mesh = Pod.Mesh.Get();
		if (!Mesh || Pod.Age > Pod.Duration || FVector::DistSquared2D(Pod.Location, ShipLocation) > FMath::Square(150000.0))
		{
			if (Mesh)
			{
				Mesh->DestroyComponent();
			}
			Pods.RemoveAt(PodIndex);
			continue;
		}
		if (!Pod.bWhale)
		{
			// Dolphins like to swim beside a moving ship
			const double ShipSpeed = ShipVelocity.Size2D();
			const FVector Side = FVector(-ShipVelocity.Y, ShipVelocity.X, 0.0).GetSafeNormal();
			if (ShipSpeed > 150.0)
			{
				const double Hand = ((Pod.Location - ShipLocation) | Side) >= 0.0 ? 1.0 : -1.0;
				const FVector Goal = ShipLocation + ShipVelocity.GetSafeNormal2D() * (ShipHalfLength * 0.6 + 1500.0) + Side * Hand * (ShipHalfWidth + 2200.0);
				const FVector Way = Goal - Pod.Location;
				const double WantedYaw = FMath::Atan2(ShipVelocity.Y * 6.0 + Way.Y, ShipVelocity.X * 6.0 + Way.X);
				Pod.Yaw += FMath::Clamp(std::remainder(WantedYaw - Pod.Yaw, BcsLiving::TwoPi), -0.5 * DeltaSeconds, 0.5 * DeltaSeconds);
				Pod.Speed = FMath::Lerp(Pod.Speed, FMath::Clamp(ShipSpeed + (Way | ShipVelocity.GetSafeNormal2D()) * 0.12, 350.0, 1150.0), FMath::Min(1.0, static_cast<double>(DeltaSeconds)));
			}
			else
			{
				Pod.Yaw += DeltaSeconds * 0.05;
			}
		}
		const FVector Ahead(FMath::Cos(Pod.Yaw), FMath::Sin(Pod.Yaw), 0.0);
		const FVector Across(-Ahead.Y, Ahead.X, 0.0);
		Pod.Location += Ahead * Pod.Speed * DeltaSeconds;

		TArray<FTransform> Places;
		for (FBcsSeaAnimal& Animal : Pod.Animals)
		{
			FVector Place = Pod.Location + Ahead * Animal.Offset.X + Across * Animal.Offset.Y;
			const double Surface = GetSeaHeight(Place);
			double Height = 0.0;
			double Pitch = 0.0;
			double Roll = 0.0;
			if (!Pod.bWhale)
			{
				// One jump every few seconds, in between just below the surface
				const double Cycle = 3.4;
				const double Time = Pod.Age / Cycle + Animal.Phase;
				const double Part = FMath::Frac(Time);
				const bool bHigh = BcsLiving::Hash01(static_cast<int64>(FMath::FloorToDouble(Time)), static_cast<int64>(Animal.Phase * 1000.0), 9) > 0.55;
				const double Jump = (bHigh ? 150.0 : 62.0) * FMath::Sqrt(Animal.Scale);
				const double Flight = bHigh ? 0.33 : 0.26;
				if (Part < Flight)
				{
					const double U = Part / Flight * 2.0 - 1.0;
					Height = Jump * (1.0 - U * U) - 18.0;
					Pitch = FMath::RadiansToDegrees(FMath::Atan2(-2.0 * U * Jump * 2.0, FMath::Max(Pod.Speed, 300.0) * Flight * Cycle));
				}
				else
				{
					const double U = (Part - Flight) / (1.0 - Flight);
					Height = -18.0 - 120.0 * FMath::Sin(U * UE_DOUBLE_PI);
					Pitch = FMath::RadiansToDegrees(FMath::Atan2(-120.0 * UE_DOUBLE_PI * FMath::Cos(U * UE_DOUBLE_PI), FMath::Max(Pod.Speed, 300.0) * (1.0 - Flight) * Cycle));
				}
				const double Fade = BcsLiving::Smooth(0.0, 6.0, Pod.Age) * (1.0 - BcsLiving::Smooth(Pod.Duration - 7.0, Pod.Duration - 1.0, Pod.Age));
				Height -= (1.0 - Fade) * 500.0;
				if (Animal.LastHeight > 0.0 && Height <= 0.0)
				{
					AddSplash(FVector(Place.X, Place.Y, Surface) + Ahead * 90.0, bHigh ? 2.4 : 1.5, bHigh ? 1.5 : 0.8, 0.9, 0.0);
				}
				else if (Animal.LastHeight <= 0.0 && Height > 0.0)
				{
					AddSplash(FVector(Place.X, Place.Y, Surface), 1.2, 0.7, 0.7, 0.0);
				}
			}
			else
			{
				// Comes up, blows three times, dives with its fluke in the air and perhaps comes back with a jump
				const double T = Pod.Age;
				const double Back = -95.0;
				if (T < 32.0)
				{
					const double Rise = BcsLiving::Smooth(0.0, 5.0, T);
					const double Breath = FMath::Sin((T - 5.0) / 9.0 * UE_DOUBLE_TWO_PI);
					Height = FMath::Lerp(-900.0, Back + 45.0 * Breath - 30.0, Rise);
					Pitch = 5.0 * FMath::Cos((T - 5.0) / 9.0 * UE_DOUBLE_TWO_PI) * Rise;
					const int32 Blow = static_cast<int32>(FMath::FloorToDouble((T - 6.0) / 9.0)) + 1;
					if (T > 6.0 && Blow > Pod.Blows && Blow <= 3)
					{
						Pod.Blows = Blow;
						AddSplash(FVector(Place.X, Place.Y, Surface) + Ahead * 480.0, 3.4, 7.5, 3.6, 1.0);
					}
				}
				else if (T < 47.0)
				{
					// Arches the back, the tail follows straight up and sinks
					const double U = (T - 32.0) / 15.0;
					Pitch = -66.0 * BcsLiving::Smooth(0.0, 0.55, U);
					Height = Back - 30.0 + 180.0 * FMath::Sin(FMath::Min(U / 0.5, 1.0) * UE_DOUBLE_PI * 0.5) - 1900.0 * BcsLiving::Smooth(0.45, 1.0, U);
				}
				else if (Pod.bBreach)
				{
					const double U = (T - 50.0) / 4.2;
					if (U < 0.0)
					{
						Height = -2200.0;
						Pitch = 55.0;
					}
					else if (U < 1.25)
					{
						const double W = U * 2.0 - 1.0;
						Height = -650.0 + 1350.0 * (1.0 - W * W);
						Pitch = FMath::Lerp(62.0, -8.0, BcsLiving::Smooth(0.25, 1.05, U));
						Roll = 95.0 * BcsLiving::Smooth(0.2, 1.0, U);
						if (Pod.Blows < 4 && U > 0.18)
						{
							Pod.Blows = 4;
							AddSplash(FVector(Place.X, Place.Y, Surface), 9.0, 5.0, 1.8, 0.0);
						}
						if (Pod.Blows < 5 && U > 0.98)
						{
							Pod.Blows = 5;
							for (int32 Index = -1; Index <= 1; ++Index)
							{
								AddSplash(FVector(Place.X, Place.Y, Surface) + Ahead * Index * 450.0, 13.0, 9.0, 2.8, 0.0);
							}
						}
					}
					else
					{
						Height = -600.0 - (U - 1.25) * 1200.0;
						Roll = 95.0;
						Pitch = -8.0;
					}
				}
				else
				{
					Height = -4000.0;
				}
			}
			Animal.LastHeight = Height;
			Place.Z = Surface + Height;
			Places.Emplace(FRotator(Pitch, FMath::RadiansToDegrees(Pod.Yaw), Roll), Place, FVector(Animal.Scale));
		}
		BcsLivingAnimals::KeepNear(Mesh, Pod.Location);
		Mesh->BatchUpdateInstancesTransforms(0, Places, true, true, true);
	}
}

void ABcsLivingWorldActor::AddSplash(const FVector& Location, double Size, double Height, double Duration, double Kind)
{
	if (SplashEffect)
	{
		FActorSpawnParameters Parameters;
		Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AActor* Effect = GetWorld()->SpawnActor<AActor>(SplashEffect, FTransform(FRotator::ZeroRotator, Location, FVector(Size)), Parameters))
		{
			Effect->SetLifeSpan(SplashEffectLifeSpan);
		}
		return;
	}
	FBcsSplash Splash;
	Splash.Location = Location;
	Splash.Start = GetWorld()->GetTimeSeconds();
	Splash.Duration = Duration;
	Splash.Size = Size;
	Splash.Height = Height;
	Splash.Kind = Kind;
	Splashes.Add(Splash);
	if (Splashes.Num() > BcsLivingAnimals::MaxSplashes)
	{
		Splashes.RemoveAt(0);
	}
}

void ABcsLivingWorldActor::UpdateSplashes()
{
	if (!SplashMesh)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	Splashes.RemoveAll([Now](const FBcsSplash& Splash) { return Now - Splash.Start > Splash.Duration; });
	const bool bShow = Splashes.Num() > 0;
	if (SplashMesh->IsVisible() != bShow)
	{
		SplashMesh->SetVisibility(bShow);
	}
	if (!bShow)
	{
		return;
	}
	const FVector Drift(FMath::Cos(GetWeather().WindDirection) * GetWeather().Wind * 60.0, FMath::Sin(GetWeather().WindDirection) * GetWeather().Wind * 60.0, 0.0);
	TArray<FTransform> Places;
	for (int32 Index = 0; Index < BcsLivingAnimals::MaxSplashes; ++Index)
	{
		if (!Splashes.IsValidIndex(Index))
		{
			Places.Emplace(FQuat::Identity, ShipLocation, FVector(0.001));
			continue;
		}
		const FBcsSplash& Splash = Splashes[Index];
		const double Age = (Now - Splash.Start) / Splash.Duration;
		const double Grow = 0.35 + 0.65 * FMath::Sqrt(Age);
		Places.Emplace(FRotator(0.0, Index * 47.0, 0.0), Splash.Location + Drift * (Now - Splash.Start) * (Splash.Kind > 0.5 ? 1.0 : 0.25) - FVector(0.0, 0.0, 15.0), FVector(Splash.Size * Grow, Splash.Size * Grow, Splash.Height * (Splash.Kind > 0.5 ? Grow : FMath::Sin(FMath::Min(0.15 + Age, 1.0) * UE_DOUBLE_PI))));
		SplashMesh->SetCustomDataValue(Index, 0, static_cast<float>(Age), false);
		SplashMesh->SetCustomDataValue(Index, 1, static_cast<float>(Splash.Kind), false);
	}
	BcsLivingAnimals::KeepNear(SplashMesh, ShipLocation);
	SplashMesh->BatchUpdateInstancesTransforms(0, Places, true, true, true);
}
